#!/usr/bin/env python3
"""Head-to-head Fastchess Elo runner (`Patch` vs `HEAD`).

Automatically compiles `build/bully` (Patch) and caches `HEAD` (Base), runs a
pentanomial SPRT (or fixed-round) match, and stages `Elo:` + `Games:` trailers
for automatic insertion on the next `git commit`.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

from _common import REPO_ROOT, build_git_ref, ensure_patch_built, resolve_tool, save_pending_trailers

ELO_RE = re.compile(r"^Elo:\s*([+-]?\d+\.\d+|[-+]?nan)\s*\+/-\s*(\d+\.\d+|nan)")
GAMES_RE = re.compile(r"^Games:\s*(\d+),\s*Wins:\s*(\d+),\s*Losses:\s*(\d+),\s*Draws:\s*(\d+)")
PTNML_RE = re.compile(r"^Ptnml\(0-2\):\s*\[(\d+,\s*\d+,\s*\d+,\s*\d+,\s*\d+)\]")


def clean_num(raw: str) -> float | None:
    if "nan" in raw.lower():
        return None
    val = float(raw)
    return 0.0 if val == 0.0 else val


def main() -> int:
    parser = argparse.ArgumentParser(description="Measure Elo gain against HEAD via Fastchess.")
    parser.add_argument("--base-ref", default="HEAD", help="Git ref for baseline (default: HEAD).")
    parser.add_argument("--tc", default="4+0.04", help="Time control (default: 4+0.04).")
    parser.add_argument(
        "--concurrency",
        type=int,
        default=max(1, (os.cpu_count() or 2) // 2),
        help="Concurrent games to run.",
    )
    parser.add_argument("--rounds", type=int, default=500, help="Max rounds (2 games per round).")
    parser.add_argument("--elo0", type=float, default=0.0, help="SPRT lower bound H0 (default: 0).")
    parser.add_argument("--elo1", type=float, default=10.0, help="SPRT upper bound H1 (default: 10).")
    parser.add_argument("--no-sprt", action="store_true", help="Play fixed rounds without SPRT.")
    parser.add_argument(
        "--book",
        type=Path,
        default=REPO_ROOT / "books" / "noob_3moves.epd",
        help="Opening book path.",
    )
    args = parser.parse_args()

    fastchess = resolve_tool(None, "fastchess")
    if fastchess is None:
        print("ERROR: fastchess binary not found in tools/ or PATH.", file=sys.stderr)
        return 1

    patch_bin = ensure_patch_built()
    base_bin, base_label = build_git_ref(args.base_ref)
    base_name = f"Base_{base_label}"

    results_dir = REPO_ROOT / "results"
    results_dir.mkdir(parents=True, exist_ok=True)
    pgn_path = results_dir / "last_match.pgn"

    cmd = [
        str(fastchess),
        "-config",
        "discard=true",
        "-engine",
        f"cmd={patch_bin}",
        "name=Patch",
        "-engine",
        f"cmd={base_bin}",
        f"name={base_name}",
        "-each",
        "proto=uci",
        f"tc={args.tc}",
        "-rounds",
        str(args.rounds),
        "-repeat",
        "-recover",
        "-concurrency",
        str(args.concurrency),
        "-pgnout",
        f"file={pgn_path}",
        "append=false",
    ]
    if args.book.is_file():
        cmd.extend(["-openings", f"file={args.book.resolve()}", "format=epd", "order=random"])
    if not args.no_sprt:
        cmd.extend(["-sprt", f"elo0={args.elo0}", f"elo1={args.elo1}", "alpha=0.05", "beta=0.05"])

    print(f"=== Fastchess Match: Patch vs {base_label} ({args.tc}) ===\n", flush=True)

    elo: float | None = None
    elo_err: float | None = None
    games_line = ""
    ptnml_str = ""

    with subprocess.Popen(
        cmd,
        cwd=results_dir,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        encoding="utf-8",
        errors="replace",
    ) as proc:
        assert proc.stdout is not None
        for line in proc.stdout:
            sys.stdout.write(line)
            sys.stdout.flush()
            s = line.strip()
            if m := ELO_RE.match(s):
                elo = clean_num(m.group(1))
                elo_err = clean_num(m.group(2))
            elif m := GAMES_RE.match(s):
                games_line = f"{m.group(1)} (W: {m.group(2)}, L: {m.group(3)}, D: {m.group(4)})"
            elif m := PTNML_RE.match(s):
                ptnml_str = f"[{m.group(1)}]"
        rc = proc.wait()

    if rc != 0:
        return rc

    if elo is not None and args.base_ref == "HEAD":
        mode = (
            f"Fastchess {games_line.split()[0]}g"
            if args.no_sprt and games_line
            else f"Fastchess SPRT [{args.elo0:g}, {args.elo1:g}]"
        )
        err_txt = f" +/- {elo_err:.1f}" if elo_err is not None else ""
        trailers = [f"Elo: {elo:+.1f}{err_txt} ({args.tc}, {mode})"]
        if games_line:
            ptnml_part = f" | Ptnml: {ptnml_str}" if ptnml_str else ""
            trailers.append(f"Games: {games_line}{ptnml_part}")
        saved = save_pending_trailers(trailers)
        if saved is not None:
            print(f"\nStaged Elo trailers -> {saved.name} (auto-inserted on next `git commit`).")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
