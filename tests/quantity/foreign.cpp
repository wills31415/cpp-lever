// Quantities whose number type is of a user (tests/support/foreign.hpp): 𝔽₇, which has no order,
// and an ordered field of exact fractions, neither known to the library. The operations follow the
// number type's; a field gives exact conversions between units, an order gives the comparisons.
#include <lever/quantity>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/foreign.hpp"

#include <cstdint>

namespace {

namespace si = lever::si;
using foreign::fraction;
using foreign::gf7;

template <class A, class B>
concept ordered = requires(A a, B b) { a < b; };
static_assert(lever::vector_space<lever::quantity<gf7, si::metre>, gf7>);
static_assert(lever::vector_space<lever::quantity<fraction, si::second>, fraction>);
static_assert(ordered<lever::quantity<fraction, si::metre>, lever::quantity<fraction, si::kilometre>>);
static_assert(!ordered<lever::quantity<gf7, si::metre>, lever::quantity<gf7, si::metre>>);        // 𝔽₇ has no order
static_assert(lever::quantity_of<lever::quantity<fraction, si::kilometre>, lever::dimensions::length>);

// ½ m v² over 𝔽₇, in joules: ½ · 2 · 3² = 9 = 2.
constexpr gf7 kinetic_energy() {
    auto const m = gf7(2) * si::kilogram;
    auto const v = gf7(3) * si::metre / si::second;
    return lever::quantity<gf7, si::joule>(gf7(1) / gf7(2) * m * lever::pow<2>(v)).value();
}
static_assert(kinetic_energy() == gf7(2));

} // namespace

int main() {
    // Over the ordered field: sums in the common unit, exact conversions, comparisons across units.
    auto const a = fraction(3) * si::kilometre;
    auto const d = a + fraction(500) * si::metre;
    LEVER_TEST_CHECK(d == fraction(3500) * si::metre && d.in(si::kilometre) == fraction(7, 2));
    lever::quantity<fraction, si::kilometre> const back = fraction(1500) * si::metre;        // ÷ 1000, exact in a field
    LEVER_TEST_CHECK(back.value() == fraction(3, 2) && back < fraction(1600) * si::metre && back > fraction(1) * si::kilometre);
    auto const speed = (fraction(90) * si::kilometre) / (fraction(1) * si::hour);
    LEVER_TEST_CHECK(speed.in(si::metre / si::second) == fraction(25));
    auto const energy = fraction(1, 2) * (fraction(3) * si::kilogram) * lever::pow<2>(fraction(4) * si::metre / si::second);
    LEVER_TEST_CHECK(energy.in(si::kilojoule) == fraction(3, 125));
    LEVER_TEST_CHECK(lever::cast<si::minute>(fraction(90) * si::second).value() == fraction(3, 2));

    // Over 𝔽₇: the same algebra, with the field's arithmetic (1000 = 6 mod 7).
    auto const w = (gf7(3) * si::metre) / (gf7(2) * si::second);
    LEVER_TEST_CHECK(w * (gf7(2) * si::second) == gf7(3) * si::metre);
    LEVER_TEST_CHECK((gf7(1) * si::kilometre).in(si::metre) == gf7(6));

    // A factor that fits in no int: one astronomical unit times one hour is 538 552 334 520 000 m·s.
    // These types take an int and nothing wider, which is all that a field promises: the factor is
    // rebuilt with their operations, never narrowed (538 552 334 520 000 = 3 mod 7).
    auto const wide = si::astronomical_unit * si::hour;
    LEVER_TEST_CHECK((fraction(1) * wide).in(si::metre * si::second) == fraction(538'552'334'520'000, 1));
    LEVER_TEST_CHECK((gf7(1) * wide).in(si::metre * si::second) == gf7(3));
    LEVER_TEST_CHECK((fraction(538'552'334'520'000, 1) * (si::metre * si::second)).in(wide) == fraction(1));

    LEVER_TEST_CHECK(lever::test::failure(lever::conformance::check_vector_space<lever::quantity<gf7, si::metre>, gf7>(
        [](std::uint64_t u) { return foreign::draw_gf7(u) * si::metre; }, foreign::draw_gf7)).empty());
    LEVER_TEST_CHECK(lever::test::failure(lever::conformance::check_vector_space<lever::quantity<fraction, si::second>, fraction>(
        [](std::uint64_t u) { return foreign::draw_fraction(u) * si::second; }, foreign::draw_fraction, {.cases = 64})).empty());
    return LEVER_TEST_RESULT();
}
