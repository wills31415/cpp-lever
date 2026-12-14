// Bernoulli trials with an exact parameter: true with probability exactly p (design/decisions.md
// S16). An exact fraction as the parameter (lever::rational): <lever/notions/random/exact.hpp> (S60).
//
//   bernoulli_trial(num, den, g)   p = num/den, machine integers
//   bernoulli_trial(p, g)          p a binary64 number, read digit by digit
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/random/uniform.hpp>

#include <bit>
#include <cstdint>

namespace lever::random {

// True with probability exactly num/den, 0 ≤ num ≤ den, den > 0 (narrow contract):
// uniform_below(den, g) < num. Consumption: that of uniform_below(den, g), whatever num.
template <source G>
constexpr bool bernoulli_trial(std::uint64_t num, std::uint64_t den, G&& g) {
    LEVER_PRE(den != 0 && num <= den);
    return uniform_below(den, g) < num;
}

// True with probability exactly p, p a binary64 number of [0, 1] (narrow contract: NaN and values
// outside are refused). True iff U < p, U the real number of [0, 1) whose binary digits are the
// words of random_bits(g), first word first: the words of U and of p (a finite binary expansion)
// are compared one by one; the first that differ decide, and once p has no digit left, U ≥ p.
// Consumption: one word, and one more with probability 2^−64 each time U's word equals p's;
// none when p is 0 or 1.
template <source G>
constexpr bool bernoulli_trial(double p, G&& g) {
    LEVER_PRE(p >= 0 && p <= 1);
    if (p == 0) {
        return false;
    }
    if (p == 1) {
        return true;
    }
    std::uint64_t const b = std::bit_cast<std::uint64_t>(p);
    auto const biased_exponent = static_cast<int>(b >> 52);
    std::uint64_t const fraction = b & 0x000F'FFFF'FFFF'FFFFull;
    std::uint64_t const m = biased_exponent == 0 ? fraction : fraction | 0x0010'0000'0000'0000ull;
    int const e = biased_exponent == 0 ? -1074 : biased_exponent - 1075; // p = m · 2^e
    // Word j of p: ⌊p · 2^(64(j+1))⌋ mod 2^64 = ⌊m · 2^s⌋ mod 2^64, s = e + 64(j + 1).
    for (int s = e + 64;; s += 64) {
        std::uint64_t const p_word = s >= 64 ? 0 : s >= 0 ? m << s : s > -64 ? m >> -s : 0;
        std::uint64_t const u_word = random_bits(g);
        if (u_word != p_word) {
            return u_word < p_word;
        }
        // No digit of p beyond this word: U ≥ p.
        if (s >= 0 || (s > -64 && (m & ((std::uint64_t{1} << -s) - 1)) == 0)) {
            return false;
        }
    }
}

} // namespace lever::random
