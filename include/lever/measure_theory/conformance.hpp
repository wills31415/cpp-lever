// The conformance suite of a measure (charter §4.7, §7.3; design/decisions.md S20): the laws of a
// measure on the semiring of intervals, checked exactly on samples of intervals and points.
//
//     auto const report = lever::conformance::check_measure(lever::measure_theory::lebesgue<rational>,
//                                                           draw_interval, draw_point);
//     // report.passed; report.failure: the first law that failed and the sample indices.
//
// The laws, for intervals A, B and a point c of a case (μ(A) ∈ [0, +∞]):
//
//     μ(∅) = 0                                        μ(A) ≥ 0 when finite
//     A ⊆ B ⟹ μ(A) ≤ μ(B), and μ(A ∩ B) ≤ μ(A)        (monotony)
//     μ(A) = μ(A ∩ ]−∞, c[) + μ(A ∩ [c, +∞[) = μ(A ∩ ]−∞, c]) + μ(A ∩ ]c, +∞[)     (additivity)
//     A ∩ B ≠ ∅ ⟹ μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B), A ∪ B being then an interval   (modularity)
//
// Together they make μ finitely additive on the intervals, the premeasure of Carathéodory's
// extension; countable additivity, a statement about limits, cannot be refuted on finitely many
// samples and is proven for each measure in its documentation. The masses are exact (an exact ring):
// the verdict is exact equality.
#pragma once

#include <lever/core/conformance.hpp>
#include <lever/core/mix.hpp>
#include <lever/measure_theory/measure.hpp>
#include <lever/sets/infinity.hpp>
#include <lever/sets/interval.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace lever::conformance {

namespace detail {

// Case `index`: intervals A, B at positions 3c, 3c + 1, the point c at 3c + 2.
template <class T, class DrawSet, class DrawPoint>
struct measure_case {
    std::uint64_t ia, ib, ic;
    sets::interval<T> a, b;
    T c;

    measure_case(DrawSet const& draw_set, DrawPoint const& draw_point, std::uint64_t seed, std::size_t index)
        : ia(lever::mix(seed, 3 * std::uint64_t(index))), ib(lever::mix(seed, 3 * std::uint64_t(index) + 1)),
          ic(lever::mix(seed, 3 * std::uint64_t(index) + 2)), a(draw_set(ia)), b(draw_set(ib)), c(draw_point(ic)) {}

    std::string where() const {
        return "the intervals of indices " + std::to_string(ia) + ", " + std::to_string(ib) +
               " and the point of index " + std::to_string(ic);
    }
};

template <class M, class Case>
char const* measure_laws(M const& mu, Case const& drawn_case) {
    using interval_type = sets::interval<typename M::value_type>;
    using mass_value = measure_theory::mass_t<M>;
    interval_type const& set_a = drawn_case.a;
    interval_type const& set_b = drawn_case.b;
    auto const& split = drawn_case.c;
    mass_value const mass_a = mu(set_a);
    mass_value const mass_b = mu(set_b);
    if (!(mu(interval_type()) == mass_value())) return "μ(∅) = 0";
    if (mass_a.is_finite() && mass_a.value() < typename M::mass_type(0)) return "μ(A) ≥ 0";
    interval_type const meet = intersection(set_a, set_b);
    mass_value const mass_meet = mu(meet);
    if (set_a.subset_of(set_b) && !(mass_a <= mass_b)) return "A ⊆ B ⟹ μ(A) ≤ μ(B)";
    if (!(mass_meet <= mass_a) || !(mass_meet <= mass_b)) return "μ(A ∩ B) ≤ μ(A)";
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
    if (!meet.is_empty() && !(mu(convex_hull(set_a, set_b)) + mass_meet == mass_a + mass_b)) {
        return "μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B)";
    }
    return nullptr;
}

} // namespace detail

// The measure, then intervals drawn by `draw_set` and points by `draw_point`, both functions of an
// index taken by value (see <lever/algebra/conformance.hpp>: MSVC C4180).
template <measure_theory::measure M, class DrawSet, class DrawPoint>
report check_measure(M const& mu, DrawSet draw_set, DrawPoint draw_point, options const& opts = {}) {
    using case_type = detail::measure_case<typename M::value_type, DrawSet, DrawPoint>;
    return detail::run_cases(
        opts, [&](std::size_t i) { return case_type(draw_set, draw_point, opts.seed, i); },
        [&](case_type const& drawn) { return detail::measure_laws(mu, drawn); });
}

} // namespace lever::conformance
