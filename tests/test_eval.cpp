#include "eval.hpp"

#include "position.hpp"

#include <gtest/gtest.h>

namespace bully {
namespace {

TEST(EvalTest, StartPositionIsSymmetricAndZero) {
    Position pos;
    EXPECT_EQ(evaluate(pos), 0);

    ASSERT_TRUE(pos.make_move(Move::make(Square::E2, Square::E4)));
    EXPECT_EQ(evaluate(pos), 0);
}

TEST(EvalTest, PieceValuesAndSideToMovePerspective) {
    EXPECT_EQ(piece_value(PieceType::None), 0);
    EXPECT_EQ(piece_value(PieceType::Pawn), 100);
    EXPECT_EQ(piece_value(PieceType::Knight), 320);
    EXPECT_EQ(piece_value(PieceType::Bishop), 330);
    EXPECT_EQ(piece_value(PieceType::Rook), 500);
    EXPECT_EQ(piece_value(PieceType::Queen), 900);
    EXPECT_EQ(piece_value(PieceType::King), 0);

    Position pos;
    // White up a Queen
    ASSERT_TRUE(pos.set_fen("4k3/8/8/8/8/8/8/3QK3 w - - 0 1"));
    EXPECT_EQ(evaluate(pos), QueenValue);
    ASSERT_TRUE(pos.set_fen("4k3/8/8/8/8/8/8/3QK3 b - - 0 1"));
    EXPECT_EQ(evaluate(pos), -QueenValue);

    // Black up a Rook
    ASSERT_TRUE(pos.set_fen("3rk3/8/8/8/8/8/8/4K3 w - - 0 1"));
    EXPECT_EQ(evaluate(pos), -RookValue);
    ASSERT_TRUE(pos.set_fen("3rk3/8/8/8/8/8/8/4K3 b - - 0 1"));
    EXPECT_EQ(evaluate(pos), RookValue);

    // Minor piece imbalance: White Bishop (330) vs Black Knight (320)
    ASSERT_TRUE(pos.set_fen("4k3/4n3/8/8/8/8/4B3/4K3 w - - 0 1"));
    EXPECT_EQ(evaluate(pos), BishopValue - KnightValue);
}

}  // namespace
}  // namespace bully
