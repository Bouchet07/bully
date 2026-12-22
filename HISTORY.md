# Bully — Elo & Speed Progression History

This file tracks every version milestone and significant performance/strength commit of **Bully**.

- **Speed (`bench`)**: Relative `%` speedups are measured via counterbalanced interleaved A/B runs (`python3 scripts/bench_ab.py`) so results remain invariant to laptop battery state or CPU thermal drift.
- **Strength (`Elo`)**: Measured head-to-head via **Fastchess** pentanomial SPRT (`books/noob_3moves.epd`) and globally anchored via **Ordo** (`v0.1.0` anchored at `0.0` Elo).

---

## Progression Ledger

| Version / Commit | Summary | `bench` Nodes | Ref NPS (Clang 22 / GCC 16) | Match / SPRT Result | Cumulative Ordo Elo |
| :--- | :--- | ---: | ---: | :--- | ---: |
| **`v0.1.0`** (`9963431`) | Baseline playable UCI engine: bitboards with on-the-fly slider rays, full legal movegen (Perft-verified), deterministic seeded legal mover, `d`/`perft`/`bench` | `15,001,507` | `10.60M` / `8.65M` | Baseline anchor | **`0.0`** |
