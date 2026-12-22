#include "uci.hpp"

#include <format>

namespace bully {

std::string engine_banner() {
    return std::format("{} {} by {}", EngineName, EngineVersion, EngineAuthor);
}

}  // namespace bully
