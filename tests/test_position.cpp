#include "position.hpp"

#include <gtest/gtest.h>

#include <array>

namespace bully {
namespace {

TEST(PositionTest, DefaultStartPositionAndFenRoundTrip) {
    const Position pos;
    EXPECT_EQ(pos.to_fen(), StartFen);
    EXPECT_EQ(pos.side_to_move(), Color::White);
    EXPECT_EQ(pos.castling_rights(), CastlingRights::All);
    EXPECT_EQ(pos.ep_square(), Square::None);
    EXPECT_EQ(pos.halfmove_clock(), 0);
    EXPECT_EQ(pos.fullmove_number(), 1);
    EXPECT_FALSE(pos.in_check());
    EXPECT_EQ(popcount(pos.pieces()), 32);

    constexpr std::string_view Kiwipete =
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
    Position kiwi;
    ASSERT_TRUE(kiwi.set_fen(Kiwipete));
    EXPECT_EQ(kiwi.to_fen(), Kiwipete);
}

TEST(PositionTest, RejectsInvalidFen) {
    Position pos;
    EXPECT_FALSE(pos.set_fen(""));
    EXPECT_FALSE(pos.set_fen("8/8/8/8/8/8/8/8 w - - 0 1"));  // missing kings
    EXPECT_FALSE(pos.set_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR x KQkq - 0 1"));
}

TEST(PositionTest, AttackAndCheckDetection) {
    Position pos;
    ASSERT_TRUE(pos.set_fen("4k3/8/8/8/8/8/4r3/4K3 w - - 0 1"));
    EXPECT_TRUE(pos.in_check());
    EXPECT_TRUE(pos.is_square_attacked(Square::E1, Color::Black));
    EXPECT_FALSE(pos.is_square_attacked(Square::D1, Color::Black));
}

TEST(PositionTest, MakeAndUnmakeNormalDoublePushAndEnPassant) {
    Position pos;
    const Move e4 = Move::make(Square::E2, Square::E4);
    ASSERT_TRUE(pos.make_move(e4));
    EXPECT_EQ(pos.ep_square(), Square::E3);
    EXPECT_EQ(pos.side_to_move(), Color::Black);

    pos.unmake_move(e4);
    EXPECT_EQ(pos.to_fen(), StartFen);

    // En passant capture and full undo
    constexpr std::string_view EpFen = "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1";
    ASSERT_TRUE(pos.set_fen(EpFen));
    const Move ep_capture = Move::make(Square::E5, Square::D6, MoveFlag::EnPassant);
    ASSERT_TRUE(pos.make_move(ep_capture));
    EXPECT_EQ(pos.piece_on(Square::D6), Piece::WhitePawn);
    EXPECT_EQ(pos.piece_on(Square::D5), Piece::None);

    pos.unmake_move(ep_capture);
    EXPECT_EQ(pos.to_fen(), EpFen);
}

TEST(PositionTest, CastlingPromotionAndIllegalPinnedMove) {
    // Castling + undo
    constexpr std::string_view CastleFen = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 4 10";
    Position pos;
    ASSERT_TRUE(pos.set_fen(CastleFen));
    const Move oo = Move::make(Square::E1, Square::G1, MoveFlag::Castling);
    ASSERT_TRUE(pos.make_move(oo));
    EXPECT_EQ(pos.piece_on(Square::G1), Piece::WhiteKing);
    EXPECT_EQ(pos.piece_on(Square::F1), Piece::WhiteRook);
    EXPECT_FALSE(has_castling(pos.castling_rights(), CastlingRights::WhiteBoth));
    EXPECT_TRUE(has_castling(pos.castling_rights(), CastlingRights::BlackBoth));
    pos.unmake_move(oo);
    EXPECT_EQ(pos.to_fen(), CastleFen);

    // Capture promotion + rook capture stripping enemy castling rights
    constexpr std::string_view PromoFen = "r3k2r/6P1/8/8/8/8/8/4K3 w kq - 0 1";
    ASSERT_TRUE(pos.set_fen(PromoFen));
    const Move promo_cap = Move::make_promotion(Square::G7, Square::H8, PieceType::Queen);
    ASSERT_TRUE(pos.make_move(promo_cap));
    EXPECT_EQ(pos.piece_on(Square::H8), Piece::WhiteQueen);
    EXPECT_FALSE(has_castling(pos.castling_rights(), CastlingRights::BlackKingside));
    EXPECT_TRUE(has_castling(pos.castling_rights(), CastlingRights::BlackQueenside));
    pos.unmake_move(promo_cap);
    EXPECT_EQ(pos.to_fen(), PromoFen);

    // Pinned piece move rejected without corrupting state
    constexpr std::string_view PinFen = "4k3/4r3/8/8/8/8/4N3/4K3 w - - 0 1";
    ASSERT_TRUE(pos.set_fen(PinFen));
    const Move illegal = Move::make(Square::E2, Square::F4);
    EXPECT_FALSE(pos.make_move(illegal));
    EXPECT_EQ(pos.to_fen(), PinFen);
}

TEST(PositionTest, SupportsLongGameHistoryBeyondThousandPlies) {
    constexpr std::string_view EndgameFen = "4k3/8/8/8/8/8/8/R3K3 w - - 0 1";
    Position pos;
    ASSERT_TRUE(pos.set_fen(EndgameFen));

    const std::array<Move, 4> cycle{
        Move::make(Square::A1, Square::A2),
        Move::make(Square::E8, Square::D8),
        Move::make(Square::A2, Square::A1),
        Move::make(Square::D8, Square::E8),
    };

    constexpr std::size_t TotalPlies = 1400;
    for (std::size_t i = 0; i < TotalPlies; ++i) {
        ASSERT_TRUE(pos.make_move(cycle[i % cycle.size()]));
    }
    EXPECT_EQ(pos.halfmove_clock(), static_cast<int>(TotalPlies));

    for (std::size_t i = TotalPlies; i > 0; --i) {
        pos.unmake_move(cycle[(i - 1) % cycle.size()]);
    }
    EXPECT_EQ(pos.to_fen(), EndgameFen);
}

}  // namespace
}  // namespace bully
