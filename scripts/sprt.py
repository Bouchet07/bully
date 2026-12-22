#!/usr/bin/env python3
"""Automated Fastchess SPRT match runner and Ordo rating calculator for Bully.

Cross-platform (Windows, Linux, macOS) using only the Python 3 standard library.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path


def default_exe_suffix() -> str:
    return ".exe" if os.name == "nt" else ""


def resolve_tool(explicit: Path | None, local_path: Path, command_name: str) -> Path | None:
    if explicit is not None:
        return explicit if explicit.is_file() else None
    if local_path.is_file():
        return local_path
    found = shutil.which(command_name)
    return Path(found) if found else None


def combine_pgns(pgn_files: list[Path], destination: Path) -> None:
    with destination.open("wb") as out_f:
        for pgn in sorted(pgn_files):
            with pgn.open("rb") as in_f:
                shutil.copyfileobj(in_f, out_f)
            out_f.write(b"\n")


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    ext = default_exe_suffix()

    parser = argparse.ArgumentParser(description="Run Fastchess SPRT match and Ordo ratings.")
    parser.add_argument(
        "--save-base",
        nargs="?",
        const="base",
        default=None,
        metavar="TAG",
        help="Save --patch binary as engines/bully-base (and engines/bully-<TAG> if TAG given).",
    )
    parser.add_argument(
        "--base",
        type=Path,
        default=repo_root / "engines" / f"bully-base{ext}",
        help="Baseline engine binary.",
    )
    parser.add_argument(
        "--patch",
        type=Path,
        default=repo_root / "build" / f"bully{ext}",
        help="Candidate patch engine binary.",
    )
    parser.add_argument("--base-name", default="Base", help="Display name for Base engine.")
    parser.add_argument("--patch-name", default="Patch", help="Display name for Patch engine.")
    parser.add_argument("--tc", default="4+0.04", help="Time control (e.g., 4+0.04 or 8+0.08).")
    parser.add_argument(
        "--concurrency",
        type=int,
        default=max(1, (os.cpu_count() or 2) // 2),
        help="Concurrent games to run.",
    )
    parser.add_argument("--rounds", type=int, default=500, help="Max rounds (2 games per round).")
    parser.add_argument("--elo0", type=float, default=0.0, help="SPRT lower bound (H0).")
    parser.add_argument("--elo1", type=float, default=10.0, help="SPRT upper bound (H1).")
    parser.add_argument("--no-sprt", action="store_true", help="Run fixed rounds without SPRT.")
    parser.add_argument(
        "--book",
        type=Path,
        default=repo_root / "books" / "noob_3moves.epd",
        help="EPD opening book path.",
    )
    parser.add_argument("--fastchess", type=Path, default=None, help="Path to fastchess binary.")
    parser.add_argument("--ordo", type=Path, default=None, help="Path to ordo binary.")
    parser.add_argument("--anchor-elo", type=float, default=0.0, help="Anchor Elo for Base/pool.")
    parser.add_argument(
        "--record-history",
        action="store_true",
        help="Archive match PGN in results/history/ and compute cumulative Ordo table.",
    )
    args = parser.parse_args()

    engines_dir = repo_root / "engines"
    results_dir = repo_root / "results"
    engines_dir.mkdir(parents=True, exist_ok=True)
    results_dir.mkdir(parents=True, exist_ok=True)

    args.base = args.base.resolve()
    args.patch = args.patch.resolve()
    args.book = args.book.resolve()

    if not args.patch.is_file():
        print(f"ERROR: Patch binary not found: {args.patch}", file=sys.stderr)
        return 1

    if args.save_base is not None:
        base_dest = engines_dir / f"bully-base{ext}"
        shutil.copy2(args.patch, base_dest)
        print(f"Saved baseline binary: {base_dest}")
        if args.save_base != "base":
            tag_dest = engines_dir / f"bully-{args.save_base}{ext}"
            shutil.copy2(args.patch, tag_dest)
            print(f"Archived milestone binary: {tag_dest}")
        return 0

    if not args.base.is_file():
        print(
            f"ERROR: Base binary not found at {args.base}.\n"
            f"Run `python3 scripts/sprt.py --save-base` first to snapshot a baseline.",
            file=sys.stderr,
        )
        return 1

    fastchess_bin = resolve_tool(
        args.fastchess, repo_root / "tools" / f"fastchess{ext}", "fastchess"
    )
    if fastchess_bin is None:
        print("ERROR: fastchess binary not found in tools/ or PATH.", file=sys.stderr)
        return 1

    safe_tag = "".join(c if c.isalnum() or c in "._-" else "_" for c in args.patch_name)
    pgn_path = results_dir / f"match_{safe_tag}.pgn"

    # Put Patch as Engine 1 and Base as Engine 2 so Fastchess Elo & SPRT test (Patch - Base).
    cmd: list[str] = [
        str(fastchess_bin),
        "-config",
        "discard=true",
        "-engine",
        f"cmd={args.patch}",
        f"name={args.patch_name}",
        "-engine",
        f"cmd={args.base}",
        f"name={args.base_name}",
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
        cmd.extend(["-openings", f"file={args.book}", "format=epd", "order=random"])

    if not args.no_sprt:
        cmd.extend(
            [
                "-sprt",
                f"elo0={args.elo0}",
                f"elo1={args.elo1}",
                "alpha=0.05",
                "beta=0.05",
            ]
        )

    print("=== Running Fastchess Match ===", flush=True)
    print(" ".join(cmd) + "\n", flush=True)
    fc_res = subprocess.run(cmd, cwd=results_dir, check=False)
    if fc_res.returncode != 0:
        return fc_res.returncode

    ordo_bin = resolve_tool(args.ordo, repo_root / "tools" / f"ordo{ext}", "ordo")
    if ordo_bin is None or not pgn_path.is_file():
        return 0

    target_pgn = pgn_path
    anchor_name = args.base_name
    rating_txt = results_dir / f"ratings_{safe_tag}.txt"

    if args.record_history:
        history_dir = results_dir / "history"
        history_dir.mkdir(parents=True, exist_ok=True)
        archived_pgn = history_dir / f"{safe_tag}_vs_{args.base_name}.pgn"
        shutil.copy2(pgn_path, archived_pgn)
        all_pgns = list(history_dir.glob("*.pgn"))
        combined_pgn = results_dir / "combined_history.pgn"
        combine_pgns(all_pgns, combined_pgn)
        target_pgn = combined_pgn
        rating_txt = results_dir / "ratings_history.txt"

    ordo_cmd = [
        str(ordo_bin),
        "-q",
        "-a",
        str(args.anchor_elo),
        "-A",
        anchor_name,
        "-p",
        str(target_pgn),
        "-o",
        str(rating_txt),
    ]
    subprocess.run(ordo_cmd, check=False)
    if rating_txt.is_file():
        print(f"\n=== Ordo Ratings ({rating_txt.name}) ===")
        print(rating_txt.read_text(encoding="utf-8"))

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
