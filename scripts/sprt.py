#!/usr/bin/env python3
"""Automated Fastchess SPRT match runner and Ordo rating calculator for Bully.

Tracks baseline identity (`engines/bully-base.name`), parses full match statistics
(Elo, nElo, W/L/D, Pentanomial, LLR), appends structured records to
`results/matches.jsonl`, computes anchored Ordo tables, and prints ready-to-paste
Git commit trailers. Cross-platform using only the Python 3 standard library.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path
from typing import Any

ELO_RE = re.compile(
    r"^Elo:\s*([+-]?\d+\.\d+|[-+]?nan)\s*\+/-\s*(\d+\.\d+|nan)"
    r"(?:,\s*nElo:\s*([+-]?\d+\.\d+|[-+]?nan)\s*\+/-\s*(\d+\.\d+|nan))?"
)
LOS_RE = re.compile(r"^LOS:\s*(\S+)\s*%,\s*DrawRatio:\s*(\S+)\s*%")
GAMES_RE = re.compile(
    r"^Games:\s*(\d+),\s*Wins:\s*(\d+),\s*Losses:\s*(\d+),\s*Draws:\s*(\d+),"
    r"\s*Points:\s*([\d.]+)\s*\(([\d.]+)\s*%\)"
)
PTNML_RE = re.compile(r"^Ptnml\(0-2\):\s*\[(\d+),\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)\]")
LLR_RE = re.compile(
    r"^LLR:\s*([+-]?\d+\.\d+)\s*\([^)]*\)\s*\(([+-]?\d+\.\d+),\s*([+-]?\d+\.\d+)\)"
)
SPRT_VERDICT_RE = re.compile(r"\b(H0|H1)\s+was\s+accepted\b")


def default_exe_suffix() -> str:
    return ".exe" if os.name == "nt" else ""


def sanitize_tag(name: str) -> str:
    return "".join(c if c.isalnum() or c in "._-" else "_" for c in name)


def resolve_tool(explicit: Path | None, local_path: Path, command_name: str) -> Path | None:
    if explicit is not None:
        return explicit if explicit.is_file() else None
    if local_path.is_file():
        return local_path
    found = shutil.which(command_name)
    return Path(found) if found else None


def run_git(repo_root: Path, args: list[str]) -> str:
    proc = subprocess.run(
        ["git", *args],
        cwd=repo_root,
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    return proc.stdout.strip() if proc.returncode == 0 else ""


def detect_git_label(repo_root: Path) -> str:
    exact_tag = run_git(repo_root, ["describe", "--tags", "--exact-match", "HEAD"])
    short_hash = run_git(repo_root, ["rev-parse", "--short", "HEAD"])
    dirty = bool(run_git(repo_root, ["status", "--porcelain", "--untracked-files=no"]))
    base_label = exact_tag or short_hash or "unknown"
    return f"{base_label}-dirty" if dirty else base_label


def combine_pgns(pgn_files: list[Path], destination: Path) -> None:
    with destination.open("wb") as out_f:
        for pgn in sorted(pgn_files):
            with pgn.open("rb") as in_f:
                shutil.copyfileobj(in_f, out_f)
            out_f.write(b"\n")


def pgn_contains_player(pgn_path: Path, player_name: str) -> bool:
    needle_w = f'[White "{player_name}"]'.encode("utf-8")
    needle_b = f'[Black "{player_name}"]'.encode("utf-8")
    with pgn_path.open("rb") as f:
        for line in f:
            if needle_w in line or needle_b in line:
                return True
    return False


def parse_float_or_none(raw: str | None) -> float | None:
    if raw is None or raw.startswith("-") and raw.strip("-") == "" or "nan" in raw.lower():
        return None
    try:
        val = float(raw)
        return 0.0 if val == 0.0 else val
    except ValueError:
        return None


def parse_fastchess_stats(lines: list[str]) -> dict[str, Any]:
    stats: dict[str, Any] = {}
    for line in lines:
        stripped = line.strip()
        if m := ELO_RE.match(stripped):
            stats["elo"] = parse_float_or_none(m.group(1))
            stats["elo_error"] = parse_float_or_none(m.group(2))
            stats["nelo"] = parse_float_or_none(m.group(3))
            stats["nelo_error"] = parse_float_or_none(m.group(4))
        elif m := LOS_RE.match(stripped):
            stats["los_pct"] = parse_float_or_none(m.group(1))
            stats["draw_ratio_pct"] = parse_float_or_none(m.group(2))
        elif m := GAMES_RE.match(stripped):
            stats["games"] = int(m.group(1))
            stats["wins"] = int(m.group(2))
            stats["losses"] = int(m.group(3))
            stats["draws"] = int(m.group(4))
            stats["points"] = float(m.group(5))
            stats["points_pct"] = float(m.group(6))
        elif m := PTNML_RE.match(stripped):
            stats["pentanomial"] = [int(m.group(i)) for i in range(1, 6)]
        elif m := LLR_RE.match(stripped):
            stats["llr"] = float(m.group(1))
            stats["llr_bounds"] = [float(m.group(2)), float(m.group(3))]

        if vm := SPRT_VERDICT_RE.search(stripped):
            stats["sprt_verdict"] = vm.group(1)

    return stats


def parse_ordo_player_elo(rating_txt: Path, player_name: str) -> tuple[float | None, float | None]:
    if not rating_txt.is_file():
        return None, None
    has_error_col = False
    for line in rating_txt.read_text(encoding="utf-8").splitlines():
        tokens = line.split()
        if ":" not in tokens:
            continue
        colon_idx = tokens.index(":")
        if tokens[0] == "#":
            has_error_col = "ERROR" in tokens[colon_idx + 1 :]
            continue
        row_name = " ".join(tokens[1:colon_idx])
        if row_name == player_name and len(tokens) > colon_idx + 1:
            rating = parse_float_or_none(tokens[colon_idx + 1])
            err = (
                parse_float_or_none(tokens[colon_idx + 2])
                if has_error_col and len(tokens) > colon_idx + 2
                else None
            )
            return rating, err
    return None, None


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    ext = default_exe_suffix()

    parser = argparse.ArgumentParser(description="Run Fastchess SPRT match and Ordo ratings.")
    parser.add_argument(
        "--save-base",
        nargs="?",
        const="auto",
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
    parser.add_argument(
        "--base-name",
        default=None,
        help="Display name for Base (defaults to saved engines/bully-base.name).",
    )
    parser.add_argument(
        "--patch-name",
        default=None,
        help="Display name for Patch (defaults to current Git tag/short hash).",
    )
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
    parser.add_argument(
        "--anchor-name",
        default="v0.1.0",
        help="Global anchor engine name for cumulative --record-history Ordo ratings.",
    )
    parser.add_argument("--anchor-elo", type=float, default=0.0, help="Anchor Elo rating.")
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
    base_name_file = engines_dir / "bully-base.name"

    args.base = args.base.resolve()
    args.patch = args.patch.resolve()
    args.book = args.book.resolve()

    if not args.patch.is_file():
        print(f"ERROR: Patch binary not found: {args.patch}", file=sys.stderr)
        return 1

    if args.save_base is not None:
        base_dest = engines_dir / f"bully-base{ext}"
        shutil.copy2(args.patch, base_dest)
        label = detect_git_label(repo_root) if args.save_base == "auto" else args.save_base
        base_name_file.write_text(f"{label}\n", encoding="utf-8")
        print(f"Saved baseline binary : {base_dest} (identity: {label})")
        if args.save_base != "auto":
            tag_dest = engines_dir / f"bully-{sanitize_tag(args.save_base)}{ext}"
            shutil.copy2(args.patch, tag_dest)
            print(f"Archived tag binary   : {tag_dest}")
        return 0

    if not args.base.is_file():
        print(
            f"ERROR: Base binary not found at {args.base}.\n"
            f"Run `python3 scripts/sprt.py --save-base` first to snapshot a baseline.",
            file=sys.stderr,
        )
        return 1

    saved_base_name = (
        base_name_file.read_text(encoding="utf-8").strip() if base_name_file.is_file() else ""
    )
    base_name = args.base_name or saved_base_name or "Base"
    patch_name = args.patch_name or detect_git_label(repo_root)
    if patch_name == base_name:
        patch_name = f"{patch_name}-patch"

    fastchess_bin = resolve_tool(
        args.fastchess, repo_root / "tools" / f"fastchess{ext}", "fastchess"
    )
    if fastchess_bin is None:
        print("ERROR: fastchess binary not found in tools/ or PATH.", file=sys.stderr)
        return 1

    safe_patch = sanitize_tag(patch_name)
    safe_base = sanitize_tag(base_name)
    pgn_path = results_dir / f"match_{safe_patch}_vs_{safe_base}.pgn"

    # Put Patch as Engine 1 and Base as Engine 2 so Fastchess Elo & SPRT measure (Patch - Base).
    cmd: list[str] = [
        str(fastchess_bin),
        "-config",
        "discard=true",
        "-engine",
        f"cmd={args.patch}",
        f"name={patch_name}",
        "-engine",
        f"cmd={args.base}",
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

    print(f"=== Running Fastchess Match: {patch_name} vs {base_name} ===", flush=True)
    print(" ".join(cmd) + "\n", flush=True)

    captured_lines: list[str] = []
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
            captured_lines.append(line)
        fc_returncode = proc.wait()

    if fc_returncode != 0:
        return fc_returncode

    stats = parse_fastchess_stats(captured_lines)

    ordo_bin = resolve_tool(args.ordo, repo_root / "tools" / f"ordo{ext}", "ordo")
    ordo_delta: float | None = None
    ordo_err: float | None = None
    cumulative_ordo: float | None = None

    if ordo_bin is not None and pgn_path.is_file():
        # 1. Head-to-head Ordo delta (Base anchored at 0.0)
        pair_rating_txt = results_dir / f"ratings_{safe_patch}_vs_{safe_base}.txt"
        subprocess.run(
            [
                str(ordo_bin),
                "-q",
                "-W",
                "-D",
                "-s",
                "200",
                "-a",
                "0.0",
                "-A",
                base_name,
                "-p",
                str(pgn_path),
                "-o",
                str(pair_rating_txt),
            ],
            check=False,
        )
        if pair_rating_txt.is_file():
            ordo_delta, ordo_err = parse_ordo_player_elo(pair_rating_txt, patch_name)
            print(f"\n=== Head-to-Head Ordo ({pair_rating_txt.name}) ===")
            print(pair_rating_txt.read_text(encoding="utf-8"))

        # 2. Optional cumulative multi-commit/milestone history Ordo anchored at --anchor-name
        if args.record_history:
            history_dir = results_dir / "history"
            history_dir.mkdir(parents=True, exist_ok=True)
            archived_pgn = history_dir / f"{safe_patch}_vs_{safe_base}.pgn"
            shutil.copy2(pgn_path, archived_pgn)
            all_pgns = list(history_dir.glob("*.pgn"))
            combined_pgn = results_dir / "combined_history.pgn"
            combine_pgns(all_pgns, combined_pgn)

            eff_anchor = (
                args.anchor_name
                if pgn_contains_player(combined_pgn, args.anchor_name)
                else base_name
            )
            history_txt = results_dir / "ratings_history.txt"
            subprocess.run(
                [
                    str(ordo_bin),
                    "-q",
                    "-W",
                    "-D",
                    "-s",
                    "200",
                    "-a",
                    str(args.anchor_elo),
                    "-A",
                    eff_anchor,
                    "-p",
                    str(combined_pgn),
                    "-o",
                    str(history_txt),
                ],
                check=False,
            )
            if history_txt.is_file():
                cumulative_ordo, _ = parse_ordo_player_elo(history_txt, patch_name)
                print(f"\n=== Cumulative Ordo History (anchored at {eff_anchor}={args.anchor_elo}) ===")
                print(history_txt.read_text(encoding="utf-8"))

    # 3. Append structured match record to results/matches.jsonl
    record: dict[str, Any] = {
        "timestamp_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "git_head": run_git(repo_root, ["rev-parse", "--short", "HEAD"]),
        "patch_name": patch_name,
        "base_name": base_name,
        "tc": args.tc,
        "book": args.book.name if args.book.is_file() else None,
        "sprt_bounds": None if args.no_sprt else [args.elo0, args.elo1],
        **stats,
        "ordo_delta_elo": ordo_delta,
        "ordo_delta_error": ordo_err,
        "cumulative_ordo_elo": cumulative_ordo,
    }
    ledger_path = results_dir / "matches.jsonl"
    with ledger_path.open("a", encoding="utf-8") as lf:
        lf.write(json.dumps(record) + "\n")

    # 4. Print ready-to-paste Git commit trailers
    elo_val = stats.get("elo")
    elo_err = stats.get("elo_error")
    if elo_val is None and ordo_delta is not None:
        elo_val, elo_err = ordo_delta, ordo_err

    if elo_val is not None:
        mode_label = (
            f"Fastchess fixed {stats.get('games', args.rounds * 2)}g"
            if args.no_sprt
            else f"Fastchess SPRT [{args.elo0:g}, {args.elo1:g}]"
        )
        err_part = f" +/- {elo_err:.1f}" if elo_err is not None else ""
        print("=== Commit Trailers (copy into commit body) ===")
        print(f"Elo: {elo_val:+.1f}{err_part} ({args.tc}, {mode_label})")
        if "games" in stats:
            ptnml = stats.get("pentanomial")
            ptnml_part = f" | Ptnml: {ptnml}" if ptnml else ""
            print(
                f"Games: {stats['games']} "
                f"(W: {stats['wins']}, L: {stats['losses']}, D: {stats['draws']})"
                f"{ptnml_part}"
            )
        print(f"\nLogged match record to: {ledger_path}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
