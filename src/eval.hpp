#pragma once

#include "position.hpp"
#include "types.hpp"

#include <array>

namespace bully {

inline constexpr Score PawnValue = 100;
inline constexpr Score KnightValue = 320;
inline constexpr Score BishopValue = 330;
inline constexpr Score RookValue = 500;
inline constexpr Score QueenValue = 900;

inline constexpr std::array<Score, to_index(PieceType::Count)> PieceValues{
    0, PawnValue, KnightValue, BishopValue, RookValue, QueenValue, 0};

[[nodiscard]] constexpr Score piece_value(PieceType pt) noexcept {
    return PieceValues[to_index(pt)];
}

// Returns static evaluation in centipawns from the side-to-move's perspective.
[[nodiscard]] Score evaluate(const Position& pos) noexcept;

}  // namespace bully
