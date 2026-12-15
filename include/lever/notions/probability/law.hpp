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
//
// Conversely, a law is a probability measure (design/decisions.md S86): every measure of
// measure_theory on the line over an exact field is a law where its total mass is 1 — a mixture
// ⅓·P + ⅔·Q, a convolution, the conditional law conditional(P, B) — so a variable is made of it
// (on ℤ, drawn exactly by inversion of its masses) and the probabilities of its events are exact.
// Its moments are those its type gives: a construction of measures has none yet.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/measure_theory/constructions.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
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
// A measure on ℤ over an exact field.
template <class L>
concept measure_on_integers = measure_theory::measure<L> &&
                              std::same_as<typename L::set_type, sets::interval<typename L::set_type::value_type>> &&
                              law_integer<typename L::set_type::value_type> && exact_real<typename L::mass_type>;

struct law_access {
    // A law with no algorithm of its own, drawn by the inversion of its masses: a measure on ℤ over an
    // exact field (a construction of measures, S86).
    template <class L, class G>
    static constexpr bool inverted = !requires(L const& law, G& g) { law.sample(g); } && measure_on_integers<L>;
    // An exact draw: sample(g), or the inversion of the masses.
    template <class L, class G>
    static constexpr bool drawable = requires(L const& law, G& g) { law.sample(g); } || inverted<L, G>;
    template <class L, class G>
    static constexpr auto draw(L const& law, G& g) {
        if constexpr (inverted<L, G>) {
            return invert_measure<typename L::set_type::value_type>(law, g);
        } else {
            return law.sample(g);
        }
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
            return draw(law, g);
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

// A law over an exact field: a measure of measure_theory on the line, its masses in an exact field — a
// law of laws:: over such a field, or any construction of measures (S86). Its total mass is 1 where it
// becomes a variable.
template <class L>
concept exact_law = measure_theory::measure<L> && exact_real<typename L::mass_type> &&
                    std::same_as<typename L::set_type, sets::interval<typename L::set_type::value_type>>;

namespace detail {

// The type of the points and of the real numbers of a law: those it names, or, for a construction of
// measures, the points of its intervals and its masses.
template <class L>
struct law_types {
    using value_type = typename L::set_type::value_type;
    using real_type = typename L::mass_type;
};
template <probability_law L>
struct law_types<L> {
    using value_type = typename L::value_type;
    using real_type = typename L::real_type;
};

} // namespace detail

// The conditional law of an exact law L given a set B, L(· | B) = L(· ∩ B)/L(B): L truncated to B, a
// law again (S86). Narrow contract: 0 < L(B) < ∞.
template <exact_law L>
constexpr auto conditional(L const& law, typename L::set_type const& set) {
    using K = typename L::mass_type;
    measure_theory::extended_nonnegative<K> const mass = law(set);
    LEVER_PRE(mass.is_finite() && K(0) < mass.value());
    return K(K(1) / mass.value()) * measure_theory::restriction(law, set);
}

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
