// A semiring of sets (design/decisions.md S80): a family of sets that holds the empty set, the
// intersection of two of its sets, and in which the difference of two of its sets is the union of
// finitely many of them, pairwise disjoint (Bogachev, Measure Theory, vol. 1, 2007, §1.2). The
// intervals of the line are one, and so are the products of sets of semirings — the boxes of ℝⁿ.
//
// It is the family on which a measure is given: a function of the sets of a semiring, additive on
// them, extends in one way to the unions of finitely many of them, then to a measure
// (Carathéodory's extension; Folland, Real Analysis, 2nd ed., 1999, §1.4–1.5).
//
//     sets::semiring_of_sets<sets::interval<double>>                                  // true
//     sets::semiring_of_sets<decltype(sets::product(interval_a, interval_b))>         // true
//     difference(a, b);                                // a sets::finite_union: the pieces of a ∖ b
//
// The conformance suite, lever::conformance::check_semiring_of_sets, is in
// notions/sets/conformance.hpp.
#pragma once

#include <lever/notions/sets/finite_union.hpp>

#include <concepts>

namespace lever::sets {

// A type S of sets of a semiring: regular, its default value the empty set, with emptiness, inclusion,
// the intersection (a set of S) and the difference (a finite union of sets of S).
template <class S>
concept semiring_of_sets = std::regular<S> && requires(S const& first, S const& second) {
    { first.is_empty() } -> std::convertible_to<bool>;
    { first.subset_of(second) } -> std::convertible_to<bool>;
    { intersection(first, second) } -> std::convertible_to<S>;
    { difference(first, second) } -> std::same_as<finite_union<S>>;
};

} // namespace lever::sets
