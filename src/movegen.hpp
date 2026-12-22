#pragma once

#include "position.hpp"
#include "types.hpp"

#include <cstdint>

namespace bully {

void generate_pseudo_legal_moves(const Position& pos, MoveList& moves) noexcept;
void generate_legal_moves(Position& pos, MoveList& moves) noexcept;

[[nodiscard]] std::uint64_t perft(Position& pos, int depth) noexcept;

}  // namespace bully
