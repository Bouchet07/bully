#!/usr/bin/env python3
"""Counterbalanced A/B speed benchmark (`Patch` vs `HEAD`).

Automatically compiles `build/bully` (Patch) and caches `HEAD` (Base) with the
same compiler flags, measures relative `%` speedup across interleaved pairs,
and stages `Speedup:` for automatic insertion on the next `git commit`.
"""

from __future__ import annotations

import argparse
import re
import statistics
import subprocess
import sys
from pathlib import Path

from _common import build_git_ref, ensure_patch_built, save_pending_trailers

BENCH_RE = re.compile(r"(\d+)\s+nodes\s+(\d+)\s+nps")
LEGACY_NODES_RE = re.compile(r"Nodes searched:\s*(\d+)")
LEGACY_NPS_RE = re.compile(r"NPS:\s*(\d+)")


def run_bench(binary: Path, depth: int | None) -> tuple[int, int]:
    cmd = [str(binary), "bench"]
    if depth is not None:
        cmd.append(str(depth))
    proc = subprocess.run(cmd, capture_output=True, text=True, check=True)
    if m := BENCH_RE.search(proc.stdout):
        return int(m.group(1)), int(m.group(2))
    nodes_m = LEGACY_NODES_RE.search(proc.stdout)
    nps_m = LEGACY_NPS_RE.search(proc.stdout)
    if not nodes_m or not nps_m:
        raise RuntimeError(f"Could not parse bench output from {binary}:\n{proc.stdout}")
    return int(nodes_m.group(1)), int(nps_m.group(1))


def main() -> int:
    parser = argparse.ArgumentParser(description="Measure relative % speedup against HEAD.")
    parser.add_argument("--base-ref", default="HEAD", help="Git ref for baseline (default: HEAD).")
    parser.add_argument("--base", type=Path, default=None, help="Optional explicit base binary.")
    parser.add_argument("--patch", type=Path, default=None, help="Optional explicit patch binary.")
    parser.add_argument("--runs", type=int, default=5, help="Interleaved A/B pairs (default: 5).")
    parser.add_argument("--depth", type=int, default=None, help="Optional custom bench depth.")
    args = parser.parse_args()

    if args.runs < 1:
        print("ERROR: --runs must be >= 1.", file=sys.stderr)
        return 1

    custom_binaries = args.base is not None or args.patch is not None
    patch_bin = args.patch.resolve() if args.patch is not None else ensure_patch_built()
    if args.base is not None:
        base_bin = args.base.resolve()
        base_label = str(args.base)
    else:
        base_bin, base_label = build_git_ref(args.base_ref)

    if not base_bin.is_file() or not patch_bin.is_file():
        print(f"ERROR: Binary not found (base={base_bin}, patch={patch_bin}).", file=sys.stderr)
        return 1

    patch_label = str(args.patch) if args.patch is not None else "Patch"
    print(f"=== Bully A/B Speed Benchmark ({patch_label} vs {base_label}) ===")
    run_bench(base_bin, args.depth)
    run_bench(patch_bin, args.depth)

    diffs: list[float] = []
    base_nodes = 0
    patch_nodes = 0

    for i in range(args.runs):
        if i % 2 == 0:
            b_nodes, b_nps = run_bench(base_bin, args.depth)
            p_nodes, p_nps = run_bench(patch_bin, args.depth)
            order = "Base -> Patch"
        else:
            p_nodes, p_nps = run_bench(patch_bin, args.depth)
            b_nodes, b_nps = run_bench(base_bin, args.depth)
            order = "Patch -> Base"

        base_nodes, patch_nodes = b_nodes, p_nodes
        pct = ((p_nps / b_nps) - 1.0) * 100.0
        diffs.append(pct)
        print(f"Pair {i + 1:2d} ({order}): {pct:+6.2f}%")

    med_diff = statistics.median(diffs)
    same_nodes = base_nodes == patch_nodes
    status = "EXACT MATCH" if same_nodes else "CHANGED (not a pure speed refactor!)"

    print("\n--- Summary ---")
    print(f"Nodes   : Base={base_nodes:,d} | Patch={patch_nodes:,d} ({status})")
    print(f"Speedup : {med_diff:+.2f}% median (range [{min(diffs):+.2f}%, {max(diffs):+.2f}%])")

    if same_nodes and not custom_binaries and args.base_ref == "HEAD":
        trailer = (
            f"Speedup: {med_diff:+.2f}% median "
            f"({args.runs} pairs, range [{min(diffs):+.2f}%, {max(diffs):+.2f}%])"
        )
        saved = save_pending_trailers([trailer])
        if saved is not None:
            print(f"\nStaged '{trailer}' -> {saved.name} (auto-inserted on next `git commit`).")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
