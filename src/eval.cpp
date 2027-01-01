#include "eval.hpp"

#include "bitboard.hpp"

namespace bully {

Score evaluate(const Position& pos) noexcept {
    Score white_material = 0;
    Score black_material = 0;

    for (const PieceType pt : {PieceType::Pawn, PieceType::Knight, PieceType::Bishop,
                               PieceType::Rook, PieceType::Queen}) {
        white_material += popcount(pos.pieces(Color::White, pt)) * piece_value(pt);
        black_material += popcount(pos.pieces(Color::Black, pt)) * piece_value(pt);
    }

    const Score diff = white_material - black_material;
    return (pos.side_to_move() == Color::White) ? diff : -diff;
}

}  // namespace bully
