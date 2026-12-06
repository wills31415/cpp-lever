// Bernoulli trials of a lever::rational parameter (design/decisions.md S16). Included on purpose:
// <lever/random.hpp> does not pull lever::rational.
#pragma once

#include <lever/core/contract.hpp>
#include <lever/integer/integer.hpp>
#include <lever/random/integer.hpp>
#include <lever/rational/rational.hpp>

namespace lever::random {

// True with probability exactly p, 0 ≤ p ≤ 1 (narrow contract): with p = a/b in lowest terms,
// uniform_below(b, g) < a, uniform_below of <lever/random/integer.hpp>, with its consumption
// (b = 1 for p = 0 and p = 1: an attempt of one word, accepted with probability 1/2).
template <source G>
constexpr bool bernoulli_trial(rational const& p, G&& g) {
    LEVER_PRE(sign(p) >= 0 && p <= rational(1));
    return uniform_below(p.denominator(), g) < p.numerator();
}

} // namespace lever::random
