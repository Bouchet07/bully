# Bully Chess Engine

**Bully** is a modern **C++23** UCI chess engine built from scratch under a strict **KISS** (*Keep It Simple, Stupid*) philosophy and evolved exclusively through small, measurable **atomic commits**.

Every step from the initial playable baseline (`v0.1.0`) is verified for correctness (**GoogleTest** + **Perft**), speed (`bench` interleaved A/B runner), and playing strength (**Fastchess** pentanomial SPRT + **Ordo** ratings, tracked in [HISTORY.md](HISTORY.md)).

---

## Building From Source

### Requirements
- A **C++23** compiler: **GCC 13+**, **Clang 17+** (or Apple Clang), or **MSVC** (Visual Studio 2022+)
- **CMake 3.25+** (and optionally **Ninja**)

```bash
# Configure Release build
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build engine and unit tests
cmake --build build

# Run unit and Perft test suites
ctest --test-dir build --output-on-failure
```

---

## UCI & Diagnostic Commands

Run `./build/bully` to start the UCI loop:

- Standard UCI: `uci`, `isready`, `ucinewgame`, `position [startpos | fen <fen>] [moves ...]`, `go`, `stop`, `quit`
- Diagnostics:
  - `d` — Display plain-ASCII board, FEN, side to move, and check status
  - `perft <depth>` — Run perft divide from the current position with node count and NPS
  - `bench [depth]` — Run deterministic node/speed benchmark across 10 canonical positions (also available directly via CLI: `./build/bully bench`)

---

## Benchmarking & Strength Testing (`scripts/`)

All helper scripts use only the Python 3 standard library and automatically compile/cache `HEAD` (or tagged releases) from Git — no manual baseline binary management is needed:

```bash
# Measure relative % speedup against HEAD (stages `Speedup:` for next commit)
python3 scripts/bench_ab.py

# Run Fastchess pentanomial SPRT match against HEAD (stages `Elo:` & `Games:` for next commit)
python3 scripts/sprt.py --elo0 0 --elo1 10 --tc 4+0.04

# Compute unbiased multi-version Ordo rating table across v* tags for HISTORY.md
python3 scripts/ordo_history.py --rounds 200 --tc 4+0.04
```

When committing changes under `src/`, `.githooks/prepare-commit-msg` automatically attaches `Bench: <nodes>` and any staged `Speedup:` or `Elo:` trailers, while `.githooks/commit-msg` blocks accidental `perf` or `feat(search/eval)` commits missing measurements.

See [AGENTS.md](AGENTS.md) for full architectural guidelines, coding conventions, and Git hook rules.

---

## License

Released under the [MIT License](LICENSE).
