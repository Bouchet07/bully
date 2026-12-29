#include "bench.hpp"

#include "movegen.hpp"
#include "position.hpp"

#include <gtest/gtest.h>

#include <format>
#include <sstream>
#include <string>

namespace bully {
namespace {

TEST(BenchTest, CanonicalSuiteIsBalancedAndCoversSpecialStates) {
    const auto fens = bench_fens();
    EXPECT_EQ(fens.size(), 30U);

    std::size_t white_to_move = 0;
    std::size_t black_to_move = 0;
    std::size_t in_check_count = 0;
    std::size_t ep_active_count = 0;
    std::size_t castling_count = 0;

    Position pos;
    for (const std::string_view fen : fens) {
        ASSERT_TRUE(pos.set_fen(fen)) << "Invalid FEN in bench suite: " << fen;
        EXPECT_EQ(pos.to_fen(), fen) << "Non-canonical FEN in bench suite: " << fen;
        EXPECT_FALSE(
            pos.is_square_attacked(pos.king_square(~pos.side_to_move()), pos.side_to_move()))
            << "Opponent king already capturable in FEN: " << fen;

        MoveList legal;
        generate_legal_moves(pos, legal);
        EXPECT_FALSE(legal.empty()) << "Terminal position in bench suite: " << fen;

        if (pos.side_to_move() == Color::White) {
            ++white_to_move;
        } else {
            ++black_to_move;
        }
        if (pos.in_check()) {
            ++in_check_count;
        }
        if (pos.ep_square() != Square::None) {
            ++ep_active_count;
        }
        if (pos.castling_rights() != CastlingRights::None) {
            ++castling_count;
        }
    }

    EXPECT_EQ(white_to_move, 15U);
    EXPECT_EQ(black_to_move, 15U);
    EXPECT_GE(in_check_count, 2U);
    EXPECT_GE(ep_active_count, 2U);
    EXPECT_GE(castling_count, 6U);
}

TEST(BenchTest, DeterministicExecutionAndOpenBenchFormat) {
    const BenchResult r1 = run_bench(2);
    const BenchResult r2 = run_bench(2);

    EXPECT_EQ(r1.positions, 30U);
    EXPECT_EQ(r1.depth, 2);
    EXPECT_GT(r1.nodes, 0ULL);
    EXPECT_EQ(r1.nodes, r2.nodes);
    EXPECT_GT(r1.nps, 0ULL);

    std::ostringstream out;
    print_bench(r1, out);
    const std::string text = out.str();

    EXPECT_NE(text.find("Bench: 30 positions (depth 2)\n"), std::string::npos);
    EXPECT_NE(text.find("Time: "), std::string::npos);
    EXPECT_NE(text.find(std::format("{} nodes {} nps\n", r1.nodes, r1.nps)), std::string::npos);
}

}  // namespace
}  // namespace bully
