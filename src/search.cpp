#include "search.hpp"

#include "eval.hpp"
#include "movegen.hpp"

#include <algorithm>
#include <cassert>

namespace bully {

namespace {

[[nodiscard]] Score negamax(Position& pos, int depth, int ply, std::uint64_t& nodes) noexcept {
    if (depth <= 0 || ply >= MaxPly) {
        return evaluate(pos);
    }

    MoveList pseudo;
    generate_pseudo_legal_moves(pos, pseudo);

    int legal_moves = 0;
    Score best_score = -InfiniteScore;

    for (const Move m : pseudo) {
        if (!pos.make_move(m)) {
            continue;
        }
        ++legal_moves;
        ++nodes;

        const Score score = -negamax(pos, depth - 1, ply + 1, nodes);
        pos.unmake_move(m);

        best_score = std::max(best_score, score);
    }

    if (legal_moves == 0) {
        return pos.in_check() ? (-MateScore + ply) : 0;
    }
    return best_score;
}

}  // namespace

SearchResult search_position(Position& pos, int depth) noexcept {
    assert(depth >= 1);
    const int clamped_depth = std::clamp(depth, 1, MaxPly);

    SearchResult result;
    result.depth = clamped_depth;

    MoveList pseudo;
    generate_pseudo_legal_moves(pos, pseudo);

    Score best_score = -InfiniteScore;
    for (const Move m : pseudo) {
        if (!pos.make_move(m)) {
            continue;
        }
        ++result.nodes;

        const Score score = -negamax(pos, clamped_depth - 1, 1, result.nodes);
        pos.unmake_move(m);

        if (score > best_score) {
            best_score = score;
            result.best_move = m;
        }
    }

    if (result.best_move.is_none()) {
        result.score = pos.in_check() ? -MateScore : 0;
    } else {
        result.score = best_score;
    }
    return result;
}

}  // namespace bully
