// The notion of a measure (design/decisions.md S20). A measure μ on the Borel sets of the line
// (the real line, or ℤ for a discrete order) is a function into [0, +∞] with μ(∅) = 0 and countable
// additivity. It is determined by its values on the intervals: they form a semiring of sets that
// generates the Borel σ-algebra, on which a σ-finite measure is unique (Carathéodory's extension
// theorem; Folland, Real Analysis, 2nd ed., 1999, §1.4 and §1.5), so a measure of the library is
// given by μ(I) for every interval I, written as in mathematics:
//
//     namespace meas = lever::measure_theory;
//     meas::lebesgue<rational>(sets::interval<rational>(0, rational(1, 3)))   // 1/3
//     meas::total_mass(meas::dirac(rational(1, 2)))                            // 1
//
// A type M is a measure when it names the type of its points (value_type, the type of the bounds of
// the intervals it measures, lever::sets::interval_bound) and the ring of its masses (mass_type), and
// μ(I) returns an extended_nonnegative<mass_type>. Its laws — μ(∅) = 0, monotony, additivity over a
// split interval, μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) — are checked by the conformance suite
// lever::conformance::check_measure (<lever/notions/measure_theory/conformance.hpp>), which every measure of
// the library runs; countable additivity, a statement about limits, is proven for each measure in its
// documentation, not tested.
#pragma once

#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>

namespace lever::measure_theory {

template <class M>
concept measure = requires {
    typename M::value_type;
    typename M::mass_type;
} && sets::interval_bound<typename M::value_type> && mass_ring<typename M::mass_type> &&
                  requires(M const& mu, sets::interval<typename M::value_type> const& set) {
                      { mu(set) } -> std::same_as<extended_nonnegative<typename M::mass_type>>;
                  };

// The mass of a measure on its points, of type M::mass_type.
template <measure M>
using mass_t = extended_nonnegative<typename M::mass_type>;

// μ(E), E the whole line.
template <measure M>
constexpr mass_t<M> total_mass(M const& mu) {
    return mu(sets::interval<typename M::value_type>::entire());
}

} // namespace lever::measure_theory
