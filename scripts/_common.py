#!/usr/bin/env python3
"""Minimal shared build-cache and pending-trailer helpers for Bully scripts.

Compiles any Git commit/tag into `engines/cache/` using the exact same compiler
and CMake settings as `build/`, and stages commit trailers in
`results/pending_trailers.txt` for `.githooks/prepare-commit-msg`.
"""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
EXE_EXT = ".exe" if os.name == "nt" else ""


def read_cmake_cache(build_dir: Path) -> dict[str, str]:
    cache_file = build_dir / "CMakeCache.txt"
    entries: dict[str, str] = {}
    if not cache_file.is_file():
        return entries
    for line in cache_file.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line or line.startswith(("#", "//")) or "=" not in line:
            continue
        lhs, val = line.split("=", 1)
        key = lhs.split(":", 1)[0].strip()
        entries[key] = val.strip()
    return entries


def find_git() -> str:
    found = shutil.which("git")
    if found:
        return found
    if os.name == "nt":
        for candidate in (
            Path("C:/Program Files/Git/cmd/git.exe"),
            Path("C:/Program Files/Git/bin/git.exe"),
            Path("C:/msys64/usr/bin/git.exe"),
        ):
            if candidate.is_file():
                return str(candidate)
    return "git"


GIT_BIN = find_git()


def build_env(cmake_vars: dict[str, str]) -> dict[str, str]:
    env = os.environ.copy()
    extra_dirs: list[str] = []
    for key in ("CMAKE_CXX_COMPILER", "CMAKE_MAKE_PROGRAM"):
        raw = cmake_vars.get(key, "")
        if raw:
            parent = str(Path(raw).resolve().parent)
            if parent not in extra_dirs:
                extra_dirs.append(parent)
    if os.name == "nt":
        for win_dir in (Path("C:/msys64/ucrt64/bin"), Path(GIT_BIN).parent):
            if win_dir.is_dir() and str(win_dir) not in extra_dirs:
                extra_dirs.append(str(win_dir))
    if extra_dirs:
        env["PATH"] = os.pathsep.join([*extra_dirs, env.get("PATH", "")])
    return env


def run_git(args: list[str], cwd: Path = REPO_ROOT) -> str:
    proc = subprocess.run(
        [GIT_BIN, *args],
        cwd=cwd,
        capture_output=True,
        text=True,
        encoding="utf-8",
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)} failed: {proc.stderr.strip()}")
    return proc.stdout.strip()


def ensure_patch_built(build_dir: Path | None = None) -> Path:
    bdir = (build_dir or (REPO_ROOT / "build")).resolve()
    cmake_vars = read_cmake_cache(bdir)
    env = build_env(cmake_vars)

    if not (bdir / "CMakeCache.txt").is_file():
        subprocess.run(
            ["cmake", "-B", str(bdir), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"],
            cwd=REPO_ROOT,
            env=env,
            check=True,
        )

    subprocess.run(
        ["cmake", "--build", str(bdir), "--target", "bully", "--parallel"],
        cwd=REPO_ROOT,
        env=env,
        check=True,
    )

    for candidate in (bdir / f"bully{EXE_EXT}", bdir / "Release" / f"bully{EXE_EXT}"):
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"Compiled binary not found under {bdir}")


def build_git_ref(ref: str = "HEAD", build_dir: Path | None = None) -> tuple[Path, str]:
    bdir = (build_dir or (REPO_ROOT / "build")).resolve()
    cmake_vars = read_cmake_cache(bdir)
    env = build_env(cmake_vars)

    full_sha = run_git(["rev-parse", "--verify", f"{ref}^{{commit}}"])
    short_sha = full_sha[:7]
    try:
        exact_tag = run_git(["describe", "--tags", "--exact-match", full_sha])
    except RuntimeError:
        exact_tag = ""
    label = exact_tag or (ref if ref != "HEAD" else short_sha)

    compiler = cmake_vars.get("CMAKE_CXX_COMPILER", "default")
    arch = cmake_vars.get("BULLY_ARCH", "native")
    generator = cmake_vars.get("CMAKE_GENERATOR", "Ninja")
    make_prog = cmake_vars.get("CMAKE_MAKE_PROGRAM", "")
    cfg_sig = hashlib.sha1(f"{compiler}|{arch}".encode("utf-8")).hexdigest()[:6]

    cache_dir = REPO_ROOT / "engines" / "cache"
    cache_dir.mkdir(parents=True, exist_ok=True)
    cached_bin = cache_dir / f"bully-{short_sha}-{cfg_sig}{EXE_EXT}"
    if cached_bin.is_file():
        return cached_bin, label

    wt_dir = cache_dir / f"_wt_{short_sha}"
    tmp_build = cache_dir / f"_build_{short_sha}"
    shutil.rmtree(wt_dir, ignore_errors=True)
    shutil.rmtree(tmp_build, ignore_errors=True)

    print(f"Building {label} ({short_sha}) into cache...", flush=True)
    try:
        subprocess.run(
            [GIT_BIN, "worktree", "add", "--quiet", "--detach", str(wt_dir), full_sha],
            cwd=REPO_ROOT,
            check=True,
        )
        cfg_cmd = [
            "cmake",
            "-S",
            str(wt_dir),
            "-B",
            str(tmp_build),
            "-G",
            generator,
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DBULLY_ARCH={arch}",
            "-DBULLY_BUILD_TESTS=OFF",
        ]
        if compiler != "default":
            cfg_cmd.append(f"-DCMAKE_CXX_COMPILER={compiler}")
        if make_prog:
            cfg_cmd.append(f"-DCMAKE_MAKE_PROGRAM={make_prog}")

        subprocess.run(cfg_cmd, cwd=REPO_ROOT, env=env, stdout=subprocess.DEVNULL, check=True)
        subprocess.run(
            ["cmake", "--build", str(tmp_build), "--target", "bully", "--parallel"],
            cwd=REPO_ROOT,
            env=env,
            stdout=subprocess.DEVNULL,
            check=True,
        )

        built: Path | None = None
        for candidate in (tmp_build / f"bully{EXE_EXT}", tmp_build / "Release" / f"bully{EXE_EXT}"):
            if candidate.is_file():
                built = candidate
                break
        if built is None:
            raise FileNotFoundError(f"Failed to locate built binary for {ref}")
        shutil.copy2(built, cached_bin)
    finally:
        subprocess.run(
            [GIT_BIN, "worktree", "remove", "--force", str(wt_dir)],
            cwd=REPO_ROOT,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=False,
        )
        shutil.rmtree(wt_dir, ignore_errors=True)
        shutil.rmtree(tmp_build, ignore_errors=True)

    return cached_bin, label


def resolve_tool(explicit: Path | None, name: str) -> Path | None:
    if explicit is not None:
        return explicit.resolve() if explicit.is_file() else None
    local = REPO_ROOT / "tools" / f"{name}{EXE_EXT}"
    if local.is_file():
        return local
    found = shutil.which(name)
    return Path(found) if found else None


def save_pending_trailers(trailers: list[str]) -> Path | None:
    if not run_git(["status", "--porcelain", "--", "src/"]):
        return None
    results_dir = REPO_ROOT / "results"
    results_dir.mkdir(parents=True, exist_ok=True)
    head_sha = run_git(["rev-parse", "HEAD"])
    dest = results_dir / "pending_trailers.txt"
    content = "\n".join([f"# HEAD={head_sha}", *trailers]) + "\n"
    dest.write_text(content, encoding="utf-8")
    return dest
