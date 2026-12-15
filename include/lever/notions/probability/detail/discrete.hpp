// What the laws on ℤ share: the probability of an interval of ℤ from the distribution function (the
// measure view of an exact law), and the exact draw by inversion of an exact distribution function
// (design/decisions.md S23). No public guarantee of their own.
#pragma once

#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::probability::detail {
namespace bigint = big_integers;

// P(A) for an interval A of ℤ, given the distribution function F of a law whose support lies in the
// representable integers: F(b) − F(a − 1) for A = [a, b], 1 − F(a − 1) and F(b) for the unbounded
// sides. In its normal form, a nonempty interval of ℤ excludes a bound only when no integer of the
// type lies beyond it (]max, +∞[, ]−∞, min[): no integer of the support, probability 0.
template <class P, class I, class Cdf>
constexpr measure_theory::extended_nonnegative<P> interval_probability(sets::interval<I> const& set, Cdf const& cdf) {
    if (set.is_empty() || (set.bounded_below() && set.lower_is_open()) || (set.bounded_above() && set.upper_is_open())) {
        return {};
    }
    // (if, not ?: between values of P: MSVC's debug runtime refuses it in constant evaluation, C2131.)
    P upper(1);
    if (set.bounded_above()) {
        upper = cdf(set.upper());
    }
    if (!set.bounded_below()) {
        return measure_theory::extended_nonnegative<P>(upper);
    }
    I const a = set.lower();
    if (a == sets::detail::smallest<I>()) { // F(min − 1) = 0: no integer of the type below min
        return measure_theory::extended_nonnegative<P>(upper);
    }
    return measure_theory::extended_nonnegative<P>(P(upper - cdf(static_cast<I>(a - 1))));
}

// A real number U of [0, 1) read lazily from a generator: its binary digits are the words of
// random_bits(g), the first word first, of which `count` are read: U ∈ [A, A + 1) · 2^(−64 count).
template <class G>
class lazy_uniform {
public:
    constexpr explicit lazy_uniform(G& g) : g_(g) {}

    // U < a/b, a ≥ 0, b > 0: decided once U's interval lies on one side, refined otherwise; U = a/b
    // has probability 0, so the comparison ends almost surely (at once, with one word, when b is a
    // power of two below 2^64). Consumption: the words needed, kept for the next comparisons.
    constexpr bool below(bigint::natural const& a, bigint::natural const& b) {
        if (count_ == 0) {
            refine();
        }
        for (;;) {
            bigint::natural const scaled_a = a << static_cast<std::size_t>(64 * count_);
            bigint::natural const low = numerator_ * b;
            if (low >= scaled_a) {
                return false; // U ≥ A 2^(−64 count) ≥ a/b
            }
            if (low + b <= scaled_a) {
                return true; // U < (A + 1) 2^(−64 count) ≤ a/b
            }
            refine();
        }
    }

private:
    constexpr void refine() {
        numerator_ = (numerator_ << 64) + bigint::natural(random::random_bits(g_));
        ++count_;
    }

    G& g_;
    bigint::natural numerator_{};
    int count_ = 0;
};

// The exact draw of a law on ℤ by inversion: the least k ≥ first with U < F(k), F given through
// next_cdf(), which returns F(first), F(first + 1), … in turn as exact rationals with nonnegative
// numerators (lever::rational: numerator() and denominator() of lever::integer). The value is drawn
// from the law exactly when U is uniform; it terminates almost surely. Consumption: the words of U
// that the comparisons need (one, for most laws and most draws).
template <class I, class NextCdf, class G>
constexpr I invert(I first, NextCdf next_cdf, G& g) {
    lazy_uniform<G> u(g);
    for (I k = first;; ++k) {
        auto const f = next_cdf();
        if (u.below(f.numerator().magnitude(), f.denominator().magnitude())) {
            return k;
        }
    }
}

// The exact draw of a probability measure μ on ℤ by inversion, when it has no algorithm of its own
// (a construction of measures, S86): the least k with U < F(k), F(k) = μ(]−∞, k]) an exact rational,
// found by an exponential search from 0 outwards, then by bisection. The value is drawn from μ exactly
// when U is uniform; O(log |k|) masses of μ.
template <class I, class M, class G>
constexpr I invert_measure(M const& mu, G& g) {
    lazy_uniform<G> u(g);
    auto const under = [&](I k) { // U < F(k)
        auto const f = mu(sets::interval<I>(-sets::infinity, k)).value();
        return u.below(f.numerator().magnitude(), f.denominator().magnitude());
    };
    I const least = sets::detail::smallest<I>(), most = sets::detail::largest<I>();
    I low = 0, high = 0; // !(U < F(low)), U < F(high), low < high
    if (under(0)) {
        I step = 1;
        for (;;) { // downwards from 0
            I const next = high < static_cast<I>(least + step) ? least : static_cast<I>(high - step); // no overflow
            if (!under(next)) {
                low = next;
                break;
            }
            if (next == least) {
                return least;
            }
            high = next;
            step = step > (most >> 1) ? most : static_cast<I>(2 * step);
        }
    } else {
        I step = 1;
        for (;;) { // upwards from 0; F(most) = 1 > U ends it
            I const next = low > static_cast<I>(most - step) ? most : static_cast<I>(low + step);
            if (under(next)) {
                high = next;
                break;
            }
            low = next;
            step = step > (most >> 1) ? most : static_cast<I>(2 * step);
        }
    }
    while (high - low > 1) {
        I const middle = static_cast<I>(low + (high - low) / 2);
        if (under(middle)) {
            high = middle;
        } else {
            low = middle;
        }
    }
    return high;
}

} // namespace lever::probability::detail
