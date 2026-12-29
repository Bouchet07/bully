#!/usr/bin/env python3
"""Generate structured GitHub Release notes from Conventional Commits and HISTORY.md.

Extracts grouped changes since the previous `v*` tag, inline `Elo:` and `Bench:`
commit trailers, and cumulative Ordo metrics from HISTORY.md.
Uses only the Python 3 standard library.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path


def find_git() -> str:
    found = shutil.which("git")
    if found:
        return found
    if os.name == "nt":
        for candidate in (
            Path("C:/Program Files/Git/cmd/git.exe"),
            Path("C:/Program Files/Git/bin/git.exe"),
        ):
            if candidate.is_file():
                return str(candidate)
    return "git"


GIT_BIN = find_git()

CC_RE = re.compile(
    r"^(?P<type>feat|fix|perf|refactor|test|build|ci|docs|style|chore|revert)"
    r"(?:\((?P<scope>[a-z0-9_-]+)\))?(?P<breaking>!)?:\s*(?P<summary>.+)$"
)
ELO_TRAILER_RE = re.compile(r"^Elo:\s*(.+)$", re.IGNORECASE | re.MULTILINE)
ELO_NUMBER_RE = re.compile(r"^([+-]?\d+(?:\.\d+)?)")
SPEEDUP_TRAILER_RE = re.compile(r"^Speedup:\s*(.+)$", re.IGNORECASE | re.MULTILINE)
BENCH_TRAILER_RE = re.compile(r"^Bench:\s*(.+)$", re.IGNORECASE | re.MULTILINE)
GAMES_TRAILER_RE = re.compile(r"^Games:\s*(.+)$", re.IGNORECASE | re.MULTILINE)

SECTIONS: list[tuple[str, tuple[str, ...]]] = [
    ("Features", ("feat",)),
    ("Performance", ("perf",)),
    ("Bug Fixes", ("fix",)),
    ("Refactoring", ("refactor",)),
    ("Build, CI & Tooling", ("build", "ci", "test", "docs", "style", "chore", "revert")),
]


def run_git(repo_root: Path, args: list[str]) -> str:
    proc = subprocess.run(
        [GIT_BIN, *args],
        cwd=repo_root,
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    if proc.returncode != 0:
        return ""
    return proc.stdout.strip()


def resolve_commit_range(repo_root: Path, tag: str) -> tuple[str | None, str]:
    tag_exists = bool(run_git(repo_root, ["rev-parse", "--verify", "--quiet", f"refs/tags/{tag}"]))
    end_ref = tag if tag_exists else "HEAD"

    merged_tags_raw = run_git(
        repo_root, ["tag", "--merged", end_ref, "--list", "v*", "--sort=-version:refname"]
    )
    prev_tag: str | None = None
    for candidate in merged_tags_raw.splitlines():
        candidate = candidate.strip()
        if candidate and candidate != tag:
            prev_tag = candidate
            break

    git_range = f"{prev_tag}..{end_ref}" if prev_tag else end_ref
    return prev_tag, git_range


def parse_history_row(history_path: Path, tag: str) -> dict[str, str] | None:
    if not history_path.is_file():
        return None

    for line in history_path.read_text(encoding="utf-8").splitlines():
        if not line.startswith("|") or f"`{tag}`" not in line:
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) >= 5:
            return {
                "version": cells[0],
                "summary": cells[1],
                "bench_nodes": cells[2],
                "ordo_elo": cells[3],
                "notes": cells[4],
            }
    return None


def collect_commits(repo_root: Path, git_range: str) -> list[dict[str, str]]:
    fmt = "%h\x1f%s\x1f%b\x1e"
    raw = run_git(repo_root, ["log", "--reverse", f"--format={fmt}", git_range])
    commits: list[dict[str, str]] = []
    if not raw:
        return commits

    for record in raw.split("\x1e"):
        record = record.strip()
        if not record:
            continue
        parts = record.split("\x1f")
        if len(parts) < 2:
            continue
        short_hash = parts[0].strip()
        subject = parts[1].strip()
        body = parts[2].strip() if len(parts) >= 3 else ""

        if subject.startswith("Merge ") or subject == "Initial commit":
            continue

        elo_match = ELO_TRAILER_RE.search(body)
        speedup_match = SPEEDUP_TRAILER_RE.search(body)
        bench_match = BENCH_TRAILER_RE.search(body)
        games_match = GAMES_TRAILER_RE.search(body)

        cc = CC_RE.match(subject)
        if cc:
            c_type = cc.group("type")
            scope = cc.group("scope") or ""
            summary = cc.group("summary")
        else:
            c_type = "chore"
            scope = ""
            summary = subject

        commits.append(
            {
                "hash": short_hash,
                "type": c_type,
                "scope": scope,
                "summary": summary,
                "elo": elo_match.group(1).strip() if elo_match else "",
                "speedup": speedup_match.group(1).strip() if speedup_match else "",
                "bench": bench_match.group(1).strip() if bench_match else "",
                "games": games_match.group(1).strip() if games_match else "",
            }
        )
    return commits


def build_release_notes(repo_root: Path, tag: str) -> str:
    prev_tag, git_range = resolve_commit_range(repo_root, tag)
    commits = collect_commits(repo_root, git_range)
    history_row = parse_history_row(repo_root / "HISTORY.md", tag)

    latest_bench = ""
    elo_deltas: list[float] = []
    for c in commits:
        if c["bench"]:
            latest_bench = c["bench"]
        if c["elo"]:
            num_m = ELO_NUMBER_RE.match(c["elo"])
            if num_m:
                elo_deltas.append(float(num_m.group(1)))

    lines: list[str] = [f"# Bully {tag}", ""]

    # 1. Highlights & Metrics section
    metrics: list[str] = []
    if history_row:
        metrics.append(f"- **Summary**: {history_row['summary']}")
        metrics.append(f"- **Cumulative Ordo Elo**: {history_row['ordo_elo']}")
        metrics.append(f"- **Deterministic `bench` Nodes**: {history_row['bench_nodes']}")
        if history_row["notes"]:
            metrics.append(f"- **Notes**: {history_row['notes']}")
    else:
        if elo_deltas:
            total_elo = sum(elo_deltas)
            metrics.append(
                f"- **Sum of Patch Elo Gains ({len(elo_deltas)} patches)**: `{total_elo:+.1f} Elo`"
            )
        if latest_bench:
            metrics.append(f"- **Deterministic `bench` Signature**: `{latest_bench}`")

    if prev_tag:
        metrics.append(f"- **Commit Range**: `{prev_tag}..{tag}` ({len(commits)} atomic commits)")

    if metrics:
        lines.append("## Highlights & Metrics")
        lines.append("")
        lines.extend(metrics)
        lines.append("")

    # 2. Grouped Conventional Commits
    for title, allowed_types in SECTIONS:
        group = [c for c in commits if c["type"] in allowed_types]
        if not group:
            continue
        lines.append(f"## {title}")
        lines.append("")
        for c in group:
            prefix = f"**{c['scope']}**: " if c["scope"] else ""
            badges: list[str] = []
            if c["elo"]:
                badges.append(f"**Elo: {c['elo']}**")
            if c["games"]:
                badges.append(f"`{c['games']}`")
            if c["speedup"]:
                badges.append(f"**Speedup: {c['speedup']}**")
            if c["bench"]:
                badges.append(f"`Bench: {c['bench']}`")
            badge_str = f" — {' | '.join(badges)}" if badges else ""
            lines.append(f"- {prefix}{c['summary']} (`{c['hash']}`){badge_str}")
        lines.append("")

    # 3. Binary Download Guide
    lines.extend(
        [
            "## Pre-compiled Binaries",
            "",
            "| File | Platform & Architecture | Recommended Hardware |",
            "| :--- | :--- | :--- |",
            "| `bully-windows-x86-64-v3.exe` | Windows x64 (`AVX2`) | Modern Intel (Haswell 2013+) & AMD (Zen+) PCs |",
            "| `bully-windows-x86-64.exe` | Windows x64 (`SSE2`) | Older 64-bit Windows CPUs |",
            "| `bully-linux-x86-64-v3` | Linux x64 Static (`AVX2`) | Modern Intel & AMD Linux systems |",
            "| `bully-linux-x86-64` | Linux x64 Static (`SSE2`) | Universal 64-bit Linux compatibility |",
            "| `bully-macos-universal` | macOS Universal (`arm64` + `x86_64`) | Apple Silicon (M1–M4) & Intel Macs |",
            "",
            "Verify downloads against `SHA256SUMS.txt`.",
            "",
        ]
    )

    return "\n".join(lines)


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent

    parser = argparse.ArgumentParser(description="Generate Bully release notes from Git history.")
    parser.add_argument("--tag", default="v0.1.0", help="Target release tag (e.g., v0.1.0).")
    parser.add_argument(
        "--output",
        type=Path,
        default=None,
        help="Optional output markdown file path (prints to stdout if omitted).",
    )
    args = parser.parse_args()

    notes = build_release_notes(repo_root, args.tag)
    if args.output is not None:
        args.output.write_text(notes, encoding="utf-8")
        print(f"Wrote release notes for {args.tag} to {args.output}")
    else:
        sys.stdout.write(notes)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
