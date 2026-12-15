// lever::sets::interval against the reference vectors of tools/references/sets.py (charter §2.2): the
// normal forms of the constructor, of the intersection and of the convex hull, inclusion, equality,
// membership, the difference (its number of pieces, its membership), the union in its normal form, the
// symmetric difference and the complement, with double bounds (the real line) and int bounds (ℤ, up to the limits of int), at run
// time for every case and in constant evaluation for every fourth one.
#include <lever/sets>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <type_traits>

namespace {

namespace sets = lever::sets;
namespace vectors = lever::test::sets_vectors;

constexpr double value_of(std::uint64_t bits) { return std::bit_cast<double>(bits); }
constexpr int value_of(std::int32_t number) { return number; }

// NaN patterns are checked at run time only: compilers differ on NaNs in constant evaluation.
constexpr bool nan_bits(std::uint64_t bits) {
    return (bits & 0x7ff0000000000000u) == 0x7ff0000000000000u && (bits & 0x000fffffffffffffu) != 0;
}
constexpr bool nan_bits(std::int32_t) { return false; }

template <class T, class V, class Low>
constexpr sets::interval<T> with_upper(Low const& low, vectors::argument<V> const& upper) {
    switch (upper.kind) {
    case 0:
        return sets::interval<T>(low, value_of(upper.value));
    case 1:
        return sets::interval<T>(low, sets::open(value_of(upper.value)));
    case 2:
        return sets::interval<T>(low, sets::infinity);
    default:
        return sets::interval<T>(low, -sets::infinity);
    }
}

template <class T, class V>
constexpr sets::interval<T> build(vectors::argument<V> const& lower, vectors::argument<V> const& upper) {
    switch (lower.kind) {
    case 0:
        return with_upper<T>(value_of(lower.value), upper);
    case 1:
        return with_upper<T>(sets::open(value_of(lower.value)), upper);
    case 2:
        return with_upper<T>(sets::infinity, upper);
    default:
        return with_upper<T>(-sets::infinity, upper);
    }
}

template <class T, class V>
constexpr bool matches(sets::interval<T> const& set, vectors::normal<V> const& expected) {
    if (expected.empty || set.is_empty()) {
        return expected.empty == set.is_empty();
    }
    bool const lower = expected.lower_kind == 2
                           ? !set.bounded_below()
                           : set.bounded_below() && set.lower_is_open() == (expected.lower_kind == 1) &&
                                 set.lower() == value_of(expected.lower);
    bool const upper = expected.upper_kind == 2
                           ? !set.bounded_above()
                           : set.bounded_above() && set.upper_is_open() == (expected.upper_kind == 1) &&
                                 set.upper() == value_of(expected.upper);
    return lower && upper;
}

template <class T, class V, std::size_t n>
constexpr bool case_holds(vectors::interval_case<V> const& c, V const (&points)[n]) {
    sets::interval<T> const first = build<T>(c.a_lower, c.a_upper);
    sets::interval<T> const second = build<T>(c.b_lower, c.b_upper);
    auto const rest = difference(first, second);
    auto const both = first | second;
    auto const either = first ^ second;
    auto const outside = complement(first);
    bool members = rest.end() - rest.begin() == c.pieces && both.end() - both.begin() == c.union_pieces &&
                   outside.end() - outside.begin() == c.outside_pieces;
    for (std::size_t k = 0; k < n; ++k) {
        if (!std::is_constant_evaluated() || !nan_bits(points[k])) {
            auto const x = value_of(points[k]);
            members = members && first.contains(x) == (((c.membership >> k) & 1u) != 0);
            members = members && rest.contains(x) == (((c.rest >> k) & 1u) != 0);
            members = members && both.contains(x) == (((c.union_members >> k) & 1u) != 0);
            members = members && either.contains(x) == (((c.either_members >> k) & 1u) != 0);
            members = members && outside.contains(x) == (((c.outside_members >> k) & 1u) != 0);
        }
    }
    return members && matches(first, c.a) && matches(second, c.b) && matches(intersection(first, second), c.meet) &&
           matches(convex_hull(first, second), c.hull) && first.subset_of(second) == c.subset &&
           (first == second) == c.equal && (second == first) == c.equal;
}

// Every `stride`-th case from `start`.
constexpr bool real_cases_hold(std::size_t start, std::size_t stride) {
    bool ok = true;
    for (std::size_t i = start; i < std::size(vectors::real_cases); i += stride) {
        ok = ok && case_holds<double>(vectors::real_cases[i], vectors::real_points);
    }
    return ok;
}

constexpr bool integer_cases_hold(std::size_t start, std::size_t stride) {
    bool ok = true;
    for (std::size_t i = start; i < std::size(vectors::integer_cases); i += stride) {
        ok = ok && case_holds<int>(vectors::integer_cases[i], vectors::integer_points);
    }
    return ok;
}

// Every fourth case in constant evaluation, in chunks (compilers bound the steps of one evaluation).
static_assert(real_cases_hold(0, 16) && real_cases_hold(4, 16));
static_assert(real_cases_hold(8, 16) && real_cases_hold(12, 16));
static_assert(integer_cases_hold(0, 16) && integer_cases_hold(4, 16));
static_assert(integer_cases_hold(8, 16) && integer_cases_hold(12, 16));

} // namespace

int main() {
    for (auto const& c : vectors::real_cases) {
        LEVER_TEST_CHECK(case_holds<double>(c, vectors::real_points));
    }
    for (auto const& c : vectors::integer_cases) {
        LEVER_TEST_CHECK(case_holds<int>(c, vectors::integer_points));
    }
    return LEVER_TEST_RESULT();
}
