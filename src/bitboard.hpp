#pragma once

#include "types.hpp"

#include <array>
#include <bit>
#include <cassert>

namespace bully {

// Little-Endian Rank-File (LERF) bitboard mapping:
// A1 = bit 0, H1 = bit 7, A8 = bit 56, H8 = bit 63 (North = +8, East = +1).
inline constexpr Bitboard FileABB = 0x0101010101010101ULL;
inline constexpr Bitboard FileBBB = FileABB << 1U;
inline constexpr Bitboard FileCBB = FileABB << 2U;
inline constexpr Bitboard FileDBB = FileABB << 3U;
inline constexpr Bitboard FileEBB = FileABB << 4U;
inline constexpr Bitboard FileFBB = FileABB << 5U;
inline constexpr Bitboard FileGBB = FileABB << 6U;
inline constexpr Bitboard FileHBB = FileABB << 7U;

inline constexpr Bitboard Rank1BB = 0x00000000000000FFULL;
inline constexpr Bitboard Rank2BB = Rank1BB << 8U;
inline constexpr Bitboard Rank3BB = Rank1BB << 16U;
inline constexpr Bitboard Rank4BB = Rank1BB << 24U;
inline constexpr Bitboard Rank5BB = Rank1BB << 32U;
inline constexpr Bitboard Rank6BB = Rank1BB << 40U;
inline constexpr Bitboard Rank7BB = Rank1BB << 48U;
inline constexpr Bitboard Rank8BB = Rank1BB << 56U;

[[nodiscard]] constexpr Bitboard square_bb(Square sq) noexcept {
    assert(is_valid_square(sq));
    return 1ULL << std::to_underlying(sq);
}

[[nodiscard]] constexpr Bitboard file_bb(File f) noexcept {
    return FileABB << std::to_underlying(f);
}

[[nodiscard]] constexpr Bitboard rank_bb(Rank r) noexcept {
    return Rank1BB << (std::to_underlying(r) * 8U);
}

[[nodiscard]] constexpr bool test_bit(Bitboard bb, Square sq) noexcept {
    return (bb & square_bb(sq)) != 0ULL;
}

[[nodiscard]] constexpr int popcount(Bitboard bb) noexcept {
    return std::popcount(bb);
}

[[nodiscard]] constexpr Square lsb(Bitboard bb) noexcept {
    assert(bb != 0ULL);
    return static_cast<Square>(std::countr_zero(bb));
}

[[nodiscard]] constexpr Square pop_lsb(Bitboard& bb) noexcept {
    assert(bb != 0ULL);
    const Square sq = lsb(bb);
    bb &= (bb - 1ULL);
    return sq;
}

[[nodiscard]] constexpr Bitboard pawn_attacks_bb(Color c, Bitboard pawns) noexcept {
    if (c == Color::White) {
        return ((pawns & ~FileABB) << 7U) | ((pawns & ~FileHBB) << 9U);
    }
    return ((pawns & ~FileHBB) >> 7U) | ((pawns & ~FileABB) >> 9U);
}

namespace detail {

consteval std::array<std::array<Bitboard, 64>, 2> build_pawn_attacks() noexcept {
    std::array<std::array<Bitboard, 64>, 2> table{};
    for (std::size_t s = 0; s < 64; ++s) {
        const Bitboard b = square_bb(static_cast<Square>(s));
        table[0][s] = pawn_attacks_bb(Color::White, b);
        table[1][s] = pawn_attacks_bb(Color::Black, b);
    }
    return table;
}

consteval std::array<Bitboard, 64> build_knight_attacks() noexcept {
    std::array<Bitboard, 64> table{};
    constexpr std::array<std::pair<int, int>, 8> Offsets{
        {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}}};
    for (std::size_t s = 0; s < 64; ++s) {
        const auto sq = static_cast<Square>(s);
        const int f = static_cast<int>(file_of(sq));
        const int r = static_cast<int>(rank_of(sq));
        Bitboard attacks = 0ULL;
        for (const auto& [df, dr] : Offsets) {
            const int nf = f + df;
            const int nr = r + dr;
            if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                attacks |= square_bb(make_square(nf, nr));
            }
        }
        table[s] = attacks;
    }
    return table;
}

consteval std::array<Bitboard, 64> build_king_attacks() noexcept {
    std::array<Bitboard, 64> table{};
    for (std::size_t s = 0; s < 64; ++s) {
        const auto sq = static_cast<Square>(s);
        const int f = static_cast<int>(file_of(sq));
        const int r = static_cast<int>(rank_of(sq));
        Bitboard attacks = 0ULL;
        for (int dr = -1; dr <= 1; ++dr) {
            for (int df = -1; df <= 1; ++df) {
                if (df == 0 && dr == 0) {
                    continue;
                }
                const int nf = f + df;
                const int nr = r + dr;
                if (nf >= 0 && nf < 8 && nr >= 0 && nr < 8) {
                    attacks |= square_bb(make_square(nf, nr));
                }
            }
        }
        table[s] = attacks;
    }
    return table;
}

inline constexpr auto PawnAttacksTable = build_pawn_attacks();
inline constexpr auto KnightAttacksTable = build_knight_attacks();
inline constexpr auto KingAttacksTable = build_king_attacks();

}  // namespace detail

[[nodiscard]] constexpr Bitboard pawn_attacks(Color c, Square sq) noexcept {
    assert(is_valid_square(sq));
    return detail::PawnAttacksTable[to_index(c)][to_index(sq)];
}

[[nodiscard]] constexpr Bitboard knight_attacks(Square sq) noexcept {
    assert(is_valid_square(sq));
    return detail::KnightAttacksTable[to_index(sq)];
}

[[nodiscard]] constexpr Bitboard king_attacks(Square sq) noexcept {
    assert(is_valid_square(sq));
    return detail::KingAttacksTable[to_index(sq)];
}

// Baseline v0.1.0 sliding attacks: clean on-the-fly ray generation
[[nodiscard]] Bitboard bishop_attacks(Square sq, Bitboard occupied) noexcept;
[[nodiscard]] Bitboard rook_attacks(Square sq, Bitboard occupied) noexcept;

[[nodiscard]] inline Bitboard queen_attacks(Square sq, Bitboard occupied) noexcept {
    return bishop_attacks(sq, occupied) | rook_attacks(sq, occupied);
}

}  // namespace bully
