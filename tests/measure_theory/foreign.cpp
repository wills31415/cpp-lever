// Measures whose masses and points are of a type of a user (tests/support/foreign.hpp): an ordered
// field of exact fractions that the library has never seen. Lebesgue's measure, Dirac's, the
// counting measure with foreign masses, their constructions, and the conformance suite of a measure.
#include <lever/measure_theory>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/foreign.hpp"

#include <cstdint>

namespace {

namespace sets = lever::sets;
namespace meas = lever::measure_theory;
using foreign::fraction;
using sets::open;
using line = sets::interval<fraction>;
using mass = meas::extended_nonnegative<fraction>;

static_assert(meas::mass_ring<fraction> && meas::ordered_field<fraction>);
static_assert(!meas::mass_ring<foreign::gf7>);                     // masses are ordered: 𝔽₇ is not

line draw_line(std::uint64_t u) {
    fraction const a = foreign::draw_fraction(u), b = foreign::draw_fraction(lever::mix(u, 1));
    return (u >> 20) % 2 == 0 ? line(a, b) : line(open(a), b);
}

template <class M>
bool holds(M const& mu) {
    return lever::test::failure(lever::conformance::check_measure(mu, draw_line, foreign::draw_fraction, {.cases = 500})).empty();
}

} // namespace

int main() {
    // [0, +∞] over the foreign field.
    mass const half = fraction(1, 2), infinite = sets::infinity;
    LEVER_TEST_CHECK(half + half == mass(fraction(1)) && half + infinite == infinite && mass() * infinite == mass());
    LEVER_TEST_CHECK(half < infinite && half.value() == fraction(1, 2) && !infinite.is_finite());

    auto const lambda = meas::lebesgue<fraction>;
    LEVER_TEST_CHECK(lambda(line(open(fraction(-1)), fraction(1, 2))) == mass(fraction(3, 2)));
    LEVER_TEST_CHECK(lambda(line(fraction(0), sets::infinity)) == infinite && lambda(line(fraction(3), fraction(1))) == mass());
    auto const point = meas::dirac(fraction(1, 3));
    LEVER_TEST_CHECK(point(line(fraction(0), fraction(1))) == mass(fraction(1)) && meas::total_mass(point) == mass(fraction(1)));
    LEVER_TEST_CHECK(point(line(open(fraction(1, 3)), fraction(1))) == mass());
    // The integers of an interval, counted with foreign masses.
    meas::counting_measure<int, fraction> const counting;
    LEVER_TEST_CHECK(counting(sets::interval<int>(open(0), 10)) == meas::extended_nonnegative<fraction>(fraction(10)));

    // The constructions: ½λ + δ₀, a restriction, the image by x ↦ −3x + ½ (f#λ = λ/3).
    auto const mu = fraction(1, 2) * lambda + meas::dirac(fraction(0));
    LEVER_TEST_CHECK(mu(line(fraction(-1), fraction(1))) == mass(fraction(2)));
    auto const on_unit = meas::restriction(lambda, line(fraction(0), fraction(1)));
    LEVER_TEST_CHECK(on_unit(line(fraction(-5), fraction(1, 4))) == mass(fraction(1, 4)) && meas::total_mass(on_unit) == mass(fraction(1)));
    meas::affine_map<fraction> const f(fraction(-3), fraction(1, 2));
    auto const image = meas::pushforward(lambda, f);
    LEVER_TEST_CHECK(image(line(fraction(0), fraction(3))) == mass(fraction(1)));

    LEVER_TEST_CHECK(holds(lambda) && holds(point) && holds(mu) && holds(on_unit) && holds(image));
    LEVER_TEST_CHECK(holds(meas::pushforward(on_unit + fraction(2) * meas::dirac(fraction(1, 2)), f)));
    return LEVER_TEST_RESULT();
}
