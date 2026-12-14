// Error-free transformations: the rounded result of an operation and its error, both floating-point
// numbers, whose sum is exactly the mathematical result (Muller et al., Handbook of
// Floating-Point Arithmetic, 2nd ed., 2018, §4.3 and §4.4).
//
//   auto [s, e] = floating_point_arithmetic::two_sum(a, b);       // a + b = s + e exactly (Knuth)
//   auto [p, f] = floating_point_arithmetic::two_product(a, b);   // a × b = p + f exactly
//   floating_point_arithmetic::unfused_mul(a, b);                 // the rounded product, never fused into an fma
//
// Each is O(1) and constexpr. two_sum, fast_two_sum and two_product refuse to run in an
// environment that flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp): their exactness needs
// gradual underflow.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>

#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic {

// A rounded result and its error: rounded + error is the exact value.
template <binary_format T>
struct rounded_with_error {
    T rounded;
    T error;
};

namespace detail {

// two_sum without the check of the environment.
template <class T>
constexpr rounded_with_error<T> exact_sum(T a, T b) noexcept {
    T const s = a + b;
    T const b_virtual = s - a;
    T const a_virtual = s - b_virtual;
    return {s, (a - a_virtual) + (b - b_virtual)};
}

// Dekker's condition: |a| ≥ |b|, or a = 0; a NaN operand is let through (the result is NaN).
template <class T>
constexpr bool fast_two_sum_applies(T a, T b) noexcept {
    return is_zero(a) || is_nan(a) || is_nan(b) || magnitude(a) >= magnitude(b);
}

// The least sum of the exponents of two factors for which the error of their product is a
// floating-point number. No bit of a · b lies below the least subnormal when the sum is at least
// emin + p − 1 (−970, −103); the old code's bounds, kept, leave a margin (−969 for binary64, −101
// for binary32).
template <class T>
inline constexpr int least_product_exponent = std::is_same_v<T, double> ? -969 : -101;

// a · b = p + e has a floating-point solution e: the product is finite and, unless a factor is
// zero, no bit of it lies below the least subnormal.
template <class T>
constexpr bool two_product_applies(T a, T b) noexcept {
    if (!is_finite(a) || !is_finite(b)) {
        return false;
    }
    if (is_zero(a) || is_zero(b)) {
        return true;
    }
    return exponent_of(a) + exponent_of(b) >= least_product_exponent<T> && is_finite(unfused_mul(a, b));
}

// Veltkamp's splitting: x = high + low exactly, high on 26 significant bits and low on 27, so that
// the products of two halves are exact. For |x| < 2^995 (x · (2^27 + 1) must not overflow).
struct halves {
    double high, low;
};

constexpr halves split(double x) noexcept {
    double const t = unfused_mul(x, 0x1.0000002p27); // 2^27 + 1
    double const high = t - (t - x);
    return {high, x - high};
}

// a · b = product + error exactly, for factors below 2^995 and exponents of sum ≥ −969 (no partial
// product below the least subnormal). With a hardware fma, the error is fma(a, b, −product): two
// operations; otherwise, and in constant evaluation, Dekker's product: 17 operations. The error of
// a product is unique, so both give the same bits.
constexpr rounded_with_error<double> dekker_product(double a, double b) noexcept {
    double const product = unfused_mul(a, b);
#if LEVER_FPA_HARDWARE_FMA
    if (!std::is_constant_evaluated()) {
        return {product, __builtin_fma(a, b, -product)};
    }
#endif
    auto const [a_high, a_low] = split(a);
    auto const [b_high, b_low] = split(b);
    double const error = (((unfused_mul(a_high, b_high) - product) + unfused_mul(a_high, b_low)) +
                          unfused_mul(a_low, b_high)) +
                         unfused_mul(a_low, b_low);
    return {product, error};
}

// two_product without the check of the environment, for a and b that satisfy its precondition.
template <class T>
constexpr rounded_with_error<T> exact_product(T a, T b) noexcept {
    if constexpr (std::is_same_v<T, float>) {
        // The exact product of two binary32 fits in a binary64 (48 bits), and so does the error.
        double const exact = static_cast<double>(a) * static_cast<double>(b);
        float const p = static_cast<float>(exact);
        return {p, static_cast<float>(exact - static_cast<double>(p))};
    } else {
        if (is_zero(a) || is_zero(b)) {
            return {a * b, 0.0}; // exact; Veltkamp's splitting of the other factor could overflow
        }
        constexpr double big = 0x1p995, down = 0x1p-64, up = 0x1p64;
        if (!(a < big && a > -big) || !(b < big && b > -big) || exponent_of(a) + exponent_of(b) > 1000) {
            auto const [p, e] = exponent_of(a) >= exponent_of(b) ? dekker_product(a * down, b) : dekker_product(a, b * down);
            return {p * up, e * up};
        }
        return dekker_product(a, b);
    }
}

} // namespace detail

// a + b = rounded + error exactly, with rounded = a + b rounded to nearest (Knuth, six operations,
// for any order of a and b). Wide contract: when a + b overflows or an operand is ±∞ or NaN,
// rounded is the IEEE 754 sum and error is NaN.
template <binary_format T>
constexpr rounded_with_error<T> two_sum(T a, T b) noexcept {
    detail::require_subnormals();
    return detail::exact_sum(a, b);
}

// The same in three operations (Dekker), when |a| ≥ |b| or a = 0 (narrow contract). Non-finite
// results as two_sum.
template <binary_format T>
constexpr rounded_with_error<T> fast_two_sum(T a, T b) {
    detail::require_subnormals();
    LEVER_PRE(detail::fast_two_sum_applies(a, b));
    T const s = a + b;
    return {s, (a - s) + b};
}

// The product rounded exactly once: never fused into a fused multiply-add, whatever the options,
// for an algorithm that relies on the rounded value (Veltkamp's splitting, the product of an
// error-free transformation, exact identities such as a·a − b·b for a = b). It claims nothing
// else, and does not check the environment.
template <binary_format T>
constexpr T unfused_mul(T a, T b) noexcept {
    return detail::unfused_mul(a, b);
}

// a × b = rounded + error exactly, with rounded = a × b rounded to nearest. Narrow contract: the
// product is finite and, unless a factor is zero, exponent(a) + exponent(b) ≥ −969 (binary64) or
// −101 (binary32), so that the error is a floating-point number. Binary32 goes through the exact
// product in binary64; binary64 through the hardware fma where there is one, through Dekker's
// product otherwise, a factor beyond 2^995 (too large for Veltkamp's splitting) or a product near
// the largest finite value being first scaled by 2^−64, exactly: the same bits in every case.
template <binary_format T>
constexpr rounded_with_error<T> two_product(T a, T b) {
    detail::require_subnormals();
    LEVER_PRE(detail::two_product_applies(a, b));
    return detail::exact_product(a, b);
}

} // namespace lever::floating_point_arithmetic

LEVER_FPA_PROTECTED_END
