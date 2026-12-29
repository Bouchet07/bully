#!/usr/bin/env python3
"""Multi-version Ordo tournament runner for Bully release milestones (`HISTORY.md`).

Automatically compiles tagged releases (`v0.1.0`, `v0.2.0`, ...) from Git, plays
an unbiased fixed-round round-robin tournament in Fastchess, and prints the
globally anchored Ordo rating table (`v0.1.0` = 0.0 Elo).
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from pathlib import Path

from _common import REPO_ROOT, build_git_ref, resolve_tool, run_git


def discover_version_tags() -> list[str]:
    raw = run_git(["tag", "--list", "v*", "--sort=version:refname"])
    return [t.strip() for t in raw.splitlines() if t.strip()]


def main() -> int:
    parser = argparse.ArgumentParser(description="Compute unbiased Ordo ratings across versions.")
    parser.add_argument(
        "refs",
        nargs="*",
        help="Git tags/refs to compare (default: all `v*` tags + HEAD if ahead).",
    )
    parser.add_argument("--rounds", type=int, default=200, help="Rounds per pairing (2 games/round).")
    parser.add_argument("--tc", default="4+0.04", help="Time control (default: 4+0.04).")
    parser.add_argument(
        "--concurrency",
        type=int,
        default=max(1, (os.cpu_count() or 2) // 2),
        help="Concurrent games.",
    )
    parser.add_argument("--anchor", default="v0.1.0", help="Anchor player name (default: v0.1.0).")
    parser.add_argument("--anchor-elo", type=float, default=0.0, help="Anchor Elo (default: 0.0).")
    parser.add_argument(
        "--external",
        action="append",
        default=[],
        metavar="NAME=PATH",
        help="Optional external reference engine (e.g., --external Stockfish=third-party-engines/...).",
    )
    args = parser.parse_args()

    fastchess = resolve_tool(None, "fastchess")
    ordo = resolve_tool(None, "ordo")
    if fastchess is None or ordo is None:
        print("ERROR: Both fastchess and ordo must exist in tools/ or PATH.", file=sys.stderr)
        return 1

    refs = list(args.refs) if args.refs else discover_version_tags()
    if not args.refs:
        head_tag = ""
        try:
            head_tag = run_git(["describe", "--tags", "--exact-match", "HEAD"])
        except RuntimeError:
            pass
        if not head_tag:
            refs.append("HEAD")

    engines: list[tuple[str, Path]] = []
    seen_names: set[str] = set()
    for ref in refs:
        binary, label = build_git_ref(ref)
        if label not in seen_names:
            engines.append((label, binary))
            seen_names.add(label)

    for spec in args.external:
        if "=" not in spec:
            print(f"ERROR: --external expects NAME=PATH, got '{spec}'.", file=sys.stderr)
            return 1
        name, raw_path = spec.split("=", 1)
        ext_bin = Path(raw_path).resolve()
        if not ext_bin.is_file():
            print(f"ERROR: External engine not found: {ext_bin}", file=sys.stderr)
            return 1
        engines.append((name.strip(), ext_bin))

    if len(engines) < 2:
        print("ERROR: Need at least 2 versions/engines to run a tournament.", file=sys.stderr)
        return 1

    results_dir = REPO_ROOT / "results"
    results_dir.mkdir(parents=True, exist_ok=True)
    pgn_path = results_dir / "ordo_tournament.pgn"
    txt_path = results_dir / "ordo_ratings.txt"

    cmd = [str(fastchess), "-config", "discard=true"]
    for name, binary in engines:
        cmd.extend(["-engine", f"cmd={binary}", f"name={name}"])
    cmd.extend(
        [
            "-each",
            "proto=uci",
            f"tc={args.tc}",
            "-tournament",
            "roundrobin",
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
    )
    book = REPO_ROOT / "books" / "noob_3moves.epd"
    if book.is_file():
        cmd.extend(["-openings", f"file={book}", "format=epd", "order=random"])

    print(f"=== Running Ordo Milestone Tournament ({len(engines)} engines) ===", flush=True)
    rc = subprocess.run(cmd, cwd=results_dir, check=False).returncode
    if rc != 0:
        return rc

    anchor_name = args.anchor if any(n == args.anchor for n, _ in engines) else engines[0][0]
    subprocess.run(
        [
            str(ordo),
            "-q",
            "-W",
            "-D",
            "-s",
            "200",
            "-a",
            str(args.anchor_elo),
            "-A",
            anchor_name,
            "-p",
            str(pgn_path),
            "-o",
            str(txt_path),
        ],
        check=True,
    )
    print(f"\n=== Official Ordo Ratings (anchored at {anchor_name} = {args.anchor_elo}) ===")
    print(txt_path.read_text(encoding="utf-8"))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
