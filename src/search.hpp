#pragma once

#include "position.hpp"
#include "types.hpp"

#include <cstdint>

namespace bully {

inline constexpr int DefaultSearchDepth = 3;
inline constexpr Score InfiniteScore = 32000;
inline constexpr Score MateScore = 30000;
inline constexpr Score MateThreshold = MateScore - MaxPly;

struct SearchResult {
    Move best_move = Move::none();
    Score score = 0;
    int depth = 0;
    std::uint64_t nodes = 0;
};

[[nodiscard]] SearchResult search_position(Position& pos, int depth = DefaultSearchDepth) noexcept;

}  // namespace bully
