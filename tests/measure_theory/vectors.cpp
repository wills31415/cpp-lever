// lever::measure_theory against the reference vectors of tools/references/measure_theory.py (charter
// §2.2): the masses of Lebesgue's measure, of sums, multiples and restrictions, of images by affine
// bijections (computed there by the change of variables, here by preimages), of the counting
// measure on lever::integer and on int (counted in lever::integer, up to the limits of int), and of
// the union of two intervals (by inclusion and exclusion there, by its pieces here).
#include <lever/integer>
#include <lever/notions/integer/text.hpp>
#include <lever/measure_theory>
#include <lever/rational>
#include <lever/notions/rational/text.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstdint>
#include <string_view>

namespace {

namespace sets = lever::sets;
namespace meas = lever::measure_theory;
namespace vectors = lever::test::measure_vectors;
using lever::integer;
using lever::rational;

template <class K>
K parse(std::string_view text) {
    if constexpr (std::same_as<K, rational>) {
        return *lever::from_decimal<rational>(text);
    } else {
        return *lever::from_decimal(text);
    }
}

template <class K, class V>
K value_of(V const& value) {
    if constexpr (std::same_as<V, std::string_view>) {
        return parse<K>(value);
    } else {
        return K(value);
    }
}

template <class T, class Argument, class Low>
sets::interval<T> with_upper(Low const& low, Argument const& upper) {
    switch (upper.kind) {
    case 0:
        return sets::interval<T>(low, value_of<T>(upper.value));
    case 1:
        return sets::interval<T>(low, sets::open(value_of<T>(upper.value)));
    case 2:
        return sets::interval<T>(low, sets::infinity);
    default:
        return sets::interval<T>(low, -sets::infinity);
    }
}

template <class T, class Argument>
sets::interval<T> build(Argument const& lower, Argument const& upper) {
    switch (lower.kind) {
    case 0:
        return with_upper<T>(value_of<T>(lower.value), upper);
    case 1:
        return with_upper<T>(sets::open(value_of<T>(lower.value)), upper);
    case 2:
        return with_upper<T>(sets::infinity, upper);
    default:
        return with_upper<T>(-sets::infinity, upper);
    }
}

template <class K>
bool same(meas::extended_nonnegative<K> const& mass, std::string_view expected) {
    if (expected == "inf") {
        return !mass.is_finite() && mass == meas::extended_nonnegative<K>(sets::infinity);
    }
    return mass.is_finite() && mass.value() == parse<K>(expected);
}

} // namespace

int main() {
    auto const lambda = meas::lebesgue<rational>;
    auto const first = 2 * meas::restriction(lambda, sets::interval<rational>(-1, 3)) + rational(1, 2) * meas::dirac(rational(1, 3));
    meas::affine_map<rational> const f(-3, rational(1, 2));
    auto const second = meas::pushforward(lambda, f);
    auto const third = meas::pushforward(meas::restriction(lambda, sets::interval<rational>(0, sets::open(1))) +
                                             meas::dirac(rational(-2)),
                                         f);
    for (auto const& c : vectors::rational_cases) {
        sets::interval<rational> const set = build<rational>(c.lower, c.upper);
        LEVER_TEST_CHECK(same(lambda(set), c.mass[0]) && same(first(set), c.mass[1]));
        LEVER_TEST_CHECK(same(second(set), c.mass[2]) && same(third(set), c.mass[3]));
    }

    // The union of two intervals: the library sums the μ of the pieces of the union, the reference
    // takes μ(A) + μ(B) − μ(A ∩ B).
    auto const mixture = 2 * meas::restriction(lambda, sets::interval<rational>(-1, 3)) + rational(1, 2) * meas::dirac(rational(1, 3));
    for (auto const& c : vectors::union_cases) {
        auto const both = build<rational>(c.a_lower, c.a_upper) | build<rational>(c.b_lower, c.b_upper);
        LEVER_TEST_CHECK(same(lambda(both), c.mass[0]) && same(mixture(both), c.mass[1]));
    }

    meas::counting_measure<integer> const counting;
    auto const mixed = meas::restriction(counting, sets::interval<integer>(0, 10)) + 3 * meas::dirac(integer(7));
    for (auto const& c : vectors::integer_cases) {
        sets::interval<integer> const set = build<integer>(c.lower, c.upper);
        LEVER_TEST_CHECK(same(counting(set), c.mass[0]) && same(mixed(set), c.mass[1]));
    }

    meas::counting_measure<int, integer> const ints;
    for (auto const& c : vectors::int_cases) {
        LEVER_TEST_CHECK(same(ints(build<int>(c.lower, c.upper)), c.mass));
    }
    return LEVER_TEST_RESULT();
}
