#include "bitboard.hpp"

#include <array>
#include <span>
#include <utility>

namespace bully {

namespace {

[[nodiscard]] Bitboard ray_attacks(Square sq, Bitboard occupied,
                                   std::span<const std::pair<int, int>> directions) noexcept {
    assert(is_valid_square(sq));
    const int start_f = static_cast<int>(std::to_underlying(file_of(sq)));
    const int start_r = static_cast<int>(std::to_underlying(rank_of(sq)));

    Bitboard attacks = 0ULL;
    for (const auto& [df, dr] : directions) {
        int f = start_f + df;
        int r = start_r + dr;
        while (f >= 0 && f < 8 && r >= 0 && r < 8) {
            const Bitboard target = 1ULL << static_cast<unsigned>((r << 3) | f);
            attacks |= target;
            if ((occupied & target) != 0ULL) {
                break;
            }
            f += df;
            r += dr;
        }
    }
    return attacks;
}

}  // namespace

Bitboard bishop_attacks(Square sq, Bitboard occupied) noexcept {
    static constexpr std::array<std::pair<int, int>, 4> DiagonalDirs{{
        {1, 1},
        {-1, 1},
        {1, -1},
        {-1, -1},
    }};
    return ray_attacks(sq, occupied, DiagonalDirs);
}

Bitboard rook_attacks(Square sq, Bitboard occupied) noexcept {
    static constexpr std::array<std::pair<int, int>, 4> OrthogonalDirs{{
        {0, 1},
        {0, -1},
        {1, 0},
        {-1, 0},
    }};
    return ray_attacks(sq, occupied, OrthogonalDirs);
}

}  // namespace bully
