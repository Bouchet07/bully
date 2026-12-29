#pragma once

#include "position.hpp"
#include "types.hpp"

#include <iosfwd>
#include <span>
#include <string>
#include <string_view>

namespace bully {

#ifndef BULLY_VERSION
#define BULLY_VERSION "0.1.0"
#endif

inline constexpr std::string_view EngineName = "Bully";
inline constexpr std::string_view EngineVersion = BULLY_VERSION;
inline constexpr std::string_view EngineAuthor = "Diego Bouchet";

[[nodiscard]] std::string engine_banner();

[[nodiscard]] Move parse_uci_move(Position& pos, std::string_view uci_text) noexcept;

void uci_loop(std::istream& in, std::ostream& out);

int run_cli_args(std::span<const std::string_view> args, std::ostream& out);

}  // namespace bully
