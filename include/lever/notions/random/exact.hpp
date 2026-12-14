// Draws over exact numbers (design/decisions.md S16, S60): over every type of the protocols of
// <lever/notions/core/exact_number.hpp> — lever::integer and lever::rational declare them —, without including
// their libraries: with the headers of the two libraries, in any order (charter §5.2).
//
//   uniform_below(n, g)     an unbounded integer uniform on [0, n)
//   uniform_int(a, b, g)    an unbounded integer uniform on [a, b]
//   bernoulli_trial(p, g)   true with probability exactly p, an exact fraction in [0, 1]
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/exact_number.hpp>
#include <lever/notions/random/uniform.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace lever::random {

// An integer uniform on [0, n), n > 0 (narrow contract), by rejection: with k the bit length of n
// and m = ⌈k/64⌉, m words of random_bits(g) are read as the digits of a number in base 2^64, the
// first word most significant, of which the k low bits are kept; the number is the result if it is
// below n, otherwise m new words are read. Each attempt succeeds with probability n / 2^k > 1/2:
// m words per attempt, fewer than 2m on average. The law is that of uniform_below(std::uint64_t)
// for n < 2^64, not its words (Lemire's method would need a product of the size of n).
template <unbounded_integer N, source G>
constexpr std::remove_cvref_t<N> uniform_below(N const& n, G&& g) {
    using I = std::remove_cvref_t<N>;
    using M = unbounded_integer_magnitude_t<N>;
    LEVER_PRE(I(0) < n);
    std::size_t const k = n.bit_length();
    std::size_t const m = (k + 63) / 64;
    std::size_t const top = k - 64 * (m - 1); // bits kept from the first word, in [1, 64]
    std::uint64_t const mask = top == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << top) - 1;
    std::remove_cvref_t<decltype(n.magnitude().words())> words(m);
    for (;;) {
        for (std::size_t i = m; i-- > 0;) { // least significant first: the first word drawn is the last
            words[i] = random_bits(g);
        }
        words[m - 1] &= mask;
        M candidate = M::from_words(words);
        if (candidate < n.magnitude()) {
            return I(std::move(candidate));
        }
    }
}

// An integer uniform on [a, b], a ≤ b (narrow contract): a + uniform_below(b − a + 1, g), with its
// consumption.
template <unbounded_integer N, source G>
constexpr std::remove_cvref_t<N> uniform_int(N const& a, N const& b, G&& g) {
    using I = std::remove_cvref_t<N>;
    LEVER_PRE(!(b < a));
    return a + uniform_below(I(b - a + I(1)), g);
}

// True with probability exactly p, 0 ≤ p ≤ 1 (narrow contract): with p = a/b in lowest terms,
// uniform_below(b, g) < a, with its consumption (b = 1 for p = 0 and p = 1: an attempt of one word,
// accepted with probability 1/2).
template <exact_fraction P, source G>
constexpr bool bernoulli_trial(P const& p, G&& g) {
    using I = exact_fraction_integer_t<P>;
    LEVER_PRE(!(p.numerator() < I(0)) && !(p.denominator() < p.numerator()));
    return uniform_below(p.denominator(), g) < p.numerator();
}

} // namespace lever::random
