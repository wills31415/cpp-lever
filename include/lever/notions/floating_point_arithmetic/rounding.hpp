// Directed rounding of IEEE 754 without touching the processor's rounding mode (charter §4.8: no
// global state changed): the operation is computed to nearest, the sign of its exact error (an
// error-free transformation, or a long accumulator near the subnormals) tells on which side the
// result fell, and the neighbouring floating-point number is taken when needed. The result is the
// one IEEE 754 prescribes in the requested direction: unique, the same bits everywhere, and
// available in constant evaluation.
//
//   floating_point_arithmetic::add(a, b, floating_point_arithmetic::toward_positive);        // a + b rounded toward +∞
//   floating_point_arithmetic::multiply(a, b, floating_point_arithmetic::toward_negative);   // a × b rounded toward −∞
//   floating_point_arithmetic::sqrt(x, floating_point_arithmetic::toward_zero);
//   floating_point_arithmetic::round<float>(x, floating_point_arithmetic::toward_positive);  // a double rounded toward +∞ in float
//
// Directions: to_nearest (ties to even, the default), toward_zero, toward_positive,
// toward_negative. Special values as IEEE 754: an exact result, infinite or NaN, is the same in
// every direction; an overflow rounded toward zero gives the largest finite value; an exactly zero
// sum of terms of opposite signs is −0 toward −∞ and +0 otherwise. Wide contracts, O(1); they
// refuse to run in an environment that flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp).
#pragma once

#include <lever/notions/floating_point_arithmetic/accumulator.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/error_free.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>

#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

#if defined(_MSC_VER) && !defined(__clang__)
#    include <cmath> // std::sqrt: MSVC has no __builtin_sqrt
#endif

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic {

struct to_nearest_t {};
struct toward_zero_t {};
struct toward_positive_t {};
struct toward_negative_t {};
inline constexpr to_nearest_t to_nearest{};
inline constexpr toward_zero_t toward_zero{};
inline constexpr toward_positive_t toward_positive{};
inline constexpr toward_negative_t toward_negative{};

template <class D>
concept rounding_direction = std::is_same_v<D, to_nearest_t> || std::is_same_v<D, toward_zero_t> ||
                             std::is_same_v<D, toward_positive_t> || std::is_same_v<D, toward_negative_t>;

namespace detail {

// The result in direction D, from r, the result rounded to nearest, and the sign of
// (exact value − r). An infinite r that comes from an overflow has a gap of the opposite sign.
template <class D, class T>
constexpr T directed(T r, int gap) noexcept {
    if constexpr (std::is_same_v<D, toward_positive_t>) {
        return gap > 0 ? next_up(r) : r;
    } else if constexpr (std::is_same_v<D, toward_negative_t>) {
        return gap < 0 ? next_down(r) : r;
    } else if constexpr (std::is_same_v<D, toward_zero_t>) {
        return sign(r) > 0 && gap < 0 ? next_down(r) : sign(r) < 0 && gap > 0 ? next_up(r) : r;
    } else {
        return r;
    }
}

// The gap of r, a finite a × b rounded to nearest, to the exact a × b.
constexpr int product_gap(double a, double b, double r) noexcept {
    if (!is_zero(r) && exponent_of(a) + exponent_of(b) >= least_product_exponent<double>) {
        return sign(exact_product(a, b).error);
    }
    long_accumulator s;
    s.add_product(a, b);
    s.add(-r);
    return s.sign();
}

// The gap of q to n / d: the sign of n − q·d, times that of d.
constexpr int quotient_gap(double n, double d, double q) noexcept {
    if (!is_zero(q) && exponent_of(q) + exponent_of(d) >= least_product_exponent<double> && is_finite(unfused_mul(q, d))) {
        auto const [p, e] = exact_product(q, d);
        return sign((n - p) - e) * sign(d); // n − p exact (Sterbenz)
    }
    long_accumulator s;
    s.add(n);
    s.add_product(-q, d);
    return s.sign() * sign(d);
}

// The square root of x > 0 finite, correctly rounded, in integer arithmetic: for constant
// evaluation, where the hardware instruction is not available. The same result, since correct
// rounding is unique.
constexpr double sqrt_by_integers(double x) noexcept {
    std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
    int biased = static_cast<int>(b >> 52);
    std::uint64_t significand = b & 0x000f'ffff'ffff'ffffu;
    if (biased == 0) { // subnormal: normalize
        int const shift = std::countl_zero(significand) - 11;
        significand <<= shift;
        biased = 1 - shift;
    }
    significand |= 0x0010'0000'0000'0000u;
    int e = biased - 1075; // x = m · 2^e, m on 53 bits
    std::uint64_t m = significand;
    if ((e & 1) != 0) { // make the exponent even
        m <<= 1;
        --e;
    }
    // n = m · 2^54 lies in [2^106, 2^108): its integer square root R has 54 bits, one more than the
    // result, for the rounding. Digit by digit, two bits of n at a time: those of m above bit 54,
    // zeros below; the remainder stays below 2^56, so 64-bit words suffice.
    std::uint64_t root = 0, rest = 0;
    for (int i = 106; i >= 0; i -= 2) {
        std::uint64_t const pair = i >= 54 ? (m >> (i - 54)) & 3u : 0u;
        rest = (rest << 2) | pair;
        std::uint64_t const trial = (root << 2) | 1u;
        root <<= 1;
        if (rest >= trial) {
            rest -= trial;
            root |= 1u;
        }
    }
    // Rounded to nearest on the extra bit; a tie is impossible: the square root of a binary64 is
    // never halfway between two binary64.
    std::uint64_t result = (root >> 1) + (root & 1u);
    int result_exponent = (e - 54) / 2 + 1; // √(n · 2^(e − 54)) = R · 2^((e − 54) / 2)
    if ((result >> 53) != 0) {
        result >>= 1;
        ++result_exponent;
    }
    return static_cast<double>(result) * two_to<double>(result_exponent);
}

// The square root correctly rounded to nearest (IEEE 754), available in constant evaluation.
constexpr double sqrt(double x) noexcept {
    if (!std::is_constant_evaluated()) {
#if defined(_MSC_VER) && !defined(__clang__)
        return std::sqrt(x);
#else
        return __builtin_sqrt(x);
#endif
    }
    if (is_nan(x) || is_zero(x) || x == std::numeric_limits<double>::infinity()) {
        return x; // √(±0) = ±0
    }
    if (sign_bit(x)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return sqrt_by_integers(x);
}

} // namespace detail

// a + b in direction D.
template <binary_format T, rounding_direction D = to_nearest_t>
constexpr T add(T a, T b, D = {}) noexcept {
    detail::require_subnormals();
    T const r = a + b;
    if constexpr (std::is_same_v<D, to_nearest_t>) {
        return r;
    } else {
        using namespace detail;
        if (!is_finite(a) || !is_finite(b)) {
            return r;
        }
        if (!is_finite(r)) {
            return directed<D>(r, -sign(r));
        }
        int const gap = sign(exact_sum(a, b).error);
        if (is_zero(r) && gap == 0) {
            // An exactly zero sum: −0 toward −∞, except (+0) + (+0); −0 everywhere for (−0) + (−0).
            if constexpr (std::is_same_v<D, toward_negative_t>) {
                return is_zero(a) && is_zero(b) && !sign_bit(a) && !sign_bit(b) ? T(0) : -T(0);
            } else {
                return r; // (an `else`: MSVC C4702 flags a return after a taken `if constexpr`)
            }
        }
        return directed<D>(r, gap);
    }
}

// a − b in direction D: a + (−b), the negation being exact.
template <binary_format T, rounding_direction D = to_nearest_t>
constexpr T subtract(T a, T b, D direction = {}) noexcept {
    return add(a, -b, direction);
}

// a × b in direction D.
template <binary_format T, rounding_direction D = to_nearest_t>
constexpr T multiply(T a, T b, D = {}) noexcept {
    detail::require_subnormals();
    T const r = detail::unfused_mul(a, b);
    if constexpr (std::is_same_v<D, to_nearest_t>) {
        return r;
    } else {
        using namespace detail;
        if (!is_finite(a) || !is_finite(b) || is_zero(a) || is_zero(b)) {
            return r; // exact: zero, infinity or NaN
        }
        if (!is_finite(r)) {
            return directed<D>(r, -sign(r));
        }
        if constexpr (std::is_same_v<T, float>) {
            double const exact = static_cast<double>(a) * static_cast<double>(b); // exact
            return directed<D>(r, sign(exact - static_cast<double>(r)));
        } else {
            return directed<D>(r, product_gap(a, b, r));
        }
    }
}

// a / b in direction D.
template <binary_format T, rounding_direction D = to_nearest_t>
constexpr T divide(T a, T b, D = {}) noexcept {
    detail::require_subnormals();
    T const r = a / b;
    if constexpr (std::is_same_v<D, to_nearest_t>) {
        return r;
    } else {
        using namespace detail;
        if (!is_finite(a) || !is_finite(b) || is_zero(a) || is_zero(b)) {
            return r;
        }
        if (!is_finite(r)) {
            return directed<D>(r, -sign(r));
        }
        if constexpr (std::is_same_v<T, float>) {
            double const back = static_cast<double>(r) * static_cast<double>(b); // exact
            return directed<D>(r, sign(static_cast<double>(a) - back) * sign(b));
        } else {
            return directed<D>(r, quotient_gap(a, b, r));
        }
    }
}

// √x in direction D (√(−0) = −0, and NaN for x < 0, as IEEE 754).
template <binary_format T, rounding_direction D = to_nearest_t>
constexpr T sqrt(T x, D = {}) noexcept {
    detail::require_subnormals();
    // In binary32, the square root in binary64 then rounded is the correctly rounded square root:
    // double rounding is harmless for the square root (53 ≥ 2 × 24 + 2, Figueroa, 1995).
    T const r = static_cast<T>(detail::sqrt(static_cast<double>(x)));
    if constexpr (std::is_same_v<D, to_nearest_t>) {
        return r;
    } else {
        using namespace detail;
        if (!is_finite(x) || sign(x) <= 0) {
            return r;
        }
        if constexpr (std::is_same_v<T, float>) {
            double const square = static_cast<double>(r) * static_cast<double>(r); // exact
            return directed<D>(r, sign(static_cast<double>(x) - square));
        } else {
            // The gap of r to √x: the sign of x − r².
            if (2 * exponent_of(r) >= least_product_exponent<double> && is_finite(detail::unfused_mul(r, r))) {
                auto const [p, e] = exact_product(r, r);
                return directed<D>(r, sign((x - p) - e)); // x − p exact (Sterbenz)
            }
            long_accumulator s;
            s.add(x);
            s.add_product(-r, r);
            return directed<D>(r, s.sign());
        }
    }
}

// x rounded to the format T in direction D (a double to float; to a format at least as precise,
// the conversion is exact).
template <binary_format T, binary_format S, rounding_direction D = to_nearest_t>
constexpr T round(S x, D = {}) noexcept {
    detail::require_subnormals();
    T const r = static_cast<T>(x);
    if constexpr (std::is_same_v<D, to_nearest_t> || std::numeric_limits<T>::digits >= std::numeric_limits<S>::digits) {
        return r;
    } else {
        using namespace detail;
        if (!is_finite(x)) {
            return r;
        }
        if (!is_finite(r)) {
            return directed<D>(r, -sign(r));
        }
        return directed<D>(r, sign(x - static_cast<S>(r))); // exact (Sterbenz), or x when r = 0
    }
}

} // namespace lever::floating_point_arithmetic

LEVER_FPA_PROTECTED_END
