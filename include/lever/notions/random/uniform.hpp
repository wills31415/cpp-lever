// Uniform draws with an exact law: random words, integers below a bound or in an interval, and
// reals in [0, 1) (design/decisions.md S16).
//
//   random_bits(g)          64 uniform bits, from any generator
//   uniform_below(n, g)     an integer uniform on [0, n)                         (Lemire, 2019)
//   uniform_int(a, b, g)    an integer uniform on [a, b]
//   uniform_real<T>(g)      U rounded down to T: each x of T in [0, 1) with probability x⁺ − x
//   uniform_dyadic<T>(g)    uniform on the 2^p multiples of 2^−p in [0, 1), p the precision of T
//
// "Exact law": when the generator's words are independent and uniform, every probability is the
// one stated, without rounding or modulo bias. The algorithms are fixed and written on integers:
// a draw is a function of the generator's words alone, the same bits on every platform, compiler
// and option set, and in constant evaluation (charter R3), and its consumption of words is part of
// its contract (charter §4.9). The generator is the last argument and may be a temporary, so that
// a draw can read a substream of its own (charter R2):
//
//   lever::generators::philox4x64 g(seed);
//   for (std::uint64_t i = 0; i < n; ++i)                  // in any order, on any number of threads
//       x[i] = lever::random::uniform_below(6, g.substream(i));
#pragma once

#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/generators/bit_generator.hpp>

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace lever::random {

// A generator that a draw can call: a bit generator, possibly a temporary, not const.
template <class G>
concept source = generators::bit_generator<std::remove_cvref_t<G>> && !std::is_const_v<std::remove_reference_t<G>>;

// 64 uniform bits. A generator of 2^64 values gives one word. A generator of 2^w values
// (w < 64) gives ⌈64/w⌉ words, concatenated, the first one most significant, the leading excess
// bits discarded. Any other range R (minstd_rand…): each word is rejected until it lies below
// 2^w, w = ⌊log2 R⌋, then as before. Wide contract.
template <source G>
constexpr std::uint64_t random_bits(G&& g) {
    using generator = std::remove_cvref_t<G>;
    constexpr auto low = static_cast<std::uint64_t>(generator::min());
    constexpr std::uint64_t span = static_cast<std::uint64_t>(generator::max()) - low; // range − 1
    if constexpr (span == ~std::uint64_t{0}) {
        return static_cast<std::uint64_t>(g()) - low;
    } else {
        constexpr bool power_of_two = (span & (span + 1)) == 0;
        constexpr int width = std::bit_width(span + 1) - 1; // ⌊log2(range)⌋
        std::uint64_t result = 0;
        for (int filled = 0; filled < 64;) {
            std::uint64_t const v = static_cast<std::uint64_t>(g()) - low;
            if constexpr (!power_of_two) {
                if ((v >> width) != 0) {
                    continue; // outside [0, 2^w): rejected
                }
            }
            result = (result << width) | v;
            filled += width;
        }
        return result;
    }
}

namespace detail {
namespace bigint = big_integers;

// a · b on words of type W (8 to 64 bits): {low, high}.
template <std::unsigned_integral W>
struct product {
    W low;
    W high;
};

template <std::unsigned_integral W>
constexpr product<W> multiply(W a, W b) noexcept {
    if constexpr (std::same_as<W, std::uint64_t>) {
        auto const p = bigint::detail::multiply(a, b);
        return {p.low, p.high};
    } else {
        static_assert(std::numeric_limits<W>::digits <= 32);
        std::uint64_t const p = std::uint64_t{a} * std::uint64_t{b};
        return {static_cast<W>(p), static_cast<W>(p >> std::numeric_limits<W>::digits)};
    }
}

// Lemire's method ("Fast random integer generation in an interval", ACM TOMS 29(1), 2019) on
// words of w bits: x uniform on [0, 2^w), m = x · n; the high word of m is uniform on [0, n) once
// the x whose low word falls below 2^w mod n are rejected (each value of the high word then has
// exactly ⌊2^w / n⌋ preimages). The threshold, a division, is computed only when the low word is
// below n. Generic in w so that the law is checked by enumeration on 8- and 16-bit words.
template <std::unsigned_integral W, class Next>
constexpr W lemire(W n, Next& next) {
    product<W> m = multiply<W>(next(), n);
    if (m.low < n) {
        auto const threshold = static_cast<W>(static_cast<W>(W{0} - n) % n); // 2^w mod n
        while (m.low < threshold) {
            m = multiply<W>(next(), n);
        }
    }
    return m.high;
}

} // namespace detail

// An integer uniform on [0, n), n > 0 (narrow contract). Lemire's method: one word of
// random_bits(g), and one more each time a word is rejected, with probability (2^64 mod n) / 2^64
// < n / 2^64 each; a division only when the first product's low word is below n.
template <source G>
constexpr std::uint64_t uniform_below(std::uint64_t n, G&& g) {
    LEVER_PRE(n != 0);
    auto next = [&g] { return random_bits(g); };
    return detail::lemire<std::uint64_t>(n, next);
}

// An integer uniform on [a, b], a ≤ b (narrow contract), for every integer type of at most 64
// bits but bool: a + uniform_below(b − a + 1, g), computed modulo 2^64, or a + random_bits(g)
// when [a, b] holds 2^64 values. Consumption: that of uniform_below or of random_bits.
template <std::integral T, source G>
    requires(!std::same_as<T, bool> && sizeof(T) <= 8)
constexpr T uniform_int(T a, T b, G&& g) {
    LEVER_PRE(a <= b);
    using U = std::make_unsigned_t<T>;
    auto const span = static_cast<std::uint64_t>(static_cast<U>(static_cast<U>(b) - static_cast<U>(a)));
    std::uint64_t const offset = span == ~std::uint64_t{0} ? random_bits(g) : uniform_below(span + 1, g);
    return static_cast<T>(static_cast<U>(static_cast<U>(a) + static_cast<U>(offset)));
}

namespace detail {

template <class T>
concept binary32_or_64 = std::same_as<T, float> || std::same_as<T, double>;

template <class T>
using bits_of = std::conditional_t<std::same_as<T, double>, std::uint64_t, std::uint32_t>;

} // namespace detail

// U rounded down to T, U the real number of [0, 1) whose binary digits are the words of
// random_bits(g), the first word first: every x of T in [0, 1) is drawn with probability x⁺ − x,
// subnormals included, and 1 never (the rounding is downward). Consumption: words up to the
// first nonzero one (at most 17 for double, 3 for float: beyond, U < 2^−1074, resp. 2^−149, and
// the result is +0); then one more word when the first nonzero word holds fewer bits after its
// leading 1 than the result needs (probability 2^−12 for double, 2^−41 for float, at the first
// word). Since the result's ulp is a multiple of the weight of the last word read, the digits not
// read cannot change it: the result is exactly U rounded down. Wide contract.
template <detail::binary32_or_64 T, source G>
constexpr T uniform_real(G&& g) {
    using bits = detail::bits_of<T>;
    constexpr int fraction_bits = std::numeric_limits<T>::digits - 1; // 52, 23
    constexpr int last_normal = 1 - std::numeric_limits<T>::min_exponent; // 1022, 126: U ≥ 2^−last_normal is normal
    constexpr int last = last_normal + fraction_bits;                      // 1074, 149: the least subnormal is 2^−last

    // U ∈ [2^−k, 2^(1−k)): k − 1 leading zero digits.
    int k = 0;
    std::uint64_t word = random_bits(g);
    while (word == 0) {
        k += 64;
        if (k >= last) {
            return T(0);
        }
        word = random_bits(g);
    }
    int const zeros = std::countl_zero(word);
    k += zeros + 1;
    if (k > last) {
        return T(0);
    }
    // The digits after the leading 1, left-aligned; completed from the next word if needed.
    int const needed = k <= last_normal ? fraction_bits : last - k;
    int const available = 63 - zeros;
    std::uint64_t digits = zeros == 63 ? 0 : word << (zeros + 1);
    if (available < needed) {
        digits |= random_bits(g) >> available;
    }
    if (k <= last_normal) {
        auto const biased_exponent = static_cast<bits>(last_normal + 1 - k);
        auto const fraction = static_cast<bits>(digits >> (64 - fraction_bits));
        return std::bit_cast<T>(static_cast<bits>((biased_exponent << fraction_bits) | fraction));
    } else {
        // Subnormal: U · 2^last rounded down, a leading 1 and `needed` digits.
        std::uint64_t const n = (std::uint64_t{1} << needed) | (needed == 0 ? 0 : digits >> (64 - needed));
        return std::bit_cast<T>(static_cast<bits>(n));
    }
}

// Uniform on the 2^p multiples of 2^−p in [0, 1), p the precision of T (53 for double, 24 for
// float): the leading p bits of one word of random_bits(g), scaled exactly. Exactly one word;
// faster than uniform_real, whose law is finer near 0 (it reaches every float). Wide contract.
template <detail::binary32_or_64 T, source G>
constexpr T uniform_dyadic(G&& g) {
    constexpr int p = std::numeric_limits<T>::digits;
    std::uint64_t const k = random_bits(g) >> (64 - p);
    if constexpr (std::same_as<T, double>) {
        return static_cast<double>(k) * 0x1p-53;
    } else {
        return static_cast<float>(static_cast<std::uint32_t>(k)) * 0x1p-24f;
    }
}

} // namespace lever::random
