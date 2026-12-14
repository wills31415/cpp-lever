// PCG64, "XSL RR 128/64" (O'Neill, "PCG: a family of simple fast space-efficient statistically
// good algorithms for random number generation", 2014): a linear congruential generator modulo
// 2^128 whose state is folded to 64 bits and rotated. Period 2^128 per stream, 2^127 streams (the
// odd increments); advance(n) jumps n steps in O(log n) (Brown, "Random number generation with
// arbitrary strides", 1994). The generator of pcg-cpp's pcg64 and of NumPy's PCG64. The 128-bit
// arithmetic is written on 64-bit words (big_integers's portable product): no __int128 is needed.
#pragma once

#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/core/contract.hpp>

#include <bit>
#include <cstdint>

namespace lever::generators {

// An unsigned 128-bit value, high · 2^64 + low: the state, increment, seed and stream of pcg64.
struct uint128 {
    std::uint64_t high = 0;
    std::uint64_t low = 0;

    friend constexpr bool operator==(uint128 const&, uint128 const&) = default;
};

class pcg64 {
public:
    using result_type = std::uint64_t;

    static constexpr result_type min() noexcept { return 0; }
    static constexpr result_type max() noexcept { return ~result_type{0}; }

    // pcg-cpp's default stream, 0x5851F42D4C957F2D14057B7EF767814F / 2.
    static constexpr uint128 default_stream = {0x2C28FA16A64ABF96ull, 0x8A02BDBF7BB3C0A7ull};
    // The multiplier of the congruence.
    static constexpr uint128 multiplier = {0x2360ED051FC65DA4ull, 0x4385DF649FCCF645ull};

    constexpr pcg64() noexcept : pcg64(uint128{}) {}
    constexpr explicit pcg64(std::uint64_t seed) noexcept : pcg64(uint128{0, seed}) {}

    // pcg-cpp's seeding: increment 2 · stream + 1 (the stream modulo 2^127), state 0, one step,
    // plus the seed, one step.
    constexpr explicit pcg64(uint128 seed, uint128 stream = default_stream) noexcept
        : increment_{(stream.high << 1) | (stream.low >> 63), (stream.low << 1) | 1u} {
        step();
        state_ = add(state_, seed);
        step();
    }

    // A given state and increment; the increment must be odd.
    static constexpr pcg64 from_state(uint128 current, uint128 odd_increment) {
        LEVER_PRE((odd_increment.low & 1u) != 0);
        pcg64 g;
        g.state_ = current;
        g.increment_ = odd_increment;
        return g;
    }

    constexpr result_type operator()() noexcept {
        step();
        auto const rotation = static_cast<int>(state_.high >> 58);
        return std::rotr(state_.high ^ state_.low, rotation);
    }

    // Advances by delta steps in O(log delta) (Brown, 1994): the affine map x ↦ a·x + c composed
    // with itself by squaring.
    constexpr void advance(uint128 delta) noexcept {
        uint128 total_multiplier{0, 1}, total_increment{0, 0};
        uint128 a = multiplier, c = increment_;
        while (delta.high != 0 || delta.low != 0) {
            if ((delta.low & 1u) != 0) {
                total_multiplier = multiply(total_multiplier, a);
                total_increment = add(multiply(total_increment, a), c);
            }
            c = multiply(add(a, uint128{0, 1}), c);
            a = multiply(a, a);
            delta = {delta.high >> 1, (delta.low >> 1) | (delta.high << 63)};
        }
        state_ = add(multiply(total_multiplier, state_), total_increment);
    }

    // Skips n words, in O(log n).
    constexpr void discard(std::uint64_t n) noexcept { advance(uint128{0, n}); }

    constexpr uint128 state() const noexcept { return state_; }
    constexpr uint128 increment() const noexcept { return increment_; }

    friend constexpr bool operator==(pcg64 const&, pcg64 const&) = default;

private:
    static constexpr uint128 add(uint128 a, uint128 b) noexcept {
        std::uint64_t const low = a.low + b.low;
        return {a.high + b.high + (low < a.low ? 1u : 0u), low};
    }

    // a · b modulo 2^128.
    static constexpr uint128 multiply(uint128 a, uint128 b) noexcept {
        auto const p = big_integers::detail::multiply(a.low, b.low);
        return {p.high + a.low * b.high + a.high * b.low, p.low};
    }

    constexpr void step() noexcept { state_ = add(multiply(state_, multiplier), increment_); }

    uint128 state_{};
    uint128 increment_{0, 1};
};

} // namespace lever::generators
