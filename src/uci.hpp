#pragma once

#include <string>
#include <string_view>

namespace bully {

inline constexpr std::string_view EngineName = "Bully";
inline constexpr std::string_view EngineVersion = "0.1.0";
inline constexpr std::string_view EngineAuthor = "Diego Bouchet";

[[nodiscard]] std::string engine_banner();

}  // namespace bully
