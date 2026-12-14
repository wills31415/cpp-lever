// What a law is (design/decisions.md S23). A law of probability on the line is a probability measure
// P on its Borel sets: a measure of total mass 1. It has no value: it has masses (P(I) for an
// interval I), a density with respect to a reference measure (pmf: the counting measure on ℤ; pdf:
// Lebesgue's measure), a distribution function F(x) = P(]−∞, x]), a survival function 1 − F, a
// quantile function, moments. Only random variables take values (<lever/notions/probability/variable.hpp>):
// a law is not drawn, a variable of that law is (the old decision 72).
//
// A law type L names
//
//   L::real_type    the number type of its real numbers: parameters, probabilities, moments — double
//                   (every operation approximate, within the bound its header publishes), or an exact
//                   ordered field such as lever::rational (every operation exact);
//   L::value_type   the type of its points: an integer type (std::int64_t by default) for a law on ℤ,
//                   real_type for a law on ℝ;
//   support()       the smallest closed interval of probability 1 (lever::sets::interval).
//
// A variable of law L is drawn exactly — its value the correct rounding of a value drawn exactly from L
// (for a law on ℤ: a value drawn exactly), when the generator's words are independent and uniform —
// or, when asked with lever::approximate, by the algorithm its header names; a law without an exact
// draw is drawn only when asked so (design/decisions.md S27: whether X(g) compiles says whether an
// exact draw exists).
//
// The guarantee is carried by the type (charter §2.1): over an exact field, L is a measure of
// measure_theory — `L(I)` returns the exact probability of the interval I as an
// extended_nonnegative<real_type>, so that the constructions of measure_theory apply (½·P + ½·Q is
// the mixture, pushforward(P, affine_map) the law of aX + b) and check_measure verifies it; over
// double, the masses are approximate and reached through cdf and ccdf, with their bounds: a double
// is no ring (S20), so a law over double is not a measure of measure_theory.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/approximate.hpp>
#include <lever/notions/measure_theory/constructions.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace lever::probability {

// The number types of the real numbers of a law: double, or an exact ordered field.
template <class P>
concept floating_real = std::same_as<P, double>;

template <class P>
concept exact_real = field<P> && std::totally_ordered<P> && !std::is_arithmetic_v<P>;

template <class P>
concept law_real = floating_real<P> || exact_real<P>;

// The integer types of the values of a law on ℤ: signed machine integers of at most 64 bits, so that
// k − 1 and the bounds of an interval of ℤ are representable.
template <class I>
concept law_integer = std::signed_integral<I> && sizeof(I) <= 8;

namespace detail {

// The access of the variables to the algorithm that draws a law (private to each law: a law is not
// drawn, a variable is).
struct law_access {
    // An exact draw: sample(g).
    template <class L, class G>
    static constexpr bool drawable = requires(L const& law, G& g) { law.sample(g); };
    template <class L, class G>
    static constexpr auto draw(L const& law, G& g) {
        return law.sample(g);
    }
    // A draw asked with lever::approximate: the law's approximate algorithm, sample(g, approximate),
    // or its exact one when it has one (the guarantee only grows).
    template <class L, class G>
    static constexpr bool approximately_drawable =
        requires(L const& law, G& g) { law.sample(g, approximate); } || drawable<L, G>;
    template <class L, class G>
    static constexpr auto draw(L const& law, G& g, approximate_t) {
        if constexpr (requires { law.sample(g, approximate); }) {
            return law.sample(g, approximate);
        } else {
            return law.sample(g);
        }
    }
};

} // namespace detail

// A law of probability on the line.
template <class L>
concept probability_law = requires(L const& law) {
    typename L::real_type;
    typename L::value_type;
    { law.support() } -> std::same_as<sets::interval<typename L::value_type>>;
} && law_real<typename L::real_type>;

// A law on ℤ (its density is its mass function, pmf), and a law on ℝ with a density (pdf).
template <class L>
concept discrete_law = probability_law<L> && law_integer<typename L::value_type> &&
                       requires(L const& law, typename L::value_type k) { law.pmf(k, approximate); };

template <class L>
concept continuous_law = probability_law<L> && !std::integral<typename L::value_type> &&
                         requires(L const& law, typename L::value_type x) { law.pdf(x, approximate); };

// A law over an exact field: a measure of measure_theory, its masses exact.
template <class L>
concept exact_law = probability_law<L> && exact_real<typename L::real_type> && measure_theory::measure<L>;

// The constructions of measure_theory on the laws, found by argument-dependent lookup: c * P + d * Q
// (a mixture when c + d = 1), restriction(P, B), pushforward(P, f), total_mass(P).
namespace laws {

using measure_theory::operator*;
using measure_theory::operator+;
using measure_theory::pushforward;
using measure_theory::restriction;
using measure_theory::total_mass;

} // namespace laws

} // namespace lever::probability
