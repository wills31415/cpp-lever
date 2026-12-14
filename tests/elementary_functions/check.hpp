// Checks of the elementary functions against the reference vectors (tools/references/elementary.py:
// mpmath, rank 1), bit for bit, any NaN matching a NaN: over a whole table at run time, and over a
// stride of it in constant evaluation, one case per constant evaluation (compilers bound the steps
// of one, and the accurate phase is long).
#pragma once

#include "../floating_point_arithmetic/bits.hpp"
#include "vectors.hpp"

#include <cstddef>
#include <cstdio>
#include <utility>

namespace lever::test {

using elementary_vectors::binary_case;
using elementary_vectors::unary_case;

template <class U, class F>
constexpr bool unary_holds(unary_case<U> const& c, F f) {
    return matches(f(from_bits(c.x)), c.result);
}

template <class U, class F>
constexpr bool binary_holds(binary_case<U> const& c, F f) {
    return matches(f(from_bits(c.first), from_bits(c.second)), c.result);
}

// Every case at run time; the failures are printed with their patterns.
template <class U, std::size_t n, class F>
int unary_failures(char const* name, unary_case<U> const (&cases)[n], F f) {
    int count = 0;
    for (auto const& c : cases) {
        if (!unary_holds(c, f)) {
            std::fprintf(stderr, "%s(%a): %a, expected %a\n", name, static_cast<double>(from_bits(c.x)),
                         static_cast<double>(f(from_bits(c.x))), static_cast<double>(from_bits(c.result)));
            ++count;
        }
    }
    return count;
}

template <class U, std::size_t n, class F>
int binary_failures(char const* name, binary_case<U> const (&cases)[n], F f) {
    int count = 0;
    for (auto const& c : cases) {
        if (!binary_holds(c, f)) {
            std::fprintf(stderr, "%s(%a, %a): %a, expected %a\n", name, static_cast<double>(from_bits(c.first)),
                         static_cast<double>(from_bits(c.second)),
                         static_cast<double>(f(from_bits(c.first), from_bits(c.second))),
                         static_cast<double>(from_bits(c.result)));
            ++count;
        }
    }
    return count;
}

// Cases 0, stride, 2 stride… in constant evaluation, each a constant evaluation of its own.
template <std::size_t stride, auto const& cases, auto f, std::size_t... k>
constexpr bool unary_stride(std::index_sequence<k...>) {
    return (std::bool_constant<unary_holds(cases[k * stride], f)>::value && ...);
}

template <std::size_t stride, auto const& cases, auto f, std::size_t... k>
constexpr bool binary_stride(std::index_sequence<k...>) {
    return (std::bool_constant<binary_holds(cases[k * stride], f)>::value && ...);
}

} // namespace lever::test
