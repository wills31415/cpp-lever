// Checks of the special functions against the reference vectors (tools/references/special.py:
// mpmath, rank 1): each result must lie within the range of floating-point numbers that the published
// bound of the function accepts around the correct rounding, compared on bit patterns only (any NaN
// matching a NaN); over a whole table at run time, and over a stride of it in constant evaluation,
// one case per constant evaluation.
#pragma once

#include "../fpa/bits.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>

namespace lever::test {

using special_vectors::bounded_case;

// The order of the values on the patterns: −0 just below +0, a negative value below every positive one.
template <class U>
constexpr std::int64_t key_of(U pattern) {
    constexpr U sign = static_cast<U>(U{1} << (sizeof(U) * 8 - 1));
    auto const modulus = static_cast<std::int64_t>(pattern & static_cast<U>(~sign));
    return (pattern & sign) != 0 ? -modulus - 1 : modulus;
}

// y within the accepted range of the case (a NaN for a NaN).
template <class U, class T>
constexpr bool accepted(bounded_case<U> const& c, T y) {
    bool const nan_expected = lever::fpa::detail::is_nan(from_bits(c.rounded));
    if (nan_expected || lever::fpa::detail::is_nan(y)) {
        return nan_expected && lever::fpa::detail::is_nan(y);
    }
    std::int64_t const k = key_of(std::bit_cast<U>(y));
    std::int64_t const r = key_of(c.rounded);
    return k >= r - c.below && k <= r + c.above;
}

template <class U, class F>
constexpr bool holds(bounded_case<U> const& c, F f) {
    return accepted(c, f(from_bits(c.x)));
}

// Every case at run time: the failures are printed with their patterns, and the count of results
// that are the correct rounding is reported (the others are within the bound).
template <class U, std::size_t n, class F>
int failures_of(char const* name, bounded_case<U> const (&cases)[n], F f) {
    int count = 0;
    std::size_t rounded = 0;
    for (auto const& c : cases) {
        auto const y = f(from_bits(c.x));
        if (!accepted(c, y)) {
            std::fprintf(stderr, "%s(%a): %a, expected %a (%lld below, %lld above)\n", name,
                         static_cast<double>(from_bits(c.x)), static_cast<double>(y),
                         static_cast<double>(from_bits(c.rounded)), static_cast<long long>(c.below),
                         static_cast<long long>(c.above));
            ++count;
        } else if (matches(y, c.rounded)) {
            ++rounded;
        }
    }
    std::printf("%-8s binary%zu: %zu cases, %zu correctly rounded, %d outside the bound\n", name, sizeof(U) * 8, n,
                rounded, count);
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
