// The notion of a measure (design/decisions.md S20, S80, S81). A measure μ is a function of sets into
// [0, +∞] with μ(∅) = 0 and countable additivity. It is given on a semiring of sets — the intervals
// of the line, the products of intervals of ℝⁿ, the rectangles of a product (lever::sets::
// semiring_of_sets) — from which it extends in one way, when it is σ-finite, to the σ-algebra that
// the semiring generates (Carathéodory's extension; Folland, Real Analysis, 2nd ed., 1999, §1.4 and
// §1.5). So a measure of the library is given by μ(A) for every set A of its family, written as in
// mathematics:
//
//     namespace meas = lever::measure_theory;
//     meas::lebesgue<rational>(sets::interval<rational>(0, rational(1, 3)))                       // 1/3
//     meas::product(meas::lebesgue<rational>, meas::lebesgue<rational>)(sets::product(i, j))      // λ(i) · λ(j)
//     meas::total_mass(meas::dirac(rational(1, 2)))                                               // 1
//
// A type M is a measure when it names the type of the sets that it measures (set_type, a semiring
// of sets) and the ring of its masses (mass_type), and μ(A) returns an
// extended_nonnegative<mass_type>, for A a set of the family and for A a finite union of them
// (lever::sets::finite_union): a function additive on a semiring extends in one way to the ring of
// its finite unions, μ(A₁ ⊔ … ⊔ Aₖ) = μ(A₁) + … + μ(Aₖ). That extension is written once, in
// additive_extension, from which every measure derives, bringing its call into scope:
//
//     struct my_measure : meas::additive_extension {
//         using set_type = …;  using mass_type = …;
//         using meas::additive_extension::operator();         // μ of a finite union
//         meas::extended_nonnegative<mass_type> operator()(set_type const& set) const;   // μ of a set
//     };
//
// A measure on the line also names the type of its points (value_type, that of the bounds of its
// intervals). Its laws — μ(∅) = 0, monotony, additivity:
// μ(A) = μ(A ∩ B) + the sum of the μ of the pieces of A ∖ B — are checked by the conformance suite
// lever::conformance::check_measure (<lever/notions/measure_theory/conformance.hpp>), which every measure of
// the library runs; countable additivity, a statement about limits, is proven for each measure in its
// documentation, not tested.
#pragma once

#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/sets/finite_union.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/sets/semiring.hpp>

#include <concepts>

namespace lever::measure_theory {

// μ of a finite union of sets of the family, the sum of the μ of its pieces (which are disjoint):
// the additive extension of μ from its semiring to the ring of the finite unions.
struct additive_extension {
    template <class Self>
    constexpr extended_nonnegative<typename Self::mass_type> operator()(this Self const& self,
                                                                        sets::finite_union<typename Self::set_type> const& set) {
        extended_nonnegative<typename Self::mass_type> total;
        for (auto const& piece : set) total = total + self(piece);
        return total;
    }
};

template <class M>
concept measure = requires {
    typename M::set_type;
    typename M::mass_type;
} && sets::semiring_of_sets<typename M::set_type> && mass_ring<typename M::mass_type> &&
                  requires(M const& mu, typename M::set_type const& set, sets::finite_union<typename M::set_type> const& sets) {
                      { mu(set) } -> std::same_as<extended_nonnegative<typename M::mass_type>>;
                      { mu(sets) } -> std::same_as<extended_nonnegative<typename M::mass_type>>;
                  };

// The mass of a measure on its sets, of type M::mass_type.
template <measure M>
using mass_t = extended_nonnegative<typename M::mass_type>;

namespace detail {

// The type of the points of a measure that names it (a measure on the line), for the constructions
// that keep it.
template <class M>
struct points_of {};
template <class M>
    requires requires { typename M::value_type; }
struct points_of<M> {
    using value_type = typename M::value_type;
};

} // namespace detail

// μ(E), E the whole space: the line, a product of lines.
template <measure M>
    requires requires { M::set_type::entire(); }
constexpr mass_t<M> total_mass(M const& mu) {
    return mu(M::set_type::entire());
}

} // namespace lever::measure_theory
