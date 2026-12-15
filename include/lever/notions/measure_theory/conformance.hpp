// The conformance suite of a measure (charter §4.7, §7.3; design/decisions.md S20, S81): the laws of
// a measure on its semiring of sets, checked exactly on samples.
//
//     auto const report = lever::conformance::check_measure(lever::measure_theory::lebesgue<rational>,
//                                                           draw_interval, draw_point);
//     auto const boxes = lever::conformance::check_measure(area, draw_rectangle);   // any family of sets
//     // report.passed; report.axiom: the first law that failed; report.counterexample: its samples.
//
// The laws, for sets A, B of the family of the measure (μ(A) ∈ [0, +∞]):
//
//     μ(∅) = 0                                        μ(A) ≥ 0 when finite
//     A ⊆ B ⟹ μ(A) ≤ μ(B), and μ(A ∩ B) ≤ μ(A)        (monotony)
//     μ(A) = μ(A ∩ B) + the sum of the μ of the pieces of A ∖ B                    (additivity)
//     μ(A ∖ B) is that sum, μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B)                       (the finite unions)
//
// the difference of two sets of a semiring being finitely many of its sets, disjoint
// (lever::sets::finite_union), which a measure also measures. And, for a measure on the line, with a
// point c:
//
//     μ(A) = μ(A ∩ ]−∞, c[) + μ(A ∩ [c, +∞[) = μ(A ∩ ]−∞, c]) + μ(A ∩ ]c, +∞[)     (additivity at a point)
//
// Together they make μ finitely additive on its semiring, the premeasure of Carathéodory's
// extension; countable additivity, a statement about limits, cannot be refuted on finitely many
// samples and is proven for each measure in its documentation. The masses are exact (an exact ring):
// the verdict is exact equality.
#pragma once

#include <lever/notions/core/conformance.hpp>
#include <lever/notions/core/mix.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/sets/finite_union.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::conformance {

namespace detail {

// Case `index`: sets A, B at positions 3c, 3c + 1, the point c at 3c + 2.
template <class S, class P, class DrawSet, class DrawPoint>
struct measure_case {
    std::uint64_t ia, ib, ic;
    S a, b;
    P c;

    measure_case(DrawSet const& draw_set, DrawPoint const& draw_point, std::uint64_t seed, std::size_t index)
        : ia(lever::mix(seed, 3 * std::uint64_t(index))), ib(lever::mix(seed, 3 * std::uint64_t(index) + 1)),
          ic(lever::mix(seed, 3 * std::uint64_t(index) + 2)), a(draw_set(ia)), b(draw_set(ib)), c(draw_point(ic)) {}

    counterexample where() const {
        return {{{"the sets of indices", {ia, ib}, 2}, {"the point of index", {ic}, 1}}};
    }
};

// Case `index` with no point: sets A, B at positions 2c, 2c + 1.
template <class S, class DrawSet>
struct family_case {
    std::uint64_t ia, ib;
    S a, b;

    family_case(DrawSet const& draw_set, std::uint64_t seed, std::size_t index)
        : ia(lever::mix(seed, 2 * std::uint64_t(index))), ib(lever::mix(seed, 2 * std::uint64_t(index) + 1)), a(draw_set(ia)),
          b(draw_set(ib)) {}

    counterexample where() const { return {{{"the sets of indices", {ia, ib}, 2}}}; }
};

// The laws on any semiring of sets.
template <class M>
char const* family_laws(M const& mu, typename M::set_type const& set_a, typename M::set_type const& set_b) {
    using set_type = typename M::set_type;
    using mass_value = measure_theory::mass_t<M>;
    mass_value const mass_a = mu(set_a);
    mass_value const mass_b = mu(set_b);
    if (!(mu(set_type()) == mass_value())) return "μ(∅) = 0";
    if (mass_a.is_finite() && mass_a.value() < typename M::mass_type(0)) return "μ(A) ≥ 0";
    set_type const meet = intersection(set_a, set_b);
    mass_value const mass_meet = mu(meet);
    if (set_a.subset_of(set_b) && !(mass_a <= mass_b)) return "A ⊆ B ⟹ μ(A) ≤ μ(B)";
    if (!(mass_meet <= mass_a) || !(mass_meet <= mass_b)) return "μ(A ∩ B) ≤ μ(A)";
    sets::finite_union<set_type> const rest = difference(set_a, set_b);
    mass_value parts = mass_meet;
    for (set_type const& piece : rest) parts = parts + mu(piece);
    if (!(parts == mass_a)) return "μ(A) = μ(A ∩ B) + the sum of the μ of the pieces of A ∖ B";
    if (!(mu(rest) + mass_meet == mass_a)) return "μ(A ∖ B) + μ(A ∩ B) = μ(A)";
    if (!(mu(sets::finite_union<set_type>(set_a) | sets::finite_union<set_type>(set_b)) + mass_meet == mass_a + mass_b)) {
        return "μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B)";
    }
    return nullptr;
}

// And those of the line, for intervals and a point.
template <class M, class Case>
char const* measure_laws(M const& mu, Case const& drawn_case) {
    using interval_type = typename M::set_type;
    using mass_value = measure_theory::mass_t<M>;
    interval_type const& set_a = drawn_case.a;
    interval_type const& set_b = drawn_case.b;
    auto const& split = drawn_case.c;
    if (char const* broken = family_laws(mu, set_a, set_b)) return broken;
    mass_value const mass_a = mu(set_a);
    interval_type const before(-sets::infinity, sets::open(split));
    interval_type const from(split, sets::infinity);
    if (!(mu(intersection(set_a, before)) + mu(intersection(set_a, from)) == mass_a)) {
        return "μ(A) = μ(A ∩ ]−∞, c[) + μ(A ∩ [c, +∞[)";
    }
    interval_type const up_to(-sets::infinity, split);
    interval_type const after(sets::open(split), sets::infinity);
    if (!(mu(intersection(set_a, up_to)) + mu(intersection(set_a, after)) == mass_a)) {
        return "μ(A) = μ(A ∩ ]−∞, c]) + μ(A ∩ ]c, +∞[)";
    }
    return nullptr;
}

} // namespace detail

// A measure on the line, then intervals drawn by `draw_set` and points by `draw_point`, both functions
// of an index taken by value (see <lever/notions/algebra/conformance.hpp>: MSVC C4180).
template <measure_theory::measure M, class DrawSet, class DrawPoint>
    requires std::same_as<typename M::set_type, sets::interval<typename M::set_type::value_type>>
report check_measure(M const& mu, DrawSet draw_set, DrawPoint draw_point, options const& opts = {}) {
    using case_type = detail::measure_case<typename M::set_type, typename M::set_type::value_type, DrawSet, DrawPoint>;
    return detail::run_cases(
        opts, [&](std::size_t i) { return case_type(draw_set, draw_point, opts.seed, i); },
        [&](case_type const& drawn) { return detail::measure_laws(mu, drawn); });
}

// A measure on any family of sets, then sets of the family drawn by `draw_set`.
template <measure_theory::measure M, class DrawSet>
    requires requires(DrawSet const& draw) {
        { draw(std::uint64_t()) } -> std::convertible_to<typename M::set_type>;
    }
report check_measure(M const& mu, DrawSet draw_set, options const& opts = {}) {
    using case_type = detail::family_case<typename M::set_type, DrawSet>;
    return detail::run_cases(
        opts, [&](std::size_t i) { return case_type(draw_set, opts.seed, i); },
        [&](case_type const& drawn) { return detail::family_laws(mu, drawn.a, drawn.b); });
}

} // namespace lever::conformance
