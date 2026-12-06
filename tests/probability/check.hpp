// Checks of the laws over double against the reference vectors (tools/references/probability.py,
// mpmath and exact rationals: rank 1): each result must lie within the range of doubles that the
// published guarantee of the function accepts around the correct rounding, compared on bit patterns
// only; over a whole table at run time, and over a stride of it in constant evaluation, one case per
// constant evaluation.
#pragma once

#include "vectors.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>
#include <utility>

namespace lever::test::probability {

using probability_vectors::law_case;

constexpr double as_double(std::uint64_t word) { return std::bit_cast<double>(word); }
constexpr std::int64_t as_integer(std::uint64_t word) { return static_cast<std::int64_t>(word); }

// The order of the doubles on their patterns: −0 just below +0.
constexpr std::int64_t key_of(std::uint64_t pattern) {
    constexpr std::uint64_t sign = std::uint64_t{1} << 63;
    auto const modulus = static_cast<std::int64_t>(pattern & ~sign);
    return (pattern & sign) != 0 ? -modulus - 1 : modulus;
}

// y within the accepted range (an integer result as the double it is).
template <class T>
constexpr bool accepted(law_case const& c, T result) {
    double const y = static_cast<double>(result);
    if (y != y) {
        return false;
    }
    std::int64_t const k = key_of(std::bit_cast<std::uint64_t>(y));
    std::int64_t const r = key_of(c.rounded);
    return k >= r - c.below && k <= r + c.above;
}

template <class F>
constexpr bool holds(law_case const& c, F f) {
    return accepted(c, f(c));
}

// Every case at run time: the failures printed, and the count of correctly rounded results.
template <std::size_t n, class F>
int failures_of(char const* name, law_case const (&cases)[n], F f) {
    int count = 0;
    std::size_t rounded = 0;
    for (auto const& c : cases) {
        double const y = static_cast<double>(f(c));
        if (!accepted(c, y)) {
            std::fprintf(stderr, "%s(%#llx, %#llx, %#llx): %a, expected %a (%lld below, %lld above)\n", name,
                         static_cast<unsigned long long>(c.a), static_cast<unsigned long long>(c.b),
                         static_cast<unsigned long long>(c.x), y, as_double(c.rounded), static_cast<long long>(c.below),
                         static_cast<long long>(c.above));
            ++count;
        } else if (std::bit_cast<std::uint64_t>(y) == c.rounded) {
            ++rounded;
        }
    }
    std::printf("%-28s %4zu cases, %4zu correctly rounded, %d outside the guarantee\n", name, n, rounded, count);
    return count;
}

// Cases 0, stride, 2 stride… in constant evaluation, each a constant evaluation of its own.
inline constexpr std::size_t stride = 23;

template <auto const& cases, auto f, std::size_t... k>
constexpr bool stride_holds(std::index_sequence<k...>) {
    return (std::bool_constant<holds(cases[k * stride], f)>::value && ...);
}

template <std::size_t n>
constexpr auto strided(law_case const (&)[n]) {
    return std::make_index_sequence<(n + stride - 1) / stride>{};
}

} // namespace lever::test::probability
