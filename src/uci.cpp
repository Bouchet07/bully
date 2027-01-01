#include "uci.hpp"

#include "bench.hpp"
#include "movegen.hpp"
#include "search.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <format>
#include <iostream>

namespace bully {

namespace {

[[nodiscard]] std::string_view next_token(std::string_view& line) noexcept {
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
        line.remove_prefix(1);
    }
    const std::size_t pos = line.find_first_of(" \t");
    if (pos == std::string_view::npos) {
        const std::string_view tok = line;
        line = {};
        return tok;
    }
    const std::string_view tok = line.substr(0, pos);
    line.remove_prefix(pos + 1);
    return tok;
}

[[nodiscard]] bool parse_positive_int(std::string_view tok, int& out_value) noexcept {
    if (tok.empty()) {
        return false;
    }
    int val = 0;
    const auto [ptr, ec] = std::from_chars(tok.data(), tok.data() + tok.size(), val);
    if (ec != std::errc{} || ptr != tok.data() + tok.size() || val < 1) {
        return false;
    }
    out_value = val;
    return true;
}

[[nodiscard]] std::uint64_t compute_nps(std::uint64_t nodes, double seconds) noexcept {
    const double safe_seconds = std::max(seconds, 1e-6);
    return static_cast<std::uint64_t>(static_cast<double>(nodes) / safe_seconds);
}

void run_perft_divide(Position& pos, int depth, std::ostream& out) {
    const auto start = std::chrono::steady_clock::now();

    MoveList legal;
    generate_legal_moves(pos, legal);

    std::uint64_t total_nodes = 0ULL;
    for (const Move m : legal) {
        const bool ok = pos.make_move(m);
        assert(ok);
        (void)ok;
        const std::uint64_t nodes = (depth <= 1) ? 1ULL : perft(pos, depth - 1);
        pos.unmake_move(m);
        total_nodes += nodes;
        out << std::format("{}: {}\n", m.to_uci(), nodes);
    }

    const auto end = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(end - start).count();
    const auto ms = static_cast<std::uint64_t>(seconds * 1000.0);

    out << std::format("\nNodes searched: {}\n", total_nodes);
    out << std::format("Time: {} ms\n", ms);
    out << std::format("NPS: {}\n", compute_nps(total_nodes, seconds));
    out.flush();
}

void handle_position_command(Position& pos, std::string_view rest) {
    const std::string_view mode = next_token(rest);
    if (mode == "startpos") {
        (void)pos.set_fen(StartFen);
        const std::string_view maybe_moves = next_token(rest);
        if (maybe_moves != "moves") {
            return;
        }
    } else if (mode == "fen") {
        std::string fen_str;
        bool has_moves = false;
        while (!rest.empty()) {
            const std::string_view tok = next_token(rest);
            if (tok.empty()) {
                break;
            }
            if (tok == "moves") {
                has_moves = true;
                break;
            }
            if (!fen_str.empty()) {
                fen_str.push_back(' ');
            }
            fen_str.append(tok);
        }
        if (!pos.set_fen(fen_str) || !has_moves) {
            return;
        }
    } else {
        return;
    }

    while (!rest.empty()) {
        const std::string_view move_tok = next_token(rest);
        if (move_tok.empty()) {
            break;
        }
        const Move m = parse_uci_move(pos, move_tok);
        if (m.is_none() || !pos.make_move(m)) {
            break;
        }
    }
}

[[nodiscard]] std::string format_uci_score(Score score) {
    if (score >= MateThreshold) {
        const int mate_plies = MateScore - score;
        return std::format("mate {}", (mate_plies + 1) / 2);
    }
    if (score <= -MateThreshold) {
        const int mate_plies = MateScore + score;
        return std::format("mate -{}", (mate_plies + 1) / 2);
    }
    return std::format("cp {}", score);
}

void handle_go_command(Position& pos, std::string_view rest, std::ostream& out) {
    int depth = DefaultSearchDepth;
    while (!rest.empty()) {
        const std::string_view tok = next_token(rest);
        if (tok == "depth") {
            (void)parse_positive_int(next_token(rest), depth);
        }
    }

    const auto start = std::chrono::steady_clock::now();
    const SearchResult res = search_position(pos, depth);
    const auto end = std::chrono::steady_clock::now();

    if (res.best_move.is_none()) {
        out << "bestmove 0000\n";
        out.flush();
        return;
    }

    const double seconds = std::chrono::duration<double>(end - start).count();
    const auto ms = static_cast<std::uint64_t>(seconds * 1000.0);
    const std::uint64_t nps = compute_nps(res.nodes, seconds);

    out << std::format("info depth {} score {} nodes {} time {} nps {} pv {}\n", res.depth,
                       format_uci_score(res.score), res.nodes, ms, nps, res.best_move.to_uci());
    out << std::format("bestmove {}\n", res.best_move.to_uci());
    out.flush();
}

}  // namespace

std::string engine_banner() {
    return std::format("{} {} by {}", EngineName, EngineVersion, EngineAuthor);
}

Move parse_uci_move(Position& pos, std::string_view uci_text) noexcept {
    if (uci_text.size() != 4 && uci_text.size() != 5) {
        return Move::none();
    }

    std::array<char, 5> normalized{};
    for (std::size_t i = 0; i < uci_text.size(); ++i) {
        char ch = uci_text[i];
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
        normalized[i] = ch;
    }
    const std::string_view target{normalized.data(), uci_text.size()};

    MoveList legal;
    generate_legal_moves(pos, legal);
    for (const Move m : legal) {
        if (m.to_uci() == target) {
            return m;
        }
    }
    return Move::none();
}

void uci_loop(std::istream& in, std::ostream& out) {
    Position pos;

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        std::string_view view{line};
        const std::string_view cmd = next_token(view);
        if (cmd.empty()) {
            continue;
        }

        if (cmd == "uci") {
            out << std::format("id name {} {}\n", EngineName, EngineVersion);
            out << std::format("id author {}\n", EngineAuthor);
            out << "uciok\n";
            out.flush();
        } else if (cmd == "isready") {
            out << "readyok\n";
            out.flush();
        } else if (cmd == "ucinewgame") {
            (void)pos.set_fen(StartFen);
        } else if (cmd == "position") {
            handle_position_command(pos, view);
        } else if (cmd == "go") {
            handle_go_command(pos, view, out);
        } else if (cmd == "stop") {
            // Synchronous baseline mover finishes immediately; nothing to abort.
        } else if (cmd == "d") {
            out << pos.pretty();
            out.flush();
        } else if (cmd == "perft") {
            int depth = 1;
            if (parse_positive_int(next_token(view), depth)) {
                run_perft_divide(pos, depth, out);
            }
        } else if (cmd == "bench") {
            int depth = DefaultBenchDepth;
            const std::string_view depth_tok = next_token(view);
            if (!depth_tok.empty() && !parse_positive_int(depth_tok, depth)) {
                continue;
            }
            print_bench(run_bench(depth), out);
        } else if (cmd == "quit") {
            break;
        }
    }
}

int run_cli_args(std::span<const std::string_view> args, std::ostream& out) {
    if (args.empty()) {
        return 0;
    }

    const std::string_view cmd = args[0];
    if (cmd == "bench") {
        int depth = DefaultBenchDepth;
        if (args.size() >= 2 && !parse_positive_int(args[1], depth)) {
            return 1;
        }
        print_bench(run_bench(depth), out);
        return 0;
    }

    if (cmd == "perft") {
        int depth = 4;
        if (args.size() >= 2 && !parse_positive_int(args[1], depth)) {
            return 1;
        }
        Position pos;
        run_perft_divide(pos, depth, out);
        return 0;
    }

    return 1;
}

}  // namespace bully
