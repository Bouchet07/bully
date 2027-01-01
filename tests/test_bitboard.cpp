#include "bitboard.hpp"
#include "types.hpp"

#include <gtest/gtest.h>

namespace bully {
namespace {

TEST(TypesTest, PieceEncodingRoundTrip) {
    for (const Color c : {Color::White, Color::Black}) {
        for (const PieceType pt : {PieceType::Pawn, PieceType::Knight, PieceType::Bishop,
                                   PieceType::Rook, PieceType::Queen, PieceType::King}) {
            const Piece p = make_piece(c, pt);
            EXPECT_EQ(color_of(p), c);
            EXPECT_EQ(type_of(p), pt);
        }
    }
    EXPECT_EQ(~Color::White, Color::Black);
    EXPECT_EQ(~Color::Black, Color::White);
}

TEST(TypesTest, SquareHelpersAndParsing) {
    EXPECT_EQ(make_square(File::A, Rank::R1), Square::A1);
    EXPECT_EQ(make_square(File::E, Rank::R4), Square::E4);
    EXPECT_EQ(make_square(File::H, Rank::R8), Square::H8);
    EXPECT_EQ(make_square(0, 0), Square::A1);
    EXPECT_EQ(make_square(4, 3), Square::E4);
    EXPECT_EQ(make_square(7, 7), Square::H8);

    EXPECT_EQ(file_of(Square::E4), File::E);
    EXPECT_EQ(rank_of(Square::E4), Rank::R4);

    EXPECT_EQ(parse_square("e4"), Square::E4);
    EXPECT_EQ(parse_square("a1"), Square::A1);
    EXPECT_EQ(parse_square("h8"), Square::H8);
    EXPECT_EQ(parse_square("-"), Square::None);
    EXPECT_EQ(parse_square("i9"), Square::None);

    EXPECT_EQ(square_to_string(Square::G7), "g7");
    EXPECT_EQ(square_to_string(Square::None), "-");
}

TEST(TypesTest, PackedMoveEncoding) {
    const Move none = Move::none();
    EXPECT_TRUE(none.is_none());
    EXPECT_EQ(none.to_uci(), "0000");

    const Move quiet = Move::make(Square::E2, Square::E4);
    EXPECT_FALSE(quiet.is_none());
    EXPECT_EQ(quiet.from(), Square::E2);
    EXPECT_EQ(quiet.to(), Square::E4);
    EXPECT_EQ(quiet.flag(), MoveFlag::Normal);
    EXPECT_EQ(quiet.to_uci(), "e2e4");

    const Move castle = Move::make(Square::E1, Square::G1, MoveFlag::Castling);
    EXPECT_TRUE(castle.is_castling());
    EXPECT_EQ(castle.to_uci(), "e1g1");

    const Move ep = Move::make(Square::E5, Square::D6, MoveFlag::EnPassant);
    EXPECT_TRUE(ep.is_en_passant());
    EXPECT_EQ(ep.to_uci(), "e5d6");

    const Move promo = Move::make_promotion(Square::A7, Square::A8, PieceType::Queen);
    EXPECT_TRUE(promo.is_promotion());
    EXPECT_EQ(promo.promotion_type(), PieceType::Queen);
    EXPECT_EQ(promo.to_uci(), "a7a8q");

    const Move underpromo = Move::make_promotion(Square::H2, Square::G1, PieceType::Knight);
    EXPECT_TRUE(underpromo.is_promotion());
    EXPECT_EQ(underpromo.promotion_type(), PieceType::Knight);
    EXPECT_EQ(underpromo.to_uci(), "h2g1n");
}

TEST(TypesTest, MoveListStackOperations) {
    MoveList list;
    EXPECT_TRUE(list.empty());
    EXPECT_EQ(list.size(), 0U);

    const Move m1 = Move::make(Square::E2, Square::E4);
    const Move m2 = Move::make(Square::D2, Square::D4);
    list.push_back(m1);
    list.push_back(m2);

    EXPECT_EQ(list.size(), 2U);
    EXPECT_EQ(list[0], m1);
    EXPECT_EQ(list[1], m2);

    std::size_t count = 0;
    for (const Move m : list) {
        EXPECT_FALSE(m.is_none());
        ++count;
    }
    EXPECT_EQ(count, 2U);

    list.clear();
    EXPECT_TRUE(list.empty());
}

TEST(BitboardTest, BitManipulationPrimitives) {
    Bitboard bb = square_bb(Square::A1) | square_bb(Square::E4) | square_bb(Square::H8);
    EXPECT_EQ(popcount(bb), 3);
    EXPECT_TRUE(test_bit(bb, Square::E4));
    EXPECT_FALSE(test_bit(bb, Square::D4));

    EXPECT_EQ(lsb(bb), Square::A1);
    EXPECT_EQ(pop_lsb(bb), Square::A1);
    EXPECT_EQ(pop_lsb(bb), Square::E4);
    EXPECT_EQ(pop_lsb(bb), Square::H8);
    EXPECT_EQ(bb, 0ULL);
}

TEST(BitboardTest, NonSlidingAttacks) {
    // Pawns do not wrap around A and H files
    EXPECT_EQ(pawn_attacks(Color::White, Square::A2), square_bb(Square::B3));
    EXPECT_EQ(pawn_attacks(Color::White, Square::H2), square_bb(Square::G3));
    EXPECT_EQ(pawn_attacks(Color::White, Square::E4),
              square_bb(Square::D5) | square_bb(Square::F5));

    EXPECT_EQ(pawn_attacks(Color::Black, Square::A7), square_bb(Square::B6));
    EXPECT_EQ(pawn_attacks(Color::Black, Square::H7), square_bb(Square::G6));
    EXPECT_EQ(pawn_attacks(Color::Black, Square::D5),
              square_bb(Square::C4) | square_bb(Square::E4));

    // Knights
    EXPECT_EQ(popcount(knight_attacks(Square::A1)), 2);
    EXPECT_EQ(popcount(knight_attacks(Square::B1)), 3);
    EXPECT_EQ(popcount(knight_attacks(Square::E4)), 8);
    EXPECT_TRUE(test_bit(knight_attacks(Square::G1), Square::F3));
    EXPECT_TRUE(test_bit(knight_attacks(Square::G1), Square::H3));
    EXPECT_TRUE(test_bit(knight_attacks(Square::G1), Square::E2));

    // Kings
    EXPECT_EQ(popcount(king_attacks(Square::A1)), 3);
    EXPECT_EQ(popcount(king_attacks(Square::E1)), 5);
    EXPECT_EQ(popcount(king_attacks(Square::E4)), 8);
}

TEST(BitboardTest, SlidingRayAttacksWithBlockers) {
    // Empty board from D4: rook attacks 14 squares, bishop 13 squares, queen 27 squares
    EXPECT_EQ(popcount(rook_attacks(Square::D4, 0ULL)), 14);
    EXPECT_EQ(popcount(bishop_attacks(Square::D4, 0ULL)), 13);
    EXPECT_EQ(popcount(queen_attacks(Square::D4, 0ULL)), 27);

    // Blockers stop rays inclusively on the blocker square
    const Bitboard occ = square_bb(Square::D6) | square_bb(Square::B4) | square_bb(Square::F6);

    const Bitboard r_att = rook_attacks(Square::D4, occ);
    EXPECT_TRUE(test_bit(r_att, Square::D5));
    EXPECT_TRUE(test_bit(r_att, Square::D6));
    EXPECT_FALSE(test_bit(r_att, Square::D7));
    EXPECT_TRUE(test_bit(r_att, Square::C4));
    EXPECT_TRUE(test_bit(r_att, Square::B4));
    EXPECT_FALSE(test_bit(r_att, Square::A4));

    const Bitboard b_att = bishop_attacks(Square::D4, occ);
    EXPECT_TRUE(test_bit(b_att, Square::E5));
    EXPECT_TRUE(test_bit(b_att, Square::F6));
    EXPECT_FALSE(test_bit(b_att, Square::G7));
}

}  // namespace
}  // namespace bully
