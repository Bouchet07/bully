#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace bully {

inline constexpr int DefaultBenchDepth = 4;

struct BenchResult {
    std::size_t positions = 0;
    int depth = 0;
    std::uint64_t nodes = 0;
    std::uint64_t elapsed_ms = 0;
    std::uint64_t nps = 0;
};

[[nodiscard]] std::span<const std::string_view> bench_fens() noexcept;

// Executes a silent, deterministic fixed-depth benchmark across the canonical FEN suite.
[[nodiscard]] BenchResult run_bench(int depth = DefaultBenchDepth);

void print_bench(const BenchResult& result, std::ostream& out);

}  // namespace bully
