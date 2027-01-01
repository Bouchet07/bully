# Bully — Release Milestone History

This ledger records **tagged version milestones (`v*`)** of **Bully** and their globally anchored **Ordo** ratings (`v0.1.0` and `v0.2.0` establish the pre-clock movegen and minimal search baselines; timed multi-version Ordo ratings are anchored starting at `v0.3.0`).

- **Atomic commit metrics (Single Source of Truth)**: Individual commit gains live directly in Git commit message trailers (`Bench: <nodes>`, `Speedup: +XX.X%` from counterbalanced `scripts/bench_ab.py`, and `Elo: +<diff> +/- <err>` from `scripts/sprt.py`) and are compiled automatically into GitHub Releases by `scripts/release_notes.py`.
- **Hardware-independent records**: Battery- or machine-dependent absolute NPS numbers are intentionally omitted; only deterministic `bench` node counts and relative A/B `%` speedups are recorded.

---

## Version Milestones

| Version | Milestone Summary | `bench` Nodes | Cumulative Ordo Elo | Notes |
| :--- | :--- | ---: | ---: | :--- |
| **`v0.1.0`** | Baseline playable UCI engine: bitboards with on-the-fly slider rays, Perft-verified legal movegen, seeded legal mover, `d`/`perft`/`bench` | `15,001,507` | `N/A` | Pre-search rules & movegen baseline |
| **`v0.2.0`** | Minimal search & eval baseline: static material evaluation, fixed-depth Negamax (mate/stalemate detection), and balanced 30-FEN OpenBench `bench` | `33,381,282` | `N/A` | Pre-clock search baseline (`+194 =6 -0` vs `v0.1.0`) |
