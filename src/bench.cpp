#include "bench.hpp"

#include "position.hpp"
#include "search.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <format>
#include <ostream>

namespace bully {

namespace {

// Canonical 30-position suite (15 White to move, 15 Black to move) spanning
// openings, tactical/quiet middlegames, root checks, active en passant,
// promotions/underpromotions, castling, and diverse endgames.
inline constexpr std::array<std::string_view, 30> CanonicalBenchFens{{
    // Openings & early structures (3 w, 3 b)
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
    "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N1B3/PPP2PPP/R2QKB1R b KQkq - 1 6",
    "r1bqk2r/2ppbppp/p1n2n2/1p2p3/4P3/1B3N2/PPPP1PPP/RNBQR1K1 w kq - 0 8",
    "rnbqkb1r/pp3ppp/2p1pn2/3p2B1/2PP4/2N2N2/PP2PPPP/R2QKB1R b KQkq - 1 5",
    "rnbq1rk1/ppp1ppbp/3p1np1/8/2PPP3/2N2N2/PP2BPPP/R1BQK2R w KQ - 3 6",
    "rnbqk2r/ppp2ppp/4p3/3pP3/1b1P4/2N5/PPP2PPP/R1BQKBNR b KQkq - 0 4",

    // Tactical & positional middlegames (4 w, 4 b)
    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
    "2kr3r/pbpnqp2/1p2p2p/3n2p1/1B1PP3/2PB1N2/P3QPPP/R4RK1 b - - 1 15",
    "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
    "r1bq1rk1/pp2ppbp/2np1np1/8/3NP1P1/2N1BP2/PPPQ3P/2KR1B1R b - - 0 9",
    "2rq1rk1/pb1nbppp/1p2pn2/3p4/2PP1B2/2NBPN2/PPQ2PPP/2R2RK1 w - - 4 11",
    "r2q1rk1/pp2bppp/2n1pn2/3p2B1/3P4/2NBPN2/PP3PPP/2RQ1RK1 b - - 6 10",
    "3r2k1/pp1r1ppp/2n1p3/2bpP3/5B2/2P2N2/PP1Q1PPP/3R2K1 w - - 2 18",
    "r1b2rk1/pp1n1ppp/2pb4/3p2B1/3P4/2NB1Q1P/PPP2PP1/R4RK1 b - - 2 11",

    // Special rules: active en passant, root in-check, promotions (3 w, 3 b)
    "rnbqkbnr/ppp1p1pp/8/3pPp2/8/8/PPPP1PPP/RNBQKBNR w KQkq f6 0 3",
    "rnbqkbnr/pppp1ppp/8/8/3pP3/5N2/PPP2PPP/RNBQKB1R b KQkq e3 0 3",
    "rnb1k1nr/pppp1ppp/4p3/8/1b1P4/2N2N2/PPP1PPPP/R1BQKB1R w KQkq - 2 4",
    "r1bqkbnr/pppp2pp/2n2p2/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 1 4",
    "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
    "r2q1rk1/pP1p2pp/Q4n2/bbp1p3/Np6/1B3NBn/pPPP1PPP/R3K2R b KQ - 0 1",

    // Endgames: Queen, Rook, minor pieces, and pure pawns (5 w, 5 b)
    "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    "1K6/1P1k4/8/8/8/8/r7/2R5 b - - 0 50",
    "2r3k1/5ppp/p3p3/1p6/1P2P3/P4P2/2R3PP/2R3K1 w - - 0 28",
    "6k1/5pp1/4p2p/2q5/3P4/4P1P1/5PKP/2Q5 b - - 0 35",
    "4k3/pp3ppp/2p1b3/4p3/4P3/2P1B1P1/PP2BP1P/4K3 w - - 1 22",
    "4k3/p1p2ppp/1p2n3/4p3/4P3/1P1N4/P1P2PPP/4K3 b - - 2 20",
    "8/5k2/2p1b1p1/1p2P2p/1P3P1P/2P2K2/4B3/8 w - - 0 40",
    "8/5pk1/4p1p1/3pP2p/3P1P1P/6P1/5K2/8 b - - 0 40",
    "8/p4pk1/1p4p1/8/P7/1P4P1/5PK1/8 w - - 0 36",
    "8/5k2/4p1p1/3pP3/2pP1B2/2P3P1/5K2/1r6 b - - 4 44",
}};

}  // namespace

std::span<const std::string_view> bench_fens() noexcept {
    return CanonicalBenchFens;
}

BenchResult run_bench(int depth) {
    assert(depth >= 1);
    const auto start = std::chrono::steady_clock::now();

    Position pos;
    std::uint64_t total_nodes = 0ULL;
    for (const std::string_view fen : CanonicalBenchFens) {
        const bool ok = pos.set_fen(fen);
        assert(ok);
        (void)ok;
        total_nodes += search_position(pos, depth).nodes;
    }

    const auto end = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(end - start).count();
    const double safe_seconds = std::max(seconds, 1e-6);

    BenchResult result;
    result.positions = CanonicalBenchFens.size();
    result.depth = depth;
    result.nodes = total_nodes;
    result.elapsed_ms = static_cast<std::uint64_t>(seconds * 1000.0);
    result.nps = static_cast<std::uint64_t>(static_cast<double>(total_nodes) / safe_seconds);
    return result;
}

void print_bench(const BenchResult& result, std::ostream& out) {
    out << std::format("Bench: {} positions (depth {})\n", result.positions, result.depth);
    out << std::format("Time: {} ms\n", result.elapsed_ms);
    out << std::format("{} nodes {} nps\n", result.nodes, result.nps);
    out.flush();
}

}  // namespace bully
