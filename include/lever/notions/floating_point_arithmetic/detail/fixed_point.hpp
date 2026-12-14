// Multiprecision fixed point: the accurate phase of correct rounding by Ziv's method (Ziv, "Fast
// evaluation of elementary mathematical functions with correctly rounded last bit", ACM TOMS 17(3),
// 1991; Muller et al., Handbook of Floating-Point Arithmetic, 2nd ed., 2018, §10.5). A means of the
// substrate, in namespace detail: no public guarantee of its own; the elementary functions build
// their accurate phase on it (design/decisions.md S13). Not included by <lever/floating_point_arithmetic>.
//
// fixed<L>: L words of 64 bits, w[0] the most significant, and a separate sign; its value is
//     (−1)^negative · W · 2^−F,   W = Σ w[i] · 2^(64 (L − 1 − i)),   F = 64 L − 16:
// 16 integer bits (|value| < 2^15) and F fraction bits. Every operation truncates toward zero, so
// each adds at most 2^−F of absolute error (one unit of W), which the callers' error bounds count.
//
// round_nearest<T> rounds a non-negative W · 2^(E − F) to nearest in float or double (a tie
// upward), subnormals, zero and overflow to infinity included. A value enclosed in [low, high] is
// decided when both bounds round alike: rounding is monotonic, and the enclosed value of a
// transcendental function at a floating-point number is never a midpoint.
//
// Integer arithmetic only, on big_integers's portable double-word primitives (no 128-bit integer type),
// constexpr throughout.
#pragma once

#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>

#include <bit>
#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic::detail {
namespace bigint = big_integers;

template <int L>
struct fixed {
    static_assert(L >= 2, "a fixed-point number has at least two words");
    static constexpr int words = L;
    static constexpr int integer_bits = 16;
    static constexpr int fraction_bits = 64 * L - integer_bits;
    std::uint64_t w[L]{};
    bool negative = false;

    constexpr bool is_zero() const noexcept {
        for (int i = 0; i < L; ++i) {
            if (w[i] != 0) {
                return false;
            }
        }
        return true;
    }
};

// a · b + c + d, exact in two words (a · b + 2 (2^64 − 1) < 2^128).
constexpr bigint::detail::double_word multiply_add(std::uint64_t a, std::uint64_t b, std::uint64_t c,
                                                   std::uint64_t d) noexcept {
    bigint::detail::double_word p = bigint::detail::multiply(a, b);
    std::uint64_t carry = 0;
    p.low = bigint::detail::add_carry(p.low, c, carry);
    p.high += carry;
    carry = 0;
    p.low = bigint::detail::add_carry(p.low, d, carry);
    p.high += carry;
    return p;
}

// ---- Magnitudes ------------------------------------------------------------------------------

template <int L>
constexpr int compare_magnitude(fixed<L> const& a, fixed<L> const& b) noexcept {
    for (int i = 0; i < L; ++i) {
        if (a.w[i] != b.w[i]) {
            return a.w[i] < b.w[i] ? -1 : 1;
        }
    }
    return 0;
}

template <int L>
constexpr fixed<L> add_magnitude(fixed<L> const& a, fixed<L> const& b) noexcept {
    fixed<L> r;
    std::uint64_t carry = 0;
    for (int i = L - 1; i >= 0; --i) {
        r.w[i] = bigint::detail::add_carry(a.w[i], b.w[i], carry);
    }
    return r;
}

// |a| − |b|, for |a| ≥ |b|.
template <int L>
constexpr fixed<L> subtract_magnitude(fixed<L> const& a, fixed<L> const& b) noexcept {
    fixed<L> r;
    std::uint64_t borrow = 0;
    for (int i = L - 1; i >= 0; --i) {
        r.w[i] = bigint::detail::subtract_borrow(a.w[i], b.w[i], borrow);
    }
    return r;
}

// ---- Signed ----------------------------------------------------------------------------------

template <int L>
constexpr fixed<L> add(fixed<L> const& a, fixed<L> const& b) noexcept {
    if (a.negative == b.negative) {
        fixed<L> r = add_magnitude(a, b);
        r.negative = a.negative;
        return r;
    }
    bool const a_larger = compare_magnitude(a, b) >= 0;
    fixed<L> r = a_larger ? subtract_magnitude(a, b) : subtract_magnitude(b, a);
    r.negative = (a_larger ? a.negative : b.negative) && !r.is_zero();
    return r;
}

template <int L>
constexpr fixed<L> subtract(fixed<L> const& a, fixed<L> b) noexcept {
    b.negative = !b.negative && !b.is_zero();
    return add(a, b);
}

template <int L>
constexpr fixed<L> negated(fixed<L> a) noexcept {
    a.negative = !a.negative && !a.is_zero();
    return a;
}

// a · b, truncated.
template <int L>
constexpr fixed<L> multiply(fixed<L> const& a, fixed<L> const& b) noexcept {
    std::uint64_t p[2 * L]{}; // p[0] the most significant
    for (int i = L - 1; i >= 0; --i) {
        std::uint64_t carry = 0;
        for (int j = L - 1; j >= 0; --j) {
            auto const t = multiply_add(a.w[i], b.w[j], p[i + j + 1], carry);
            p[i + j + 1] = t.low;
            carry = t.high;
        }
        p[i] += carry;
    }
    // W = P · 2^−F: P shifted right by F = 64 L − 16 bits, that is L words less 16 bits.
    fixed<L> r;
    for (int i = 0; i < L; ++i) {
        r.w[i] = (p[i] << 16) | (p[i + 1] >> 48);
    }
    r.negative = (a.negative != b.negative) && !r.is_zero();
    return r;
}

// a / d, for an integer d > 0, truncated.
template <int L>
constexpr fixed<L> divide(fixed<L> const& a, std::uint64_t d) noexcept {
    fixed<L> r;
    std::uint64_t remainder = 0;
    for (int i = 0; i < L; ++i) {
        auto const q = bigint::detail::divide({a.w[i], remainder}, d); // remainder < d
        r.w[i] = q.quotient;
        remainder = q.remainder;
    }
    r.negative = a.negative && !r.is_zero();
    return r;
}

// a / b, b ≠ 0, truncated: long division, one bit at a time (the accurate phase only).
template <int L>
constexpr fixed<L> divide(fixed<L> const& a, fixed<L> const& b) noexcept {
    // Q = floor(A · 2^F / B): the remainder runs over the bits of A followed by F zeros.
    constexpr int F = fixed<L>::fraction_bits;
    fixed<L> quotient;
    std::uint64_t r[L + 1]{}; // the remainder, on L + 1 words
    std::uint64_t d[L + 1]{};
    for (int i = 0; i < L; ++i) {
        d[i + 1] = b.w[i];
    }
    constexpr int total = 64 * L + F; // the bits of A, then F zeros
    for (int k = 0; k < total; ++k) {
        std::uint64_t const bit = k < 64 * L ? (a.w[k / 64] >> (63 - k % 64)) & 1u : 0u;
        for (int i = 0; i < L; ++i) {
            r[i] = (r[i] << 1) | (r[i + 1] >> 63);
        }
        r[L] = (r[L] << 1) | bit;
        bool at_least = true;
        for (int i = 0; i <= L; ++i) {
            if (r[i] != d[i]) {
                at_least = r[i] > d[i];
                break;
            }
        }
        if (at_least) {
            std::uint64_t borrow = 0;
            for (int i = L; i >= 0; --i) {
                r[i] = bigint::detail::subtract_borrow(r[i], d[i], borrow);
            }
            int const position = total - 1 - k; // the weight 2^position in Q
            if (position < 64 * L) {
                quotient.w[L - 1 - position / 64] |= std::uint64_t{1} << (position % 64);
            }
        }
    }
    quotient.negative = (a.negative != b.negative) && !quotient.is_zero();
    return quotient;
}

// a · 2^−s, s ≥ 0, truncated.
template <int L>
constexpr fixed<L> shift_right(fixed<L> const& a, int s) noexcept {
    fixed<L> r;
    int const word_shift = s / 64, bit_shift = s % 64;
    for (int i = L - 1; i >= 0; --i) {
        int const source = i - word_shift;
        if (source < 0) {
            continue;
        }
        std::uint64_t v = a.w[source] >> bit_shift;
        if (bit_shift != 0 && source > 0) {
            v |= a.w[source - 1] << (64 - bit_shift);
        }
        r.w[i] = v;
    }
    r.negative = a.negative && !r.is_zero();
    return r;
}

// a · 2^s, 0 ≤ s < 64, for |a · 2^s| < 2^15: exact.
template <int L>
constexpr fixed<L> shift_left(fixed<L> const& a, int s) noexcept {
    if (s == 0) {
        return a;
    }
    fixed<L> r;
    for (int i = 0; i < L; ++i) {
        r.w[i] = (a.w[i] << s) | (i + 1 < L ? a.w[i + 1] >> (64 - s) : 0u);
    }
    r.negative = a.negative;
    return r;
}

// n units of W (n · 2^−F): the step of the error bounds.
template <int L>
constexpr fixed<L> units(std::uint64_t n) noexcept {
    fixed<L> r;
    r.w[L - 1] = n;
    return r;
}

// The integer n, |n| < 2^15.
template <int L>
constexpr fixed<L> from_integer(std::int64_t n) noexcept {
    fixed<L> r;
    std::uint64_t const m = n < 0 ? 0u - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n);
    r.w[0] = m << 48;
    r.negative = n < 0;
    return r;
}

// A finite double x, |x| < 2^15, truncated to 2^−F.
template <int L>
constexpr fixed<L> from_double(double x) noexcept {
    fixed<L> r;
    std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
    int const biased = static_cast<int>((b >> 52) & 0x7ffu);
    std::uint64_t significand = b & ((std::uint64_t{1} << 52) - 1);
    int e = biased - 1075; // x = significand · 2^e
    if (biased == 0) {
        e = -1074;
    } else {
        significand |= std::uint64_t{1} << 52;
    }
    // W = significand · 2^(e + F): bit 0 of the significand goes to position e + F of W, counted
    // from its least significant bit.
    int const position = e + fixed<L>::fraction_bits;
    if (significand == 0 || position + 53 <= 0) {
        return r;
    }
    for (int bit = 0; bit < 53; ++bit) {
        if (((significand >> bit) & 1u) == 0) {
            continue;
        }
        int const p = position + bit;
        if (p < 0) {
            continue;
        }
        r.w[L - 1 - p / 64] |= std::uint64_t{1} << (p % 64);
    }
    r.negative = (b >> 63) != 0;
    return r;
}

// An approximation of a, |a| < 2^15, from its two leading words (for estimates only).
template <int L>
constexpr double approximate(fixed<L> const& a) noexcept {
    double const r = static_cast<double>(a.w[0]) * 0x1p-48 + static_cast<double>(a.w[1]) * 0x1p-112;
    return a.negative ? -r : r;
}

// The magnitude W · 2^(E − F) of a rounded to nearest in the format T (a tie upward, which the
// callers never meet), as the bit pattern of the number without its sign, or infinity.
template <binary_format T, int L>
constexpr bits_of<T> round_nearest(fixed<L> const& a, int E) noexcept {
    using U = bits_of<T>;
    constexpr int F = fixed<L>::fraction_bits;
    constexpr int p = precision<T>;
    constexpr int least = min_exponent<T>;
    constexpr int greatest = bias<T>;
    int length = 0; // the bit length of W
    for (int i = 0; i < L; ++i) {
        if (a.w[i] != 0) {
            length = 64 * (L - 1 - i) + std::bit_width(a.w[i]);
            break;
        }
    }
    if (length == 0) {
        return 0;
    }
    int const e = length - 1 + E - F; // floor(log2(value))
    int kept = p;
    if (e < least) {
        kept -= least - e;
    }
    int const shift = length - kept; // the bits dropped
    std::uint64_t n = 0;
    if (shift <= 0) {
        n = a.w[L - 1] << -shift; // W < 2^kept: exact
    } else {
        // floor(W · 2^−(shift − 1)): the bits kept and the rounding bit.
        fixed<L> const q = shift_right(a, shift - 1);
        n = (q.w[L - 1] + 1) >> 1;
    }
    // Subnormal: n counts units 2^(least − p + 1), and its pattern is n (n = 2^(p − 1), after a
    // carry, is the least normal number).
    if (e < least) {
        return static_cast<U>(n);
    }
    // Normal: n · 2^(e − p + 1), n in [2^(p − 1), 2^p].
    if (n == (std::uint64_t{1} << p)) { // a carry: the next binade
        return e + 1 > greatest ? infinity_bits<T> : static_cast<U>(static_cast<U>(e + 1 + greatest) << (p - 1));
    }
    if (e > greatest) {
        return infinity_bits<T>;
    }
    return static_cast<U>((static_cast<U>(e + greatest) << (p - 1)) | static_cast<U>(n - (std::uint64_t{1} << (p - 1))));
}

} // namespace lever::floating_point_arithmetic::detail

LEVER_FPA_PROTECTED_END
