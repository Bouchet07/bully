#!/usr/bin/env python3
"""Interleaved A/B speed benchmark for Bully (`bench`).

Runs Base and Patch binaries back-to-back in counterbalanced order (A-B, B-A)
so relative NPS speedup (%) remains accurate even under laptop battery mode or
CPU thermal drift. Uses only the Python 3 standard library.
"""

from __future__ import annotations

import argparse
import ctypes
import os
import platform
import re
import statistics
import subprocess
import sys
from pathlib import Path

NODES_RE = re.compile(r"Nodes searched:\s*(\d+)")
NPS_RE = re.compile(r"NPS:\s*(\d+)")


def default_exe_suffix() -> str:
    return ".exe" if os.name == "nt" else ""


def detect_power_status() -> str:
    system = platform.system()
    if system == "Windows":
        class SystemPowerStatus(ctypes.Structure):
            _fields_ = [
                ("ACLineStatus", ctypes.c_byte),
                ("BatteryFlag", ctypes.c_byte),
                ("BatteryLifePercent", ctypes.c_byte),
                ("SystemStatusFlag", ctypes.c_byte),
                ("BatteryLifeTime", ctypes.c_ulong),
                ("BatteryFullLifeTime", ctypes.c_ulong),
            ]

        status = SystemPowerStatus()
        if ctypes.windll.kernel32.GetSystemPowerStatus(ctypes.byref(status)):
            pct = status.BatteryLifePercent
            pct_str = f" ({pct}%)" if 0 <= pct <= 100 else ""
            if status.ACLineStatus == 1:
                return f"AC Power{pct_str}"
            if status.ACLineStatus == 0:
                return f"On Battery{pct_str} [use relative A/B % rather than absolute NPS]"
        return "Unknown"

    if system == "Linux":
        ps_dir = Path("/sys/class/power_supply")
        if ps_dir.is_dir():
            for online_file in ps_dir.glob("*/online"):
                try:
                    if online_file.read_text(encoding="utf-8").strip() == "1":
                        return "AC Power"
                except OSError:
                    pass
            return "On Battery [use relative A/B % rather than absolute NPS]"

    return "Unknown"


def run_single_bench(binary: Path, depth: int | None) -> tuple[int, int]:
    cmd = [str(binary), "bench"]
    if depth is not None:
        cmd.append(str(depth))

    proc = subprocess.run(cmd, capture_output=True, text=True, check=False)
    if proc.returncode != 0:
        raise RuntimeError(f"{binary} exited with code {proc.returncode}:\n{proc.stderr}")

    nodes_match = NODES_RE.search(proc.stdout)
    nps_match = NPS_RE.search(proc.stdout)
    if not nodes_match or not nps_match:
        raise RuntimeError(f"Could not parse bench output from {binary}:\n{proc.stdout}")

    return int(nodes_match.group(1)), int(nps_match.group(1))


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent
    ext = default_exe_suffix()

    parser = argparse.ArgumentParser(description="Counterbalanced interleaved A/B bench runner.")
    parser.add_argument(
        "--base",
        type=Path,
        default=repo_root / "engines" / f"bully-base{ext}",
        help="Path to baseline binary.",
    )
    parser.add_argument(
        "--patch",
        type=Path,
        default=repo_root / "build" / f"bully{ext}",
        help="Path to candidate patch binary.",
    )
    parser.add_argument("--runs", type=int, default=5, help="Number of interleaved A/B pairs.")
    parser.add_argument("--depth", type=int, default=None, help="Optional custom bench depth.")
    args = parser.parse_args()

    if not args.base.is_file():
        print(f"ERROR: Base binary not found: {args.base}", file=sys.stderr)
        return 1
    if not args.patch.is_file():
        print(f"ERROR: Patch binary not found: {args.patch}", file=sys.stderr)
        return 1
    if args.runs < 1:
        print("ERROR: --runs must be >= 1.", file=sys.stderr)
        return 1

    print("=== Bully Interleaved A/B Benchmark ===")
    print(f"Power : {detect_power_status()}")
    print(f"Base  : {args.base}")
    print(f"Patch : {args.patch}")
    print(f"Pairs : {args.runs} (+ 1 warmup pair)\n")

    # Warmup pair
    run_single_bench(args.base, args.depth)
    run_single_bench(args.patch, args.depth)

    base_nps_samples: list[int] = []
    patch_nps_samples: list[int] = []
    pair_speedups: list[float] = []
    base_nodes = 0
    patch_nodes = 0

    for i in range(args.runs):
        if i % 2 == 0:
            b_nodes, b_nps = run_single_bench(args.base, args.depth)
            p_nodes, p_nps = run_single_bench(args.patch, args.depth)
            order = "Base -> Patch"
        else:
            p_nodes, p_nps = run_single_bench(args.patch, args.depth)
            b_nodes, b_nps = run_single_bench(args.base, args.depth)
            order = "Patch -> Base"

        base_nodes = b_nodes
        patch_nodes = p_nodes
        base_nps_samples.append(b_nps)
        patch_nps_samples.append(p_nps)
        pct = ((p_nps / b_nps) - 1.0) * 100.0
        pair_speedups.append(pct)
        print(
            f"Pair {i + 1:2d} ({order}): "
            f"Base={b_nps:>10,d} NPS | Patch={p_nps:>10,d} NPS | Diff={pct:+6.2f}%"
        )

    med_base = int(statistics.median(base_nps_samples))
    med_patch = int(statistics.median(patch_nps_samples))
    med_diff = statistics.median(pair_speedups)
    node_status = "EXACT MATCH" if base_nodes == patch_nodes else "CHANGED"

    print("\n--- Summary ---")
    print(f"Nodes      : Base={base_nodes:,d} | Patch={patch_nodes:,d} ({node_status})")
    print(f"Median NPS : Base={med_base:,d} | Patch={med_patch:,d}")
    print(
        f"Speedup    : {med_diff:+.2f}% median "
        f"(range [{min(pair_speedups):+.2f}%, {max(pair_speedups):+.2f}%])"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
