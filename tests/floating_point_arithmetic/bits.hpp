// Bit patterns for the floating_point_arithmetic tests: the vectors hold patterns, the checks compare patterns (any NaN
// matching a NaN), so that no floating-point operation of the test itself is involved.
#pragma once

#include <lever/notions/floating_point_arithmetic/representation.hpp>

#include <bit>
#include <cstdint>
#include <type_traits>

namespace lever::test {

template <class U>
using float_of = std::conditional_t<std::is_same_v<U, std::uint64_t>, double, float>;

template <class U>
constexpr float_of<U> from_bits(U bits) {
    return std::bit_cast<float_of<U>>(bits);
}

// x has the pattern expected, or both are NaN.
template <class T, class U>
constexpr bool matches(T x, U expected) {
    static_assert(sizeof(T) == sizeof(U));
    if (lever::floating_point_arithmetic::detail::is_nan(x)) {
        return lever::floating_point_arithmetic::detail::is_nan(from_bits(expected));
    }
    return std::bit_cast<U>(x) == expected;
}

// The same value, bit for bit (both NaN counts as the same).
template <class T>
constexpr bool same(T a, T b) {
    return matches(a, std::bit_cast<lever::floating_point_arithmetic::detail::bits_of<T>>(b));
}

} // namespace lever::test
