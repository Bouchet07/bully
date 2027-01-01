#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace bully {

using Bitboard = std::uint64_t;
using Score = int;

inline constexpr std::size_t MaxMoves = 256;
inline constexpr int MaxPly = 128;

template <typename Enum>
    requires std::is_enum_v<Enum>
[[nodiscard]] constexpr std::size_t to_index(Enum value) noexcept {
    return static_cast<std::size_t>(value);
}

enum class Color : std::uint8_t { White = 0, Black = 1, Count = 2 };

[[nodiscard]] constexpr Color operator~(Color c) noexcept {
    return static_cast<Color>(std::to_underlying(c) ^ 1U);
}

enum class PieceType : std::uint8_t { None = 0, Pawn, Knight, Bishop, Rook, Queen, King, Count };

// 4-bit piece encoding: [ bit 3: Color (0 = White, 1 = Black) | bits 2..0: PieceType (1..6) ]
// Piece::None is 0 so empty-square checks compile to a single zero test.
// clang-format off
enum class Piece : std::uint8_t {
    None = 0,
    WhitePawn = 1, WhiteKnight = 2,  WhiteBishop = 3,  WhiteRook = 4,  WhiteQueen = 5,  WhiteKing = 6,
    BlackPawn = 9, BlackKnight = 10, BlackBishop = 11, BlackRook = 12, BlackQueen = 13, BlackKing = 14,
    Count = 16
};
// clang-format on

[[nodiscard]] constexpr Piece make_piece(Color c, PieceType pt) noexcept {
    assert(c != Color::Count && pt != PieceType::None && pt != PieceType::Count);
    return static_cast<Piece>((std::to_underlying(c) << 3U) | std::to_underlying(pt));
}

[[nodiscard]] constexpr Color color_of(Piece p) noexcept {
    assert(p != Piece::None);
    return static_cast<Color>(std::to_underlying(p) >> 3U);
}

[[nodiscard]] constexpr PieceType type_of(Piece p) noexcept {
    return static_cast<PieceType>(std::to_underlying(p) & 7U);
}

enum class File : std::uint8_t { A = 0, B, C, D, E, F, G, H, Count };

enum class Rank : std::uint8_t { R1 = 0, R2, R3, R4, R5, R6, R7, R8, Count };

// clang-format off
enum class Square : std::uint8_t {
    A1 = 0,  B1, C1, D1, E1, F1, G1, H1,
    A2 = 8,  B2, C2, D2, E2, F2, G2, H2,
    A3 = 16, B3, C3, D3, E3, F3, G3, H3,
    A4 = 24, B4, C4, D4, E4, F4, G4, H4,
    A5 = 32, B5, C5, D5, E5, F5, G5, H5,
    A6 = 40, B6, C6, D6, E6, F6, G6, H6,
    A7 = 48, B7, C7, D7, E7, F7, G7, H7,
    A8 = 56, B8, C8, D8, E8, F8, G8, H8,
    Count = 64,
    None = 64
};
// clang-format on

[[nodiscard]] constexpr bool is_valid_square(Square sq) noexcept {
    return std::to_underlying(sq) < std::to_underlying(Square::Count);
}

[[nodiscard]] constexpr Square make_square(int file, int rank) noexcept {
    assert(file >= 0 && file < 8 && rank >= 0 && rank < 8);
    return static_cast<Square>((rank << 3) | file);
}

[[nodiscard]] constexpr Square make_square(File f, Rank r) noexcept {
    return make_square(static_cast<int>(f), static_cast<int>(r));
}

[[nodiscard]] constexpr File file_of(Square sq) noexcept {
    assert(is_valid_square(sq));
    return static_cast<File>(std::to_underlying(sq) & 7U);
}

[[nodiscard]] constexpr Rank rank_of(Square sq) noexcept {
    assert(is_valid_square(sq));
    return static_cast<Rank>(std::to_underlying(sq) >> 3U);
}

[[nodiscard]] constexpr Square parse_square(std::string_view text) noexcept {
    if (text.size() != 2) {
        return Square::None;
    }
    const char f = text[0];
    const char r = text[1];
    if (f < 'a' || f > 'h' || r < '1' || r > '8') {
        return Square::None;
    }
    return make_square(f - 'a', r - '1');
}

[[nodiscard]] inline std::string square_to_string(Square sq) {
    if (!is_valid_square(sq)) {
        return "-";
    }
    const char f = static_cast<char>('a' + std::to_underlying(file_of(sq)));
    const char r = static_cast<char>('1' + std::to_underlying(rank_of(sq)));
    return std::string{f, r};
}

// 4-bit castling mask: [ bit 3: q | bit 2: k | bit 1: Q | bit 0: K ]
enum class CastlingRights : std::uint8_t {
    None = 0,
    WhiteKingside = 1U << 0U,
    WhiteQueenside = 1U << 1U,
    BlackKingside = 1U << 2U,
    BlackQueenside = 1U << 3U,
    WhiteBoth = WhiteKingside | WhiteQueenside,
    BlackBoth = BlackKingside | BlackQueenside,
    All = WhiteBoth | BlackBoth
};

[[nodiscard]] constexpr CastlingRights operator|(CastlingRights a, CastlingRights b) noexcept {
    return static_cast<CastlingRights>(std::to_underlying(a) | std::to_underlying(b));
}

[[nodiscard]] constexpr CastlingRights operator&(CastlingRights a, CastlingRights b) noexcept {
    return static_cast<CastlingRights>(std::to_underlying(a) & std::to_underlying(b));
}

[[nodiscard]] constexpr CastlingRights operator~(CastlingRights a) noexcept {
    return static_cast<CastlingRights>(std::to_underlying(a) ^
                                       std::to_underlying(CastlingRights::All));
}

constexpr CastlingRights& operator|=(CastlingRights& a, CastlingRights b) noexcept {
    a = a | b;
    return a;
}

constexpr CastlingRights& operator&=(CastlingRights& a, CastlingRights b) noexcept {
    a = a & b;
    return a;
}

[[nodiscard]] constexpr bool has_castling(CastlingRights rights, CastlingRights mask) noexcept {
    return (rights & mask) != CastlingRights::None;
}

enum class MoveFlag : std::uint16_t {
    Normal = 0,
    Promotion = 1U << 14U,
    EnPassant = 2U << 14U,
    Castling = 3U << 14U
};

// 16-bit packed move layout (MSB -> LSB):
//  15  14 | 13  12 | 11  10   9   8   7   6 |  5   4   3   2   1   0
// +-------+--------+------------------------+------------------------+
// | Flag  | Promo  |       To (0..63)       |      From (0..63)      |
// +-------+--------+------------------------+------------------------+
// Flag : 0 = Normal, 1 = Promotion, 2 = EnPassant, 3 = Castling (pre-shifted << 14)
// Promo: 0 = Knight, 1 = Bishop,    2 = Rook,      3 = Queen    (PieceType - Knight)
class Move {
public:
    Move() = default;

    [[nodiscard]] static constexpr Move none() noexcept { return Move{0}; }

    [[nodiscard]] static constexpr Move make(Square from, Square to,
                                             MoveFlag flag = MoveFlag::Normal) noexcept {
        assert(is_valid_square(from) && is_valid_square(to));
        const auto raw = static_cast<std::uint16_t>(std::to_underlying(from) |
                                                    (static_cast<std::uint16_t>(to) << 6U) |
                                                    std::to_underlying(flag));
        return Move{raw};
    }

    [[nodiscard]] static constexpr Move make_promotion(Square from, Square to,
                                                       PieceType promo) noexcept {
        assert(is_valid_square(from) && is_valid_square(to));
        assert(promo >= PieceType::Knight && promo <= PieceType::Queen);
        const auto promo_bits = static_cast<std::uint16_t>(std::to_underlying(promo) -
                                                           std::to_underlying(PieceType::Knight));
        const auto raw = static_cast<std::uint16_t>(
            std::to_underlying(from) | (static_cast<std::uint16_t>(to) << 6U) |
            (promo_bits << 12U) | std::to_underlying(MoveFlag::Promotion));
        return Move{raw};
    }

    [[nodiscard]] constexpr Square from() const noexcept {
        return static_cast<Square>(data_ & 0x3FU);
    }

    [[nodiscard]] constexpr Square to() const noexcept {
        return static_cast<Square>((data_ >> 6U) & 0x3FU);
    }

    [[nodiscard]] constexpr MoveFlag flag() const noexcept {
        return static_cast<MoveFlag>(data_ & (3U << 14U));
    }

    [[nodiscard]] constexpr PieceType promotion_type() const noexcept {
        const auto offset = static_cast<std::uint8_t>((data_ >> 12U) & 0x03U);
        return static_cast<PieceType>(std::to_underlying(PieceType::Knight) + offset);
    }

    [[nodiscard]] constexpr bool is_none() const noexcept { return data_ == 0U; }
    [[nodiscard]] constexpr bool is_promotion() const noexcept {
        return flag() == MoveFlag::Promotion;
    }
    [[nodiscard]] constexpr bool is_en_passant() const noexcept {
        return flag() == MoveFlag::EnPassant;
    }
    [[nodiscard]] constexpr bool is_castling() const noexcept {
        return flag() == MoveFlag::Castling;
    }
    [[nodiscard]] constexpr std::uint16_t raw() const noexcept { return data_; }

    constexpr bool operator==(const Move&) const noexcept = default;

    [[nodiscard]] std::string to_uci() const {
        if (is_none()) {
            return "0000";
        }
        std::string out = square_to_string(from()) + square_to_string(to());
        if (is_promotion()) {
            constexpr std::array<char, 4> PromoChars{'n', 'b', 'r', 'q'};
            const auto idx = static_cast<std::size_t>((data_ >> 12U) & 0x03U);
            out.push_back(PromoChars[idx]);
        }
        return out;
    }

private:
    explicit constexpr Move(std::uint16_t raw) noexcept : data_(raw) {}

    // Intentionally uninitialized so stack-allocated MoveList arrays pay zero constructor cost.
    std::uint16_t data_;
};

static_assert(sizeof(Move) == sizeof(std::uint16_t));
static_assert(std::is_trivially_copyable_v<Move>);

// Fixed-capacity stack-backed move container (zero dynamic heap allocations)
class MoveList {
public:
    constexpr void push_back(Move m) noexcept {
        assert(size_ < MaxMoves);
        moves_[size_++] = m;
    }

    constexpr void clear() noexcept { size_ = 0; }

    [[nodiscard]] constexpr std::size_t size() const noexcept { return size_; }
    [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }

    [[nodiscard]] constexpr Move operator[](std::size_t idx) const noexcept {
        assert(idx < size_);
        return moves_[idx];
    }

    [[nodiscard]] constexpr Move& operator[](std::size_t idx) noexcept {
        assert(idx < size_);
        return moves_[idx];
    }

    [[nodiscard]] constexpr Move* begin() noexcept { return moves_.data(); }
    [[nodiscard]] constexpr Move* end() noexcept { return moves_.data() + size_; }
    [[nodiscard]] constexpr const Move* begin() const noexcept { return moves_.data(); }
    [[nodiscard]] constexpr const Move* end() const noexcept { return moves_.data() + size_; }

private:
    std::array<Move, MaxMoves> moves_;
    std::size_t size_ = 0;
};

}  // namespace bully
