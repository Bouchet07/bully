# Bully Chess Engine — Agent & Developer Guide

This document is the single source of truth for developing **Bully**, a modern C++23 UCI chess engine built from scratch with a strict **KISS** philosophy, portable across **GCC, Clang, and MSVC**, and evolved exclusively through **measurable, atomic commits**.

Read and follow every section before writing code, running tests, or proposing commits.

---

## 1. Core Philosophy & Goals

1. **KISS (Keep It Simple, Stupid)**:
   - Write the simplest, cleanest, most readable code that solves the current problem.
   - Avoid premature abstractions, speculative features, macro magic, or unnecessary class hierarchies.
   - Complexity is earned **only** when justified by measurable Elo gains, measurable speed (NPS) improvements, or essential protocol/correctness requirements.
2. **Modern C++23 for Simplicity & Portability**:
   - Use modern C++23 features to **delete boilerplate** and improve type safety while maintaining 100% compatibility across **GCC**, **Clang** (including Apple Clang), and **MSVC**.
3. **Testability & Determinism**:
   - Every engine subsystem must be modular, deterministic, and directly testable in isolation without touching `stdin`/`stdout`.
4. **Atomic, Evidence-Driven Evolution**:
   - Start from the simplest imaginable playable engine (**Baseline v0.1.0**) and improve step by step.
   - Every commit makes **one logical change** so its impact on correctness (`tests` / `perft`), speed (`bench`), and playing strength (**Fastchess SPRT** + **Ordo**) is transparent and traceable in `HISTORY.md`.
5. **Language Policy**:
   - **100% English** for all source code, identifiers, comments, tests, commit messages, CI workflows, scripts, and documentation.
   - Conversational replies to the user follow the user's preferred language (e.g., Spanish).

---

## 2. Technology Stack, Compilers & Build Pipeline

- **Language Standard**: **C++23** (`CMAKE_CXX_STANDARD 23`, `CMAKE_CXX_STANDARD_REQUIRED ON`, `CMAKE_CXX_EXTENSIONS OFF`).
- **Supported Compilers (100% Compatibility Required)**:
  - **GCC** 13+ (e.g., GCC 16.1 via MSYS2 UCRT64 locally, Linux GCC in CI).
  - **Clang** 17+ / **Apple Clang** (Linux & macOS).
  - **MSVC** (Visual Studio 2022+ on Windows).
- **Build System & Tooling**:
  - **CMake** 3.25+ (4.x supported) + **Ninja** generator (and MSBuild/Ninja for MSVC in CI).
  - **Formatting & Static Analysis**: `clang-format` (enforced on staged C++ files via Git hook) and `clang-tidy` (on-demand static analysis).
  - **Unit Testing**: **GoogleTest** via CMake `FetchContent`.
  - **Strength Testing**: **Fastchess** (pentanomial SPRT matches) + **Ordo** (global anchored rating tables).

### Minimalist CMake Architecture
Keep `CMakeLists.txt` concise and easy to audit:
- **`bully_core` (`STATIC` library)**: Contains all engine headers and `.cpp` files except `src/main.cpp`. Shared by both the main executable (`bully`) and the unit test runner (`tests`).
- **Target Architecture (`BULLY_ARCH`)**:
  - Defaults to `native` (`-march=native` on GCC/Clang, `/arch:AVX2` on MSVC) for local development and testing.
  - Supports clean portable presets (`generic` / `x86-64` and `avx2` / `x86-64-v3`) for CI/CD releases. Additional hardware presets (`bmi2`, `avx512-vnni`, `armv8-dotprod`) are added **only** in the exact future commits that introduce instructions for them.
- **Release Optimization**:
  - GCC/Clang: `-O3 -DNDEBUG` + Link-Time Optimization (`CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON`) and optional static linking (`-static` for portable Windows/Linux release binaries).
  - MSVC: `/O2 /DNDEBUG` + LTO.
- **Zero-Warning Policy**:
  - **GCC / Clang**:
    ```text
    -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion -Wcast-align -Wunused -Woverloaded-virtual -Werror
    ```
  - **MSVC**:
    ```text
    /W4 /WX /permissive- /utf-8 /DNOMINMAX
    ```
  All targets must compile with **zero warnings** on all three compilers.
- **Automatic Git Hooks Activation**: `CMakeLists.txt` runs `git config core.hooksPath .githooks` at configure time when inside a Git worktree.

### Standard Local Build & Test Commands
```powershell
# Configure Release build
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# Build engine and unit tests
cmake --build build

# Run unit tests
ctest --test-dir build --output-on-failure
```

---

## 3. Repository Structure

Keep the directory hierarchy flat and obvious:

```text
bully/
├── .github/workflows/  # GitHub Actions CI (ci.yml) and automated Releases (release.yml)
├── .githooks/          # Lightweight POSIX sh hooks (commit-msg, pre-commit)
├── books/              # Opening books for match testing (e.g., noob_3moves.epd)
├── scripts/            # Helper scripts for Fastchess SPRT, Ordo ratings, and formatting
├── src/                # Flat engine source and header files (.hpp / .cpp)
├── tests/              # GoogleTest unit & Perft test suites (test_*.cpp)
├── .clang-format       # Enforced code formatting rules
├── .clang-tidy         # On-demand static analysis configuration
├── .gitignore          # Ignores build*/, third-party-engines/, engines/, results/, tools/
├── AGENTS.md           # Architectural & workflow guide (this file)
├── CMakeLists.txt      # Minimal C++23 cross-compiler build definition
├── HISTORY.md          # Chronological Elo & NPS progression log across versions/commits
└── README.md           # Project overview and usage instructions
```

### Ignored Local Directories (Never Commit)
- `third-party-engines/`: Local read-only reference engines (`bully-old`, `casanchess`, `Stockfish`). Used strictly for study, architectural comparison, and external gauntlet testing. **Never copy code verbatim from third-party engines**, and keep this directory in `.gitignore`.
- `build/`, `build-*/`: CMake build artifacts.
- `engines/`: Archived baseline/patch binaries used during match testing.
- `results/`: Raw PGN match files and temporary tournament outputs.
- `tools/`: Locally compiled/downloaded testing binaries (such as `fastchess.exe` or `ordo-win64.exe`).

---

## 4. Coding Standards & Cross-Compiler C++23 Guidelines

### Naming & Style
- **Namespace**: Wrap all engine code in `namespace bully`.
- **Files**: Lowercase `snake_case` with `.hpp` and `.cpp` extensions inside `src/` (e.g., `types.hpp`, `bitboard.hpp`, `position.hpp`, `movegen.hpp`, `uci.hpp`).
- **Types, Structs, Classes & Enums**: `PascalCase` (e.g., `Bitboard`, `Position`, `Move`, `MoveList`, `PieceType`).
- **`constexpr` Constants**: `PascalCase` (e.g., `MaxPly`, `MaxMoves`, `StartFen`).
- **Functions, Methods & Variables**: `snake_case` (e.g., `make_move`, `side_to_move`, `legal_moves`).
- **Macros**: Avoid macros. Reserve `ALL_CAPS` strictly for unavoidable platform/compiler preprocessor guards.
- **Formatting**: Defined by `.clang-format`. Always keep files formatted before committing.

### Modern C++23 Idioms & Cross-Compiler Safety Rules
1. **Zero Heap Allocations in Hot Paths**:
   - Move generation, board updates (`make_move` / `unmake_move`), static evaluation, and tree search must allocate **zero dynamic heap memory**.
   - Use a minimal fixed-capacity `MoveList` wrapper around `std::array<Move, MaxMoves>` (~15 lines, STL-compatible `begin()`/`end()`, 100% portable across GCC/Clang/MSVC).
2. **Strong Types & Safe Indexing**:
   - Use scoped enums (`enum class Color : uint8_t`, `enum class Square : uint8_t`, `enum class PieceType : uint8_t`, `enum class Piece : uint8_t`).
   - Convert enum values cleanly via C++23 `std::to_underlying(val)` (`<utility>`) and fixed-size `std::array` containers instead of raw C arrays.
   - Use `int` (`int32_t`) for search/evaluation `Score` arithmetic to avoid signed unary-negation promotion warnings across Clang and MSVC, packing to `int16_t` only inside compact table entries when needed.
3. **Standard Bit Manipulation via `<bit>`**:
   - `Bitboard` is `uint64_t`.
   - Always prefer standard `<bit>` intrinsics (`std::popcount`, `std::countr_zero`) over GCC/Clang-only `__builtin_*` or MSVC-only `_BitScanForward64` so a single clean implementation compiles to optimal hardware instructions (`POPCNT`, `TZCNT`/`CNT`) on all compilers.
4. **Compact Move Encoding**:
   - Pack `Move` into a 16-bit `uint16_t` value type (from-square, to-square, promotion type, and special move flags: normal, promotion, en passant, castling).
5. **Attributes & Constness**:
   - Mark pure queries and getters `[[nodiscard]]` and `constexpr` / `noexcept` where applicable.
   - Pass read-only buffers/strings via `std::span` and `std::string_view`.
6. **Known Compiler Pitfalls (Strict Rules)**:
   - **MinGW GCC 16 `<print>` Linker Bug**: Do **not** use `<print>` (`std::print` / `std::println`). Use `std::cout << std::format(...);` (`<iostream>` + `<format>`) instead.
   - **MSVC Heap Exhaustion (`C1060`)**: Never use inline `{}` aggregate default initializers on large multi-megabyte arrays inside headers/structs; initialize large tables explicitly in constructors or `.cpp` definitions.
   - **No Non-Standard Extensions**: Never rely on VLAs, statement expressions, or compiler-specific attributes without standard `[[...]]` equivalents.
7. **Strict I/O Separation**:
   - Core engine modules (`bitboard`, `position`, `movegen`, `eval`, `search`) must never read from `std::cin` or print terminal output directly.
   - All protocol I/O lives in `uci` (and, in a dedicated future milestone, an intuitive interactive `cli` module).

---

## 5. Baseline v0.1.0 & Incremental Roadmap

### Baseline `v0.1.0` Specification (Minimum Viable Playable Engine)
The initial playable milestone must be as small, clean, and fast to verify as possible:
1. **Bitboard Foundation**:
   - 64-bit bitboards per piece/color.
   - Precomputed lookup tables for non-sliding attacks (Pawn, Knight, King).
   - **Simple on-the-fly ray generation** for sliding pieces (Bishop, Rook, Queen) — deliberately simple so Magic Bitboards / BMI2 `PEXT` can be added later as a self-contained, benchmarked atomic commit.
2. **Rules & Legal Move Generation**:
   - Full FEN parsing and serialization (`startpos` + arbitrary FENs).
   - Complete chess rules: double pawn pushes, captures, en passant, all 4 castling rights, promotions, check detection, and legal move filtering.
   - Verified 100% against standard **Perft** suites (Initial position, Kiwipete, Position 3, Position 4, Position 5, Position 6).
3. **Baseline Move Selection**:
   - Selects a legal move immediately (first legal move or seeded pseudorandom legal move). No search tree and no evaluation yet — establishing the true `v0.1.0` floor.
4. **Minimal UCI & Diagnostic Interface**:
   - UCI commands: `uci`, `isready`, `ucinewgame`, `position [startpos | fen <fen>] [moves ...]`, `go`, `stop`, `quit`.
   - Plain-ASCII diagnostic commands:
     - `d`: Print simple ASCII board, current FEN, side to move, and check status.
     - `perft <depth>`: Run perft divide from current position, outputting per-move nodes, total nodes, elapsed time, and NPS.
     - `bench [depth]`: Run deterministic node/speed benchmark across a fixed canonical set of FEN positions and print `Nodes searched: <N>` and `NPS: <nps>`.

### Evolutionary Roadmap (One Atomic Commit at a Time)
Every feature below represents one (or more) isolated future atomic commits:
1. **Early Search & Eval**: Material evaluation -> Fixed-depth Negamax -> Alpha-Beta pruning -> Basic time management & Iterative Deepening -> Quiescence search -> Check/Mate/Stalemate & 50-move / 3-fold repetition draw detection (Zobrist hashing).
2. **Speed & Move Ordering**: Magic Bitboards (and optional BMI2 `PEXT`) -> MVV-LVA capture ordering -> Piece-Square Tables (PST) & Tapered Evaluation -> Transposition Table (TT) -> Triangular PV table.
3. **Modern Search Heuristics**: PVS -> Killer moves -> Quiet history heuristic -> Aspiration windows -> Null Move Pruning (NMP) -> Reverse Futility Pruning (RFP) -> Late Move Reductions (LMR) -> Futility / Late Move Pruning -> SEE (Static Exchange Evaluation).
4. **User Experience**: Dedicated, clean, intuitive interactive `cli` module (kept decoupled from `uci` and core search).
5. **Advanced Strength**: Lazy SMP multithreading -> Endgame tablebases (Syzygy) -> NNUE evaluation.

---

## 6. Testing, Benchmarking, Elo & CI/CD Pipeline

### 1. Correctness (`tests` & `perft`)
- Every new module or bug fix must include or update unit tests in `tests/`.
- Any change to `position` or `movegen` must pass the full Perft test suite with exact node counts.

### 2. Speed & Determinism (`bench` & `scripts/bench_ab.py`)
- Run `python3 scripts/bench_ab.py` (auto-compiles `HEAD` into cache and runs counterbalanced interleaved `Base` vs `Patch` pairs) for performance commits (`perf`).
- Never record machine-dependent absolute NPS numbers in `HISTORY.md` or commit messages; record only deterministic `Bench: <nodes>` and relative `Speedup: +<pct>%` (staged automatically by `bench_ab.py`).
- A pure `refactor` or `perf` commit that does not intentionally change search/evaluation behavior **must produce the exact same `bench` node count** as before.

### 3. Playing Strength (**Fastchess** + **Ordo** + `HISTORY.md`)
- **Fastchess (SPRT Gatekeeper — `scripts/sprt.py`)**:
  - Automatically compiles `HEAD` into cache and runs head-to-head testing against `build/bully` using `books/noob_3moves.epd`, `-repeat -recover`, and pentanomial SPRT (staging `Elo:` and `Games:` automatically for the next commit).
  - Typical bounds: wider bounds (e.g., `[0, 10]`) or fixed rounds (`--no-sprt`) for large early features; tighter bounds (e.g., `[0, 5]`) as the engine matures.
  - Non-regression bounds (e.g., `[-5, 0]` or `[-3, 1]`) for simplifications honoring KISS: **if simpler code is equal in Elo, simpler code wins.**
- **Single Source of Truth (Commits vs `HISTORY.md`)**:
  - **Per-commit metrics** (`Bench:`, `Speedup:`, `Elo:`, `Games:`) live exclusively in Git commit message trailers (auto-injected by `.githooks/prepare-commit-msg`) and are parsed automatically by `scripts/release_notes.py`.
  - **`HISTORY.md` (Version Milestones Only)**: Updated **only** when tagging a new release (`v0.1.0`, `v0.2.0`, etc.) using `python3 scripts/ordo_history.py` (fixed-round multi-version **Ordo** tournament across `v*` tags, free of SPRT stopping bias).

### 4. GitHub Actions CI/CD (`.github/workflows/`)
Keep CI validation and release packaging split into two clean workflows:
1. **`.github/workflows/ci.yml` (Every `push` and `pull_request`)**:
   - Matrix across **GCC (Linux)**, **Clang (Linux / macOS)**, and **MSVC (Windows)** in Release & Debug configurations.
   - Enforces zero warnings (`-Werror` / `/WX`), runs the GoogleTest suite (`ctest`), and executes a fast `perft` + `bench` smoke test.
2. **`.github/workflows/release.yml` (Automated Releases on `v*` tags)**:
   - Triggered automatically when pushing version tags (`v0.1.0`, `v0.2.0`, etc.).
   - Compiles LTO-optimized, standalone binaries for **Windows**, **Linux**, and **macOS Universal** (using Clang/GCC with static linking on Windows and Linux for maximum NPS and zero external DLL dependencies).
   - Publishes only architecture variants genuinely differentiated by the engine's current instruction set (starting with `x86-64` and `x86-64-v3`/`avx2` + `macos-universal`, adding `bmi2`, `avx512-vnni`, or `arm64` targets as those features land) and attaches them automatically to a **GitHub Release**.

---

## 7. Git Workflow, Conventional Commits & Lightweight Hooks

### Agent Commit Policy (Strict)
- **NEVER run `git commit`, `git tag`, or `git push` automatically.**
- Before proposing a commit, the agent must:
  1. Format modified C++ files (`clang-format -i`),
  2. Compile cleanly with **0 warnings**,
  3. Run unit tests (`ctest`) and `bench` (plus Elo test when requested),
  4. Present a concise summary with the proposed commit message and **wait for explicit user confirmation**.
- **Strictly Atomic**: One logical change per commit. Never mix formatting sweeps, refactoring, and functional search/eval changes in the same commit.

### Conventional Commits Specification
Every commit message must strictly follow **Conventional Commits** in English:

```text
<type>(<optional-scope>): <imperative summary>

[optional body with rationale and hardware-independent metrics]
Bench: <nodes>
Speedup: +<pct>%
Elo: +<diff> +/- <err> (<tc>, Fastchess SPRT)
```

- **Allowed `<type>` values**:
  - `feat`: New engine capability, search heuristic, evaluation term, or command
  - `perf`: Performance optimization preserving exact behavior/node count
  - `fix`: Bug fix
  - `refactor`: Code simplification/restructuring without functional change
  - `test`: Adding or updating unit/Perft tests or match scripts
  - `build`: `CMakeLists.txt`, compiler flags, or dependency changes
  - `ci`: GitHub Actions CI/CD workflows (`.github/workflows/`)
  - `docs`: Documentation (`AGENTS.md`, `README.md`, `HISTORY.md`)
  - `style`: Formatting-only changes (`clang-format`)
  - `chore`: Maintenance tasks (`.gitignore`, hooks, local tooling)
  - `revert`: Reverting a prior commit
- **Recommended `<scope>` values**: `board`, `movegen`, `search`, `eval`, `tt`, `uci`, `cli`, `bench`, `tests`, `hooks`, `cmake`.
- **Subject Line Rules**:
  1. Lowercase imperative verb right after `: ` (e.g., `feat(search): add alpha-beta pruning`).
  2. **No trailing period** at the end of the subject line.
  3. Maximum **72 characters** on the subject line.

### Lightweight Automated Git Hooks (`.githooks/`)
To keep commits fast and frictionless, hooks **never invoke compilers or test suites** (compilation and tests are verified before proposing commits and enforced on every push by `ci.yml`). Four minimal POSIX `sh` hooks automate hygiene and metrics:

1. **`.githooks/pre-commit`**:
   - **Hygiene Check**: Rejects commits staging files under `third-party-engines/`, `engines/`, `results/`, `tools/`, compiled binaries (`.exe`, `.dll`, `.o`), raw `.pgn` dumps, or unresolved merge markers (`<<<<<<<`).
   - **Fast Format Check (C++ files only, Non-Mutating)**: If staged `.hpp` / `.cpp` files exist, runs `clang-format --dry-run --Werror` on them.
2. **`.githooks/prepare-commit-msg`**:
   - When `src/` files are staged, automatically attaches `Bench: <nodes>` (by running the already-built `build/bully bench`) plus any `Speedup:` or `Elo:` / `Games:` trailers staged in `results/pending_trailers.txt` for the current `HEAD`.
3. **`.githooks/commit-msg`**:
   - Validates the commit subject against the Conventional Commits regex (`<= 72` chars, lowercase imperative, no trailing period).
   - Blocks accidental `src/` commits missing `Bench:`, `perf` commits missing `Speedup:`, and `feat(search/eval)` commits missing `Elo:`.
4. **`.githooks/post-commit`**:
   - Cleans up `results/pending_trailers.txt` once consumed by a commit.

### Static Analysis (`clang-tidy`)
- Configured in `.clang-tidy` and executed on demand rather than inside Git hooks, keeping the daily commit loop fast and frictionless.
