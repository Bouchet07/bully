#include "search.hpp"

#include "position.hpp"

#include <gtest/gtest.h>

namespace bully {
namespace {

TEST(SearchTest, FindsWinningCaptureAndAvoidsRecaptureBlunder) {
    Position pos;
    // White Queen can capture undefended Black Rook on d5, while capturing defended Pawn on b7
    // loses Queen.
    ASSERT_TRUE(pos.set_fen("1r2k3/1p6/8/3r4/8/3Q4/8/4K3 w - - 0 1"));

    const SearchResult res = search_position(pos, 2);
    EXPECT_EQ(res.best_move, Move::make(Square::D3, Square::D5));
    EXPECT_GT(res.score, 0);
    EXPECT_GT(res.nodes, 0ULL);
}

TEST(SearchTest, PrefersShortestCheckmate) {
    Position pos;
    // White can deliver Scholar's mate immediately with Qxf7#
    ASSERT_TRUE(pos.set_fen("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4"));

    const SearchResult res = search_position(pos, 2);
    EXPECT_EQ(res.best_move, Move::make(Square::H5, Square::F7));
    EXPECT_EQ(res.score, MateScore - 1);
}

TEST(SearchTest, RecognizesStalemateInsteadOfThrowingAwayWin) {
    Position pos;
    // Already stalemated Black King on a8 with Black to move -> score 0 and no move
    ASSERT_TRUE(pos.set_fen("k7/2Q5/1K6/8/8/8/8/8 b - - 0 1"));
    const SearchResult stale = search_position(pos, 2);
    EXPECT_TRUE(stale.best_move.is_none());
    EXPECT_EQ(stale.score, 0);

    // Already checkmated Black King on a8 with Black to move -> score -MateScore and no move
    ASSERT_TRUE(pos.set_fen("k7/1Q6/1K6/8/8/8/8/8 b - - 0 1"));
    const SearchResult mated = search_position(pos, 2);
    EXPECT_TRUE(mated.best_move.is_none());
    EXPECT_EQ(mated.score, -MateScore);
}

}  // namespace
}  // namespace bully
