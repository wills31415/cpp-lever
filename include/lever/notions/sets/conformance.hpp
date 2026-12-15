// The conformance suite of the operations on sets (charter §4.6, §7.3; design/decisions.md S20):
// intersection, inclusion, equality, emptiness and, when the type has it, the convex hull, checked
// against membership on samples of sets and of points.
//
//     auto const report = lever::conformance::check_set_operations<lever::sets::interval<double>>(
//         draw_set, draw_point); // each a function of a 64-bit index
//     // report.passed; report.axiom: the first law that failed; report.counterexample: its samples.
//
// The laws, for sets A, B, C and points x, y of a case:
//
//     x ∈ A ∩ B ⟺ (x ∈ A and x ∈ B)          A ∩ B = B ∩ A, (A ∩ B) ∩ C = A ∩ (B ∩ C), A ∩ A = A
//     A ∩ B ⊆ A                               A ⊆ B ⟺ A ∩ B = A          A = B ⟺ (A ⊆ B and B ⊆ A)
//     A ⊆ B and x ∈ A ⟹ x ∈ B                 ∅ ⊆ A, x ∉ ∅, A empty ⟺ A = ∅
//     A, B ⊆ hull(A, B) = hull(B, A)          A ⊆ C and B ⊆ C ⟹ hull(A, B) ⊆ C (C an interval)
//
// Membership may be a lever::tribool (an undecided comparison): a law on memberships is then
// refuted only when both of its sides are decided and differ (the verdict "certified" of charter
// §2.2); with bool memberships the verdict is exact. Inclusion and equality are decided (bool).
//
// And the suite of a semiring of sets (design/decisions.md S80), check_semiring_of_sets, on the same
// samples — the laws of the difference, whose pieces are sets of the family:
//
//     the pieces of A ∖ B are not empty, in A, apart from B and from each other
//     x ∈ A ∖ B ⟺ (x ∈ A and x ∉ B)          x being in one of the pieces
//     A ∖ A = ∅, ∅ ∖ A = ∅, A ∖ ∅ = A          A ⊆ B ⟺ A ∖ B = ∅
//
// and those of the ring of the finite unions that it generates (lever::sets::finite_union):
//
//     x ∈ A ∪ B ⟺ (x ∈ A or x ∈ B)             x ∈ A Δ B ⟺ (x ∈ A) ≠ (x ∈ B)
//     the pieces of A ∪ B are disjoint         A ∪ B = B ∪ A, (A ∪ B) ∖ B = A ∖ B, A Δ B = (A ∪ B) ∖ (A ∩ B)
//     A ⊆ A ∪ B, A ∩ B ⊆ A ∪ B                 (A ∪ B) ∩ A = A
#pragma once

#include <lever/notions/core/conformance.hpp>
#include <lever/notions/core/mix.hpp>
#include <lever/notions/logic/tribool.hpp>
#include <lever/notions/sets/semiring.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>

namespace lever::conformance {

// A type of sets S whose elements are of type X: membership, intersection, inclusion, equality and
// the empty set (S()).
template <class S, class X>
concept set_operations = std::regular<S> && requires(S const& first, S const& second, X const& element) {
    first.contains(element);
    { intersection(first, second) } -> std::convertible_to<S>;
    { first.subset_of(second) } -> std::convertible_to<bool>;
    { first.is_empty() } -> std::convertible_to<bool>;
};

namespace detail {

// The truth of a membership: decided true, decided false, or undecided (only for a tribool).
constexpr tribool truth(bool value) noexcept { return value; }
constexpr tribool truth(tribool value) noexcept { return value; }

// Refuted: both sides decided, and different.
constexpr bool contradict(tribool left, tribool right) noexcept {
    return (left.is_true() && right.is_false()) || (left.is_false() && right.is_true());
}

// Case `index`: sets A, B, C at positions 5c to 5c + 2, points x, y at 5c + 3 and 5c + 4.
template <class S, class X, class DrawSet, class DrawPoint>
struct set_case {
    std::uint64_t ia, ib, ic, ix, iy;
    S a, b, c;
    X x, y;

    set_case(DrawSet const& draw_set, DrawPoint const& draw_point, std::uint64_t seed, std::size_t index)
        : ia(lever::mix(seed, 5 * std::uint64_t(index))), ib(lever::mix(seed, 5 * std::uint64_t(index) + 1)),
          ic(lever::mix(seed, 5 * std::uint64_t(index) + 2)), ix(lever::mix(seed, 5 * std::uint64_t(index) + 3)),
          iy(lever::mix(seed, 5 * std::uint64_t(index) + 4)), a(draw_set(ia)), b(draw_set(ib)), c(draw_set(ic)),
          x(draw_point(ix)), y(draw_point(iy)) {}

    counterexample where() const {
        return {{{"the sets of indices", {ia, ib, ic}, 3}, {"the points of indices", {ix, iy}, 2}}};
    }
};

template <class S, class X>
char const* point_laws(S const& set_a, S const& set_b, X const& element) {
    tribool const in_a = truth(set_a.contains(element));
    tribool const in_b = truth(set_b.contains(element));
    if (contradict(truth(S(intersection(set_a, set_b)).contains(element)), in_a && in_b)) {
        return "x ∈ A ∩ B ⟺ x ∈ A and x ∈ B";
    }
    if (set_a.subset_of(set_b) && (in_a && !in_b).is_true()) return "A ⊆ B and x ∈ A ⟹ x ∈ B";
    if (truth(S().contains(element)).is_true()) return "x ∉ ∅";
    if constexpr (requires { convex_hull(set_a, set_b); }) {
        if ((in_a && !truth(S(convex_hull(set_a, set_b)).contains(element))).is_true()) {
            return "x ∈ A ⟹ x ∈ hull(A, B)";
        }
    }
    return nullptr;
}

template <class S, class X, class Case>
char const* set_laws(Case const& drawn_case) {
    S const& set_a = drawn_case.a;
    S const& set_b = drawn_case.b;
    S const& set_c = drawn_case.c;
    S const none{};
    if (char const* broken = point_laws(set_a, set_b, drawn_case.x)) return broken;
    if (char const* broken = point_laws(set_a, set_b, drawn_case.y)) return broken;
    S const meet(intersection(set_a, set_b));
    if (!(meet == S(intersection(set_b, set_a)))) return "A ∩ B = B ∩ A";
    if (!(S(intersection(meet, set_c)) == S(intersection(set_a, S(intersection(set_b, set_c)))))) {
        return "(A ∩ B) ∩ C = A ∩ (B ∩ C)";
    }
    if (!(S(intersection(set_a, set_a)) == set_a)) return "A ∩ A = A";
    if (!meet.subset_of(set_a) || !meet.subset_of(set_b)) return "A ∩ B ⊆ A and A ∩ B ⊆ B";
    if (set_a.subset_of(set_b) != (meet == set_a)) return "A ⊆ B ⟺ A ∩ B = A";
    if ((set_a == set_b) != (set_a.subset_of(set_b) && set_b.subset_of(set_a))) return "A = B ⟺ A ⊆ B and B ⊆ A";
    if (!none.subset_of(set_a) || !none.is_empty()) return "∅ ⊆ A";
    if (set_a.is_empty() != (set_a == none)) return "A is empty ⟺ A = ∅";
    if constexpr (requires { convex_hull(set_a, set_b); }) {
        S const hull(convex_hull(set_a, set_b));
        if (!set_a.subset_of(hull) || !set_b.subset_of(hull)) return "A ⊆ hull(A, B) and B ⊆ hull(A, B)";
        if (!(hull == S(convex_hull(set_b, set_a)))) return "hull(A, B) = hull(B, A)";
        if (set_a.subset_of(set_c) && set_b.subset_of(set_c) && !hull.subset_of(set_c)) {
            return "A ⊆ C and B ⊆ C ⟹ hull(A, B) ⊆ C";
        }
        S const enclosing(convex_hull(set_c, hull)); // contains A and B: the hull lies in it
        if (!hull.subset_of(enclosing)) return "hull(A, B) ⊆ hull(C, hull(A, B))";
    }
    return nullptr;
}

} // namespace detail

// Sets drawn by `draw_set` and points by `draw_point`, both functions of an index, taken by value
// (see <lever/notions/algebra/conformance.hpp>: a function name decays to a pointer, MSVC C4180).
template <class S, class DrawSet, class DrawPoint>
    requires set_operations<S, decltype(std::declval<DrawPoint const&>()(std::uint64_t()))>
report check_set_operations(DrawSet draw_set, DrawPoint draw_point, options const& opts = {}) {
    using point_type = decltype(draw_point(std::uint64_t()));
    using case_type = detail::set_case<S, point_type, DrawSet, DrawPoint>;
    return detail::run_cases(
        opts, [&](std::size_t i) { return case_type(draw_set, draw_point, opts.seed, i); },
        [](case_type const& drawn) { return detail::set_laws<S, point_type>(drawn); });
}

namespace detail {

template <class S, class X>
char const* difference_at(S const& set_a, S const& set_b, sets::finite_union<S> const& rest, X const& element) {
    tribool const in_rest = truth(rest.contains(element));
    if (contradict(in_rest, truth(set_a.contains(element)) && !truth(set_b.contains(element)))) {
        return "x ∈ A ∖ B ⟺ x ∈ A and x ∉ B";
    }
    return nullptr;
}

template <class S, class X>
char const* union_at(S const& set_a, S const& set_b, sets::finite_union<S> const& both, sets::finite_union<S> const& either,
                     X const& element) {
    tribool const in_a = truth(set_a.contains(element)), in_b = truth(set_b.contains(element));
    if (contradict(truth(both.contains(element)), in_a || in_b)) return "x ∈ A ∪ B ⟺ x ∈ A or x ∈ B";
    if (contradict(truth(either.contains(element)), (in_a && !in_b) || (!in_a && in_b))) return "x ∈ A Δ B ⟺ (x ∈ A) ≠ (x ∈ B)";
    return nullptr;
}

template <class S, class X, class Case>
char const* union_laws(Case const& drawn_case) {
    using unions = sets::finite_union<S>;
    unions const a(drawn_case.a), b(drawn_case.b);
    unions const both = a | b, either = a ^ b;
    for (S const& piece : both) {
        for (S const& other : both) {
            if (&other != &piece && !S(intersection(piece, other)).is_empty()) return "two pieces of A ∪ B do not meet";
        }
    }
    if (char const* broken = union_at(drawn_case.a, drawn_case.b, both, either, drawn_case.x)) return broken;
    if (char const* broken = union_at(drawn_case.a, drawn_case.b, both, either, drawn_case.y)) return broken;
    if (!(both == (b | a))) return "A ∪ B = B ∪ A";
    if (!((both - b) == (a - b))) return "(A ∪ B) ∖ B = A ∖ B";
    if (!(either == (both - (a & b)))) return "A Δ B = (A ∪ B) ∖ (A ∩ B)";
    if (!a.subset_of(both) || !(a & b).subset_of(both)) return "A ⊆ A ∪ B and A ∩ B ⊆ A ∪ B";
    if (!((both & a) == a)) return "(A ∪ B) ∩ A = A";
    return nullptr;
}

template <class S, class X, class Case>
char const* semiring_laws(Case const& drawn_case) {
    S const& set_a = drawn_case.a;
    S const& set_b = drawn_case.b;
    S const none{};
    sets::finite_union<S> const rest = difference(set_a, set_b);
    for (S const& piece : rest) {
        if (piece.is_empty()) return "a piece of A ∖ B is not empty";
        if (!piece.subset_of(set_a)) return "a piece of A ∖ B is in A";
        if (!S(intersection(piece, set_b)).is_empty()) return "a piece of A ∖ B does not meet B";
        for (S const& other : rest) {
            if (&other != &piece && !S(intersection(piece, other)).is_empty()) return "two pieces of A ∖ B do not meet";
        }
    }
    if (char const* broken = difference_at(set_a, set_b, rest, drawn_case.x)) return broken;
    if (char const* broken = difference_at(set_a, set_b, rest, drawn_case.y)) return broken;
    if (!difference(set_a, set_a).is_empty()) return "A ∖ A = ∅";
    if (!difference(none, set_a).is_empty()) return "∅ ∖ A = ∅";
    sets::finite_union<S> const whole = difference(set_a, none);
    if (set_a.is_empty() ? !whole.is_empty() : (whole.end() - whole.begin() != 1 || !(*whole.begin() == set_a))) return "A ∖ ∅ = A";
    if (set_a.subset_of(set_b) != rest.is_empty()) return "A ⊆ B ⟺ A ∖ B = ∅";
    return union_laws<S, X>(drawn_case);
}

} // namespace detail

// The laws of a semiring of sets, on sets drawn by `draw_set` and points by `draw_point`.
template <sets::semiring_of_sets S, class DrawSet, class DrawPoint>
    requires set_operations<S, decltype(std::declval<DrawPoint const&>()(std::uint64_t()))>
report check_semiring_of_sets(DrawSet draw_set, DrawPoint draw_point, options const& opts = {}) {
    using point_type = decltype(draw_point(std::uint64_t()));
    using case_type = detail::set_case<S, point_type, DrawSet, DrawPoint>;
    return detail::run_cases(
        opts, [&](std::size_t i) { return case_type(draw_set, draw_point, opts.seed, i); },
        [](case_type const& drawn) { return detail::semiring_laws<S, point_type>(drawn); });
}

} // namespace lever::conformance
