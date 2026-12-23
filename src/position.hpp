#pragma once

#include "bitboard.hpp"
#include "types.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace bully {

inline constexpr std::string_view StartFen =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

inline constexpr std::size_t MaxGamePly = 1024;

// Irreversible state snapshot pushed/popped by make_move / unmake_move
struct StateInfo {
    CastlingRights castling = CastlingRights::None;
    Square ep_square = Square::None;
    int halfmove_clock = 0;
    Piece captured_piece = Piece::None;
};

class Position {
public:
    Position();

    void clear() noexcept;
    [[nodiscard]] bool set_fen(std::string_view fen);
    [[nodiscard]] std::string to_fen() const;
    [[nodiscard]] std::string pretty() const;

    [[nodiscard]] Piece piece_on(Square sq) const noexcept {
        assert(is_valid_square(sq));
        return board_[to_index(sq)];
    }

    [[nodiscard]] Bitboard pieces() const noexcept { return color_bb_[0] | color_bb_[1]; }

    [[nodiscard]] Bitboard pieces(Color c) const noexcept { return color_bb_[to_index(c)]; }

    [[nodiscard]] Bitboard pieces(Color c, PieceType pt) const noexcept {
        return piece_bb_[to_index(make_piece(c, pt))];
    }

    [[nodiscard]] Bitboard pieces(PieceType pt) const noexcept {
        return pieces(Color::White, pt) | pieces(Color::Black, pt);
    }

    [[nodiscard]] Square king_square(Color c) const noexcept {
        const Bitboard k = pieces(c, PieceType::King);
        assert(k != 0ULL);
        return lsb(k);
    }

    [[nodiscard]] Color side_to_move() const noexcept { return side_to_move_; }
    [[nodiscard]] CastlingRights castling_rights() const noexcept {
        return history_[ply_].castling;
    }
    [[nodiscard]] Square ep_square() const noexcept { return history_[ply_].ep_square; }
    [[nodiscard]] int halfmove_clock() const noexcept { return history_[ply_].halfmove_clock; }
    [[nodiscard]] int fullmove_number() const noexcept { return fullmove_number_; }

    [[nodiscard]] bool is_square_attacked(Square sq, Color by) const noexcept;
    [[nodiscard]] bool in_check() const noexcept {
        return is_square_attacked(king_square(side_to_move_), ~side_to_move_);
    }

    // Applies move; if it leaves the moving side's king in check, undoes it and returns false.
    [[nodiscard]] bool make_move(Move m) noexcept;
    void unmake_move(Move m) noexcept;

private:
    void put_piece(Piece p, Square sq) noexcept;
    void remove_piece(Square sq) noexcept;
    void move_piece(Square from, Square to) noexcept;

    std::array<Piece, 64> board_;
    std::array<Bitboard, to_index(Piece::Count)> piece_bb_;
    std::array<Bitboard, 2> color_bb_;
    std::array<StateInfo, MaxGamePly> history_;
    std::size_t ply_ = 0;
    Color side_to_move_ = Color::White;
    int fullmove_number_ = 1;
};

}  // namespace bully
