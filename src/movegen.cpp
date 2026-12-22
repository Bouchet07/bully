#include "movegen.hpp"

#include "bitboard.hpp"

namespace bully {

namespace {

constexpr void add_promotions(Square from, Square to, MoveList& moves) noexcept {
    moves.push_back(Move::make_promotion(from, to, PieceType::Queen));
    moves.push_back(Move::make_promotion(from, to, PieceType::Rook));
    moves.push_back(Move::make_promotion(from, to, PieceType::Bishop));
    moves.push_back(Move::make_promotion(from, to, PieceType::Knight));
}

constexpr void emit_shifted_moves(Bitboard targets, int from_offset, MoveList& moves) noexcept {
    while (targets != 0ULL) {
        const Square to = pop_lsb(targets);
        const auto from =
            static_cast<Square>(static_cast<int>(std::to_underlying(to)) + from_offset);
        moves.push_back(Move::make(from, to));
    }
}

constexpr void emit_shifted_promotions(Bitboard targets, int from_offset,
                                       MoveList& moves) noexcept {
    while (targets != 0ULL) {
        const Square to = pop_lsb(targets);
        const auto from =
            static_cast<Square>(static_cast<int>(std::to_underlying(to)) + from_offset);
        add_promotions(from, to, moves);
    }
}

void generate_pawn_moves(const Position& pos, Color us, MoveList& moves) noexcept {
    const Color them = ~us;
    const Bitboard pawns = pos.pieces(us, PieceType::Pawn);
    const Bitboard empty = ~pos.pieces();
    const Bitboard enemies = pos.pieces(them);

    if (us == Color::White) {
        const Bitboard normal = pawns & ~Rank7BB;
        const Bitboard promo = pawns & Rank7BB;

        const Bitboard single_push = (normal << 8U) & empty;
        const Bitboard double_push = ((single_push & Rank3BB) << 8U) & empty;
        emit_shifted_moves(single_push, -8, moves);
        emit_shifted_moves(double_push, -16, moves);

        emit_shifted_moves(((normal & ~FileABB) << 7U) & enemies, -7, moves);
        emit_shifted_moves(((normal & ~FileHBB) << 9U) & enemies, -9, moves);

        if (promo != 0ULL) {
            emit_shifted_promotions((promo << 8U) & empty, -8, moves);
            emit_shifted_promotions(((promo & ~FileABB) << 7U) & enemies, -7, moves);
            emit_shifted_promotions(((promo & ~FileHBB) << 9U) & enemies, -9, moves);
        }
    } else {
        const Bitboard normal = pawns & ~Rank2BB;
        const Bitboard promo = pawns & Rank2BB;

        const Bitboard single_push = (normal >> 8U) & empty;
        const Bitboard double_push = ((single_push & Rank6BB) >> 8U) & empty;
        emit_shifted_moves(single_push, 8, moves);
        emit_shifted_moves(double_push, 16, moves);

        emit_shifted_moves(((normal & ~FileABB) >> 9U) & enemies, 9, moves);
        emit_shifted_moves(((normal & ~FileHBB) >> 7U) & enemies, 7, moves);

        if (promo != 0ULL) {
            emit_shifted_promotions((promo >> 8U) & empty, 8, moves);
            emit_shifted_promotions(((promo & ~FileABB) >> 9U) & enemies, 9, moves);
            emit_shifted_promotions(((promo & ~FileHBB) >> 7U) & enemies, 7, moves);
        }
    }

    const Square ep = pos.ep_square();
    if (is_valid_square(ep)) {
        Bitboard ep_attackers = pawn_attacks(them, ep) & pawns;
        while (ep_attackers != 0ULL) {
            const Square from = pop_lsb(ep_attackers);
            moves.push_back(Move::make(from, ep, MoveFlag::EnPassant));
        }
    }
}

void generate_castling_moves(const Position& pos, Color us, MoveList& moves) noexcept {
    const CastlingRights cr = pos.castling_rights();
    if (cr == CastlingRights::None || pos.in_check()) {
        return;
    }

    const Bitboard occ = pos.pieces();
    const Color them = ~us;

    if (us == Color::White) {
        constexpr Bitboard KingsideEmpty = square_bb(Square::F1) | square_bb(Square::G1);
        if (has_castling(cr, CastlingRights::WhiteKingside) && (occ & KingsideEmpty) == 0ULL &&
            pos.piece_on(Square::E1) == Piece::WhiteKing &&
            pos.piece_on(Square::H1) == Piece::WhiteRook &&
            !pos.is_square_attacked(Square::F1, them)) {
            moves.push_back(Move::make(Square::E1, Square::G1, MoveFlag::Castling));
        }

        constexpr Bitboard QueensideEmpty =
            square_bb(Square::B1) | square_bb(Square::C1) | square_bb(Square::D1);
        if (has_castling(cr, CastlingRights::WhiteQueenside) && (occ & QueensideEmpty) == 0ULL &&
            pos.piece_on(Square::E1) == Piece::WhiteKing &&
            pos.piece_on(Square::A1) == Piece::WhiteRook &&
            !pos.is_square_attacked(Square::D1, them)) {
            moves.push_back(Move::make(Square::E1, Square::C1, MoveFlag::Castling));
        }
    } else {
        constexpr Bitboard KingsideEmpty = square_bb(Square::F8) | square_bb(Square::G8);
        if (has_castling(cr, CastlingRights::BlackKingside) && (occ & KingsideEmpty) == 0ULL &&
            pos.piece_on(Square::E8) == Piece::BlackKing &&
            pos.piece_on(Square::H8) == Piece::BlackRook &&
            !pos.is_square_attacked(Square::F8, them)) {
            moves.push_back(Move::make(Square::E8, Square::G8, MoveFlag::Castling));
        }

        constexpr Bitboard QueensideEmpty =
            square_bb(Square::B8) | square_bb(Square::C8) | square_bb(Square::D8);
        if (has_castling(cr, CastlingRights::BlackQueenside) && (occ & QueensideEmpty) == 0ULL &&
            pos.piece_on(Square::E8) == Piece::BlackKing &&
            pos.piece_on(Square::A8) == Piece::BlackRook &&
            !pos.is_square_attacked(Square::D8, them)) {
            moves.push_back(Move::make(Square::E8, Square::C8, MoveFlag::Castling));
        }
    }
}

}  // namespace

void generate_pseudo_legal_moves(const Position& pos, MoveList& moves) noexcept {
    moves.clear();

    const Color us = pos.side_to_move();
    const Bitboard our_pieces = pos.pieces(us);
    const Bitboard occ = pos.pieces();

    generate_pawn_moves(pos, us, moves);

    Bitboard knights = pos.pieces(us, PieceType::Knight);
    while (knights != 0ULL) {
        const Square from = pop_lsb(knights);
        Bitboard targets = knight_attacks(from) & ~our_pieces;
        while (targets != 0ULL) {
            moves.push_back(Move::make(from, pop_lsb(targets)));
        }
    }

    Bitboard bishops = pos.pieces(us, PieceType::Bishop);
    while (bishops != 0ULL) {
        const Square from = pop_lsb(bishops);
        Bitboard targets = bishop_attacks(from, occ) & ~our_pieces;
        while (targets != 0ULL) {
            moves.push_back(Move::make(from, pop_lsb(targets)));
        }
    }

    Bitboard rooks = pos.pieces(us, PieceType::Rook);
    while (rooks != 0ULL) {
        const Square from = pop_lsb(rooks);
        Bitboard targets = rook_attacks(from, occ) & ~our_pieces;
        while (targets != 0ULL) {
            moves.push_back(Move::make(from, pop_lsb(targets)));
        }
    }

    Bitboard queens = pos.pieces(us, PieceType::Queen);
    while (queens != 0ULL) {
        const Square from = pop_lsb(queens);
        Bitboard targets = queen_attacks(from, occ) & ~our_pieces;
        while (targets != 0ULL) {
            moves.push_back(Move::make(from, pop_lsb(targets)));
        }
    }

    const Square king_sq = pos.king_square(us);
    Bitboard king_targets = king_attacks(king_sq) & ~our_pieces;
    while (king_targets != 0ULL) {
        moves.push_back(Move::make(king_sq, pop_lsb(king_targets)));
    }

    generate_castling_moves(pos, us, moves);
}

void generate_legal_moves(Position& pos, MoveList& moves) noexcept {
    MoveList pseudo;
    generate_pseudo_legal_moves(pos, pseudo);

    moves.clear();
    for (const Move m : pseudo) {
        if (pos.make_move(m)) {
            pos.unmake_move(m);
            moves.push_back(m);
        }
    }
}

std::uint64_t perft(Position& pos, int depth) noexcept {
    if (depth <= 0) {
        return 1ULL;
    }

    MoveList pseudo;
    generate_pseudo_legal_moves(pos, pseudo);

    std::uint64_t nodes = 0ULL;
    for (const Move m : pseudo) {
        if (!pos.make_move(m)) {
            continue;
        }
        nodes += (depth == 1) ? 1ULL : perft(pos, depth - 1);
        pos.unmake_move(m);
    }
    return nodes;
}

}  // namespace bully
