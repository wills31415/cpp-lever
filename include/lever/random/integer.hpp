// Uniform draws over lever::integer, without bound on the size (design/decisions.md S16). Included
// on purpose: <lever/random.hpp> does not pull lever::integer.
//
//   uniform_below(n, g)     an integer uniform on [0, n), n a lever::integer
//   uniform_int(a, b, g)    an integer uniform on [a, b]
#pragma once

#include <lever/bigint/natural.hpp>
#include <lever/core/contract.hpp>
#include <lever/integer/integer.hpp>
#include <lever/random/uniform.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lever::random {

// An integer uniform on [0, n), n > 0 (narrow contract), by rejection: with k the bit length of n
// and m = ⌈k/64⌉, m words of random_bits(g) are read as the digits of a number in base 2^64, the
// first word most significant, of which the k low bits are kept; the number is the result if it is
// below n, otherwise m new words are read. Each attempt succeeds with probability n / 2^k > 1/2:
// m words per attempt, fewer than 2m on average. The law is that of uniform_below(std::uint64_t)
// for n < 2^64, not its words (Lemire's method would need a product of the size of n).
template <source G>
constexpr integer uniform_below(integer const& n, G&& g) {
    LEVER_PRE(sign(n) > 0);
    std::size_t const k = n.bit_length();
    std::size_t const m = (k + 63) / 64;
    std::size_t const top = k - 64 * (m - 1); // bits kept from the first word, in [1, 64]
    std::uint64_t const mask = top == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << top) - 1;
    std::vector<std::uint64_t> words(m);
    for (;;) {
        for (std::size_t i = m; i-- > 0;) { // least significant first: the first word drawn is the last
            words[i] = random_bits(g);
        }
        words[m - 1] &= mask;
        auto candidate = bigint::natural::from_words(words);
        if (candidate < n.magnitude()) {
            return integer(static_cast<bigint::natural&&>(candidate));
        }
    }
}

// An integer uniform on [a, b], a ≤ b (narrow contract): a + uniform_below(b − a + 1, g), with its
// consumption.
template <source G>
constexpr integer uniform_int(integer const& a, integer const& b, G&& g) {
    LEVER_PRE(a <= b);
    return a + uniform_below(b - a + 1, g);
}

} // namespace lever::random
