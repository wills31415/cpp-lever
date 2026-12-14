// SplitMix64 (Steele, Lea and Flood, 2014; the form published by Vigna): a Weyl sequence of step
// γ = 0x9E3779B97F4A7C15 through a 64-bit finalizer. Its i-th word is lever::mix(seed, i)
// (<lever/notions/core/mix.hpp>): the generator is counter-based, so discard(n) and seek(i) cost O(1).
// Period 2^64. Its main use is to seed the other generators from a 64-bit seed.
#pragma once

#include <lever/notions/core/mix.hpp>

#include <cstdint>

namespace lever::generators {

class splitmix64 {
public:
    using result_type = std::uint64_t;

    static constexpr result_type min() noexcept { return 0; }
    static constexpr result_type max() noexcept { return ~result_type{0}; }

    // The Weyl step γ: the state advances by γ per word.
    static constexpr std::uint64_t increment = 0x9E3779B97F4A7C15ull;

    constexpr splitmix64() noexcept = default;
    constexpr explicit splitmix64(std::uint64_t initial_state) noexcept : state_(initial_state) {}

    // The next word: one addition and the finalizer, i.e. lever::mix(state, 0).
    constexpr result_type operator()() noexcept {
        std::uint64_t const word = mix(state_, 0);
        state_ += increment;
        return word;
    }

    // Skips n words, in O(1).
    constexpr void discard(std::uint64_t n) noexcept { state_ += n * increment; }

    // The state: the i-th word from here is lever::mix(state(), i).
    constexpr std::uint64_t state() const noexcept { return state_; }

    friend constexpr bool operator==(splitmix64 const&, splitmix64 const&) = default;

private:
    std::uint64_t state_ = 0;
};

} // namespace lever::generators
