// The correctly rounded sum of a sequence of floating-point numbers: the exact sum, rounded once in
// the requested direction, independent of the order of the terms (charter R2, R3). Kulisch's long
// accumulator (Neal's small superaccumulator); beyond 16384 terms of a sequence of known size,
// Neal's large superaccumulator, twice as fast, the same bits.
//
//   floating_point_arithmetic::sum({1e100, 1.0, -1e100});              // 1 (a naive floating-point sum gives 0)
//   floating_point_arithmetic::sum(v, floating_point_arithmetic::toward_negative);           // any range of float or of double
//
// Special values as IEEE 754: a NaN, or +∞ and −∞ together, give NaN; an infinity wins over every
// finite term; an empty sum is +0. An exactly zero sum is −0 toward −∞ unless every term is +0,
// and +0 in the other directions unless every term is −0. Wide contract; O(n) time, O(1) memory
// (a 48 KiB heap block for the large accumulator, hence not noexcept). Computed on bit patterns and
// integers: exact under any compiler option; it refuses to run in an environment that flushes
// subnormals to zero, as every function of floating_point_arithmetic (lever/notions/floating_point_arithmetic/environment.hpp).
#pragma once

#include <lever/notions/floating_point_arithmetic/accumulator.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>

#include <cstddef>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic {

namespace detail {

// From this number of terms of a sequence of known size, the large accumulator.
inline constexpr std::size_t large_sum = 16384;

// An lvalue of type R, in unevaluated operands only: std::declval without <utility>, which added
// 72 M instructions to the compile time of the domain (GCC 14, 381 M with it, 309 M without).
template <class R>
R& lvalue() noexcept;

// The element type of a range read by a range-based for loop through member begin() and end().
template <class R>
using term_of = std::remove_cvref_t<decltype(*lvalue<R>().begin())>;

template <class T, class D, class Terms>
constexpr T sum_of(Terms& terms, std::size_t size) {
    require_subnormals();
    long_accumulator s;
    bool finite_terms = true, all_positive_zero = true;
    auto const note = [&](T x) {
        finite_terms = finite_terms && is_finite(x);
        all_positive_zero = all_positive_zero && is_zero(x) && !sign_bit(x);
    };
    if (!std::is_constant_evaluated() && size >= large_sum) {
        struct owner {
            large_long_accumulator* accumulator;
            constexpr ~owner() { delete accumulator; }
        } const large{new large_long_accumulator};
        for (T const x : terms) {
            note(x);
            large.accumulator->add(static_cast<double>(x));
        }
        s = large.accumulator->merged();
    } else {
        for (T const x : terms) {
            note(x);
            s.add(static_cast<double>(x));
        }
    }
    T const r = s.template rounded<T>();
    if constexpr (std::is_same_v<D, to_nearest_t>) {
        return r;
    } else {
        if (!finite_terms) {
            return r;
        }
        if (!is_finite(r)) {
            return directed<D>(r, -sign(r));
        }
        s.add(-static_cast<double>(r));
        int const gap = s.sign();
        if (is_zero(r) && gap == 0) {
            // An exactly zero sum: −0 toward −∞ unless every term is +0; otherwise the rule of the
            // accumulator (−0 when every term is −0).
            if constexpr (std::is_same_v<D, toward_negative_t>) {
                return all_positive_zero ? T(0) : -T(0);
            } else {
                return r; // (an `else`: MSVC C4702 flags a return after a taken `if constexpr`)
            }
        }
        return directed<D>(r, gap);
    }
}

} // namespace detail

// The sum of a range of float or of double (anything with member begin() and end(): containers,
// spans, views), in direction D.
template <class R, rounding_direction D = to_nearest_t>
    requires requires(R& r) {
        r.begin();
        r.end();
    } && binary_format<detail::term_of<R>>
constexpr detail::term_of<R> sum(R&& terms, D = {}) {
    using T = detail::term_of<R>;
    if constexpr (requires { terms.size(); }) {
        return detail::sum_of<T, D>(terms, static_cast<std::size_t>(terms.size()));
    } else {
        return detail::sum_of<T, D>(terms, 0);
    }
}

// The sum of an array, a braced list included: floating_point_arithmetic::sum({a, b, c}).
template <binary_format T, std::size_t n, rounding_direction D = to_nearest_t>
constexpr T sum(T const (&terms)[n], D = {}) {
    return detail::sum_of<T, D>(terms, n);
}

} // namespace lever::floating_point_arithmetic

LEVER_FPA_PROTECTED_END
