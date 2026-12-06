// Counter-based mixing (charter R1, R2): the i-th value of a stream depends only on (seed, i),
// never on the order in which values are drawn or on how the work is split.
#pragma once

#include <cstdint>

namespace lever {

// A 64-bit value determined by (seed, index), well spread over its 2^64 values: the finalizer of
// SplitMix64 (Steele, Lea and Flood, 2014) applied to a Weyl sequence. Not a cryptographic hash.
[[nodiscard]] constexpr std::uint64_t mix(std::uint64_t seed, std::uint64_t index) noexcept {
    std::uint64_t z = seed + (index + 1) * 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

} // namespace lever
