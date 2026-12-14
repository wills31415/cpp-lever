// Representation of binary floating-point numbers (Muller et al., Handbook of Floating-Point
// Arithmetic, 2nd ed., 2018, chapter 2). A finite nonzero number of precision p is
// x = ±m · 2^(e − p + 1), m an integer of at most p bits, e its exponent.
//
//   floating_point_arithmetic::exponent(6.0);       // 2: 2² ≤ 6 < 2³
//   floating_point_arithmetic::ulp(1.0);            // 2⁻⁵²
//   floating_point_arithmetic::successor(1.0);      // 1 + 2⁻⁵²: the least double > 1
//   floating_point_arithmetic::predecessor(1.0);    // 1 − 2⁻⁵³
//
// Formats: float (binary32) and double (binary64) of IEEE 754; long double is excluded (its format
// depends on the platform). Every function here reads and writes the bit pattern: exact in constant
// evaluation and under any compiler option. Wide contracts, O(1); like every function of floating_point_arithmetic, they
// refuse to run in an environment that flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp).
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>

#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic {

// The binary formats of the library: binary32 (float) and binary64 (double).
template <class T>
concept binary_format = std::is_same_v<T, float> || std::is_same_v<T, double>;

// The functions of namespace detail do not check the environment: the public functions that call
// them have done it, once per call.
namespace detail {

template <class T>
using bits_of = std::conditional_t<std::is_same_v<T, double>, std::uint64_t, std::uint32_t>;

template <class T>
inline constexpr int precision = std::numeric_limits<T>::digits;               // 24, 53
template <class T>
inline constexpr int fraction_bits = precision<T> - 1;                         // 23, 52
template <class T>
inline constexpr int bias = std::numeric_limits<T>::max_exponent - 1;          // 127, 1023
template <class T>
inline constexpr int min_exponent = std::numeric_limits<T>::min_exponent - 1;  // −126, −1022

template <class T>
inline constexpr bits_of<T> sign_mask = bits_of<T>{1} << (sizeof(T) * 8 - 1);
template <class T>
inline constexpr bits_of<T> infinity_bits = std::bit_cast<bits_of<T>>(std::numeric_limits<T>::infinity());

template <class T>
constexpr bits_of<T> bits(T x) noexcept {
    return std::bit_cast<bits_of<T>>(x);
}

// |x| as a bit pattern: the order of these patterns is the order of the magnitudes.
template <class T>
constexpr bits_of<T> magnitude(T x) noexcept {
    return bits(x) & static_cast<bits_of<T>>(~sign_mask<T>);
}

template <class T>
constexpr bool sign_bit(T x) noexcept {
    return (bits(x) & sign_mask<T>) != 0;
}

template <class T>
constexpr bool is_zero(T x) noexcept {
    return magnitude(x) == 0;
}

template <class T>
constexpr bool is_nan(T x) noexcept {
    return magnitude(x) > infinity_bits<T>;
}

template <class T>
constexpr bool is_finite(T x) noexcept {
    return magnitude(x) < infinity_bits<T>;
}

// −1, 0 or 1 by the sign of a non-NaN x.
template <class T>
constexpr int sign(T x) noexcept {
    return is_zero(x) ? 0 : sign_bit(x) ? -1 : 1;
}

// 2^k exactly, k in [emin − p + 1, emax] (subnormals included).
template <class T>
constexpr T two_to(int k) noexcept {
    using U = bits_of<T>;
    if (k >= min_exponent<T>) {
        return std::bit_cast<T>(static_cast<U>(static_cast<U>(k + bias<T>) << fraction_bits<T>));
    }
    return std::bit_cast<T>(static_cast<U>(U{1} << (k - min_exponent<T> + fraction_bits<T>)));
}

template <class T>
constexpr int exponent_of(T x) noexcept {
    using U = bits_of<T>;
    U const m = magnitude(x);
    if (m >= infinity_bits<T>) {
        return std::numeric_limits<int>::max();
    }
    if (m == 0) {
        return std::numeric_limits<int>::min();
    }
    int const biased = static_cast<int>(m >> fraction_bits<T>);
    if (biased == 0) { // subnormal: x = m · 2^(emin − p + 1)
        return std::bit_width(m) - 1 + min_exponent<T> - fraction_bits<T>;
    }
    return biased - bias<T>;
}

template <class T>
constexpr T ulp_of(T x) noexcept {
    if (is_nan(x)) {
        return x;
    }
    if (!is_finite(x)) {
        return std::numeric_limits<T>::infinity();
    }
    int const e = is_zero(x) ? min_exponent<T> : exponent_of(x);
    return two_to<T>((e < min_exponent<T> ? min_exponent<T> : e) - fraction_bits<T>);
}

template <class T>
constexpr T next_up(T x) noexcept {
    using U = bits_of<T>;
    U const b = bits(x);
    if (is_nan(x) || b == infinity_bits<T>) {
        return x;
    }
    if (is_zero(x)) {
        return std::numeric_limits<T>::denorm_min();
    }
    return std::bit_cast<T>(static_cast<U>(sign_bit(x) ? b - 1 : b + 1));
}

template <class T>
constexpr T next_down(T x) noexcept {
    return -next_up(-x);
}

} // namespace detail

// The exponent e of x: 2^e ≤ |x| < 2^(e+1), subnormals included (as logb). Outside the domain:
// INT_MIN for ±0, INT_MAX for ±∞ and NaN.
template <binary_format T>
constexpr int exponent(T x) noexcept {
    detail::require_subnormals();
    return detail::exponent_of(x);
}

// Unit in the last place (Goldberg's definition): ulp(x) = 2^(max(e, emin) − p + 1) for x finite
// of exponent e; ulp(±0) = the least subnormal; ulp(±∞) = +∞; NaN gives NaN.
template <binary_format T>
constexpr T ulp(T x) noexcept {
    detail::require_subnormals();
    return detail::ulp_of(x);
}

// The least floating-point number greater than x (nextUp of IEEE 754): successor(±0) is the least
// subnormal, successor(largest finite) = +∞, successor(+∞) = +∞, successor(−∞) = −(largest
// finite); NaN gives NaN.
template <binary_format T>
constexpr T successor(T x) noexcept {
    detail::require_subnormals();
    return detail::next_up(x);
}

// The greatest floating-point number less than x (nextDown): −successor(−x).
template <binary_format T>
constexpr T predecessor(T x) noexcept {
    detail::require_subnormals();
    return detail::next_down(x);
}

} // namespace lever::floating_point_arithmetic

LEVER_FPA_PROTECTED_END
