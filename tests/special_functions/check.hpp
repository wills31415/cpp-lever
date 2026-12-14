// Checks of the special functions against the reference vectors (tools/references/special.py:
// mpmath, rank 1): each result must lie within the range of floating-point numbers that the published
// bound of the function accepts around the correct rounding, compared on bit patterns only (any NaN
// matching a NaN); over a whole table at run time, and over a stride of it in constant evaluation,
// one case per constant evaluation. A case holds one argument (x), two (a, x) or three (a, b, x):
// tests/special_functions/vectors.hpp and tests/special_functions/parametric_vectors.hpp, included by each test.
#pragma once

#include "../floating_point_arithmetic/bits.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>

namespace lever::test {

// The order of the values on the patterns: −0 just below +0, a negative value below every positive one.
template <class U>
constexpr std::int64_t key_of(U pattern) {
    constexpr U sign = static_cast<U>(U{1} << (sizeof(U) * 8 - 1));
    auto const modulus = static_cast<std::int64_t>(pattern & static_cast<U>(~sign));
    return (pattern & sign) != 0 ? -modulus - 1 : modulus;
}

// y within the accepted range of the case (a NaN for a NaN).
template <class C, class T>
constexpr bool accepted(C const& c, T y) {
    using U = decltype(c.rounded);
    bool const nan_expected = lever::floating_point_arithmetic::detail::is_nan(from_bits(c.rounded));
    if (nan_expected || lever::floating_point_arithmetic::detail::is_nan(y)) {
        return nan_expected && lever::floating_point_arithmetic::detail::is_nan(y);
    }
    std::int64_t const k = key_of(std::bit_cast<U>(y));
    std::int64_t const r = key_of(c.rounded);
    return k >= r - c.below && k <= r + c.above;
}

// f at the arguments of the case.
template <class C, class F>
constexpr auto apply(C const& c, F f) {
    if constexpr (requires { c.b; }) {
        return f(from_bits(c.a), from_bits(c.b), from_bits(c.x), lever::approximate);
    } else if constexpr (requires { c.a; }) {
        return f(from_bits(c.a), from_bits(c.x), lever::approximate);
    } else {
        return f(from_bits(c.x), lever::approximate);
    }
}

template <class C, class F>
constexpr bool holds(C const& c, F f) {
    return accepted(c, apply(c, f));
}

template <class C>
void print_arguments(C const& c) {
    if constexpr (requires { c.a; }) {
        std::fprintf(stderr, "%a, ", static_cast<double>(from_bits(c.a)));
    }
    if constexpr (requires { c.b; }) {
        std::fprintf(stderr, "%a, ", static_cast<double>(from_bits(c.b)));
    }
    std::fprintf(stderr, "%a", static_cast<double>(from_bits(c.x)));
}

// Every case at run time: the failures are printed with their patterns, and the count of results
// that are the correct rounding is reported (the others are within the bound).
template <class C, std::size_t n, class F>
int failures_of(char const* name, C const (&cases)[n], F f) {
    int count = 0;
    std::size_t rounded = 0;
    for (auto const& c : cases) {
        auto const y = apply(c, f);
        if (!accepted(c, y)) {
            std::fprintf(stderr, "%s(", name);
            print_arguments(c);
            std::fprintf(stderr, "): %a, expected %a (%lld below, %lld above)\n", static_cast<double>(y),
                         static_cast<double>(from_bits(c.rounded)), static_cast<long long>(c.below),
                         static_cast<long long>(c.above));
            ++count;
        } else if (matches(y, c.rounded)) {
            ++rounded;
        }
    }
    std::printf("%-10s binary%zu: %zu cases, %zu correctly rounded, %d outside the bound\n", name,
                sizeof(C::rounded) * 8, n, rounded, count);
    return count;
}

// Cases 0, stride, 2 stride… in constant evaluation, each a constant evaluation of its own.
template <std::size_t stride, auto const& cases, auto f, std::size_t... k>
constexpr bool stride_holds(std::index_sequence<k...>) {
    return (std::bool_constant<holds(cases[k * stride], f)>::value && ...);
}

// Every 23rd case (a prime: the stride meets every kind of point of the generator).
inline constexpr std::size_t special_stride = 23;
template <class T, std::size_t n>
constexpr auto strided(T const (&)[n]) {
    return std::make_index_sequence<(n + special_stride - 1) / special_stride>{};
}

} // namespace lever::test
