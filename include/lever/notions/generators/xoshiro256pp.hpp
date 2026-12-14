// xoshiro256++ (Blackman and Vigna, "Scrambled linear pseudorandom number generators", ACM TOMS
// 47(4), 2021): a linear generator over GF(2) of 256 bits of state with a nonlinear output, period
// 2^256 − 1. Fast and sequential: the n-th word costs n steps, except by the jumps of 2^128 and
// 2^192 steps, which split the period into disjoint streams. For draws indexed by the identity of
// the variables (charter R2), philox4x64 is the generator.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/generators/splitmix64.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>

namespace lever::generators {

class xoshiro256pp {
public:
    using result_type = std::uint64_t;

    static constexpr result_type min() noexcept { return 0; }
    static constexpr result_type max() noexcept { return ~result_type{0}; }

    // The state is four words of splitmix64(seed), as the authors recommend: never all zero.
    constexpr xoshiro256pp() noexcept : xoshiro256pp(0) {}
    constexpr explicit xoshiro256pp(std::uint64_t seed) noexcept {
        splitmix64 source(seed);
        for (auto& word : s_) {
            word = source();
        }
    }

    // A given state, which must not be all zero (the only state outside the period).
    constexpr xoshiro256pp(std::uint64_t s0, std::uint64_t s1, std::uint64_t s2, std::uint64_t s3) : s_{s0, s1, s2, s3} {
        LEVER_PRE((s0 | s1 | s2 | s3) != 0);
    }

    constexpr result_type operator()() noexcept {
        std::uint64_t const word = std::rotl(s_[0] + s_[3], 23) + s_[0];
        std::uint64_t const t = s_[1] << 17;
        s_[2] ^= s_[0];
        s_[3] ^= s_[1];
        s_[1] ^= s_[2];
        s_[0] ^= s_[3];
        s_[2] ^= t;
        s_[3] = std::rotl(s_[3], 45);
        return word;
    }

    // Skips n words, in O(n).
    constexpr void discard(std::uint64_t n) noexcept {
        for (; n != 0; --n) {
            (*this)();
        }
    }

    // Advances by 2^128 words: 2^128 disjoint streams of 2^128 words each.
    constexpr void jump() noexcept {
        constexpr std::uint64_t polynomial[] = {0x180EC6D33CFD0ABAull, 0xD5A61266F0C9392Cull, 0xA9582618E03FC9AAull,
                                                0x39ABDC4529B1661Cull};
        jump_by(polynomial);
    }

    // Advances by 2^192 words: 2^64 groups of streams, one per machine for instance.
    constexpr void long_jump() noexcept {
        constexpr std::uint64_t polynomial[] = {0x76E15D3EFEFDCBBFull, 0xC5004E441C522FB3ull, 0x77710069854EE241ull,
                                                0x39109BB02ACBE635ull};
        jump_by(polynomial);
    }

    // The i-th word of the state, i < 4.
    constexpr std::uint64_t state(std::size_t i) const {
        LEVER_PRE(i < 4);
        return s_[i];
    }

    friend constexpr bool operator==(xoshiro256pp const&, xoshiro256pp const&) = default;

private:
    // The state after 2^k steps is P(T)·s, P the characteristic polynomial's remainder given by
    // its coefficients, lowest first (the authors' tables, checked by tools/references/generators.py
    // against the 2^k-th power of the transition matrix over GF(2)).
    constexpr void jump_by(std::uint64_t const (&polynomial)[4]) noexcept {
        std::uint64_t jumped[4] = {0, 0, 0, 0};
        for (std::uint64_t const coefficients : polynomial) {
            for (int b = 0; b < 64; ++b) {
                if (((coefficients >> b) & 1u) != 0) {
                    for (std::size_t i = 0; i < 4; ++i) {
                        jumped[i] ^= s_[i];
                    }
                }
                (*this)();
            }
        }
        for (std::size_t i = 0; i < 4; ++i) {
            s_[i] = jumped[i];
        }
    }

    std::uint64_t s_[4] = {0, 0, 0, 0};
};

} // namespace lever::generators
