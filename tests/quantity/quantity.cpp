// Physical quantities: dimensions with exact rational exponents; units with exact magnitudes; the
// number type first (int, double, a field), the unit in the type; conversions exact and implicit, or
// explicit; the refusals at compile time; the conformance suite of the opt-in.
#include <lever/quantity>

#include <lever/notions/algebra/conformance.hpp>

#include "../support/check.hpp"
#include "../support/modular.hpp"

#include <compare>
#include <concepts>
#include <cstdint>
#include <type_traits>

using namespace lever::literals;
namespace dim = lever::dimensions;
namespace si = lever::si;

namespace {

using gf7 = lever::test::modular<7>;

template <class A, class B>
concept addable = requires(A a, B b) {
    a + b;
    a - b;
};
template <class A, class B>
concept comparable = requires(A a, B b) { a == b; };
template <class A, class B>
concept ordered = requires(A a, B b) { a < b; };
template <lever::ratio y, class Q>
concept has_pow = requires(Q q) { lever::pow<y>(q); };
template <class Q, class V>
concept readable_in = requires(Q q, V v) { q.in(v); };
template <auto V, class Q>
concept castable = requires(Q q) { lever::cast<V>(q); };
template <auto V, class Q>
concept castable_approximately = requires(Q q) { lever::cast<V>(q, lever::approximate); };

using metres = lever::quantity<int, si::metre>;
using kilometres = lever::quantity<int, si::kilometre>;
using seconds = lever::quantity<int, si::second>;

// ½ m v² over Z/7Z: ½ · 2 kg · (3 m/s)² = 9 J ≡ 2 (mod 7), at compile time.
constexpr gf7 kinetic_energy_in_joules() {
    auto const m = gf7(2) * si::kilogram;
    auto const v = gf7(3) * si::metre / si::second;
    auto const e = gf7(1) / gf7(2) * m * lever::pow<2>(v);
    return lever::quantity<gf7, si::joule>(e).value();
}

lever::quantity<gf7, si::metre> sample_length(std::uint64_t u) { return gf7(static_cast<int>(u % 7)) * si::metre; }

// Any length and any speed, in any units and over any number types (lever::quantity_of).
constexpr auto duration(lever::quantity_of<dim::length> auto d, lever::quantity_of<dim::velocity> auto v) {
    return d / v;
}

} // namespace

// Dimensions: exponents are exact rationals, computed at compile time.
static_assert(dim::velocity == dim::length / dim::time);
static_assert(dim::force == dim::mass * dim::length / lever::pow<2>(dim::time));
static_assert(dim::energy == dim::force * dim::length && dim::power == dim::energy / dim::time);
static_assert(dim::area / dim::area == dim::dimensionless && dim::length != dim::time);
static_assert(lever::pow<1/2_q>(dim::area) == dim::length && lever::root<3>(dim::volume) == dim::length);
static_assert((dim::voltage / lever::root<2>(dim::frequency)).time == -5/2_q);

// Magnitudes: c · 10^e · π^k, normalized.
static_assert(lever::magnitude(1000) == lever::magnitude(1, 3) && lever::magnitude(lever::ratio(2, 5)) == lever::magnitude(4, -1));
static_assert(lever::magnitude(lever::ratio(1, 8)) == lever::magnitude(125, -3));
static_assert(lever::magnitude(60) * lever::magnitude(lever::ratio(1, 60)) == lever::magnitude(1));
static_assert(lever::magnitude(1000).is_integer() && !lever::magnitude(1, -3).is_integer() && lever::magnitude(1000).integer() == 1000);

// Units: dimensions and magnitudes multiply; prefixes are dimensionless units.
static_assert(si::newton == si::kilogram * si::metre / (si::second * si::second));
// Every derived unit of table 4 by its definition in base units (si.hpp writes their dimensions).
static_assert(si::pascal == si::newton / (si::metre * si::metre) && si::coulomb == si::ampere * si::second);
static_assert(si::volt == si::watt / si::ampere && si::farad == si::coulomb / si::volt && si::ohm == si::volt / si::ampere);
static_assert(si::siemens == si::ampere / si::volt && si::weber == si::volt * si::second);
static_assert(si::tesla == si::weber / (si::metre * si::metre) && si::henry == si::weber / si::ampere);
static_assert(si::lumen == si::candela * si::steradian && si::lux == si::lumen / (si::metre * si::metre));
static_assert(si::hertz == si::one / si::second && si::gray == si::joule / si::kilogram && si::katal == si::mole / si::second);
static_assert(si::steradian == (si::metre * si::metre) / (si::metre * si::metre));
static_assert(si::kilometre == si::kilo * si::metre && si::nanosecond == si::nano * si::second && si::kilowatt == si::kilo * si::watt);
static_assert(si::joule == si::newton * si::metre && si::watt == si::joule / si::second);
static_assert(si::kilo * si::metre == si::kilometre && si::milli * si::kilogram == si::gram);
static_assert(si::hertz == si::becquerel && si::gray == si::sievert);   // the same unit (no kinds yet, S47)
static_assert(si::radian == si::one && si::kilometre.magnitude == lever::magnitude(1, 3));
static_assert((si::degree / si::radian).magnitude == lever::magnitude(lever::ratio(1, 180), 0, 1));
static_assert((si::hour / si::minute).magnitude == lever::magnitude(60));
static_assert((si::litre / (si::metre * si::metre * si::metre)).magnitude == lever::magnitude(1, -3));
static_assert(si::electronvolt.magnitude == lever::magnitude(1602176634, -28));
static_assert(lever::pow<2>(si::kilometre) == si::mega * si::metre * si::metre);
static_assert(si::brochure_edition == 9 && si::brochure_year == 2019);

// The number type first: 3 * metre is over int, 3.0 * metre over double (S36, S47).
static_assert(std::same_as<decltype(3 * si::metre), metres>);
static_assert(std::same_as<decltype(3.0 * si::metre / si::second), lever::quantity<double, si::metre / si::second>>);
static_assert(std::regular<metres> && !lever::vector_space<metres, int>);
static_assert(lever::vector_space<lever::quantity<gf7, si::metre>, gf7>);

// One dimension only: sum, difference and comparison; across units, in the common unit.
static_assert(addable<metres, kilometres> && !addable<metres, seconds> && !addable<metres, int>);
static_assert(comparable<metres, kilometres> && !comparable<metres, seconds>);
static_assert(std::same_as<decltype(kilometres() + metres()), metres>);
static_assert(std::same_as<decltype(lever::quantity<int, si::minute>() + seconds()), seconds>);
static_assert(std::same_as<decltype(lever::quantity<int, si::hour>() + lever::quantity<int, si::minute>()),
                           lever::quantity<int, si::minute>>);
static_assert(ordered<metres, kilometres> && !ordered<lever::quantity<gf7, si::metre>, lever::quantity<gf7, si::metre>>);
// Units with different powers of π have no common exact unit: degrees and radians do not add.
static_assert(!addable<lever::quantity<double, si::degree>, lever::quantity<double, si::radian>>);

// Implicit conversions are the exact ones (S47).
static_assert(std::is_convertible_v<kilometres, metres> && !std::is_convertible_v<metres, kilometres>);
static_assert(std::is_convertible_v<lever::quantity<double, si::metre>, lever::quantity<double, si::kilometre>>);
static_assert(!std::is_convertible_v<lever::quantity<double, si::electronvolt>, lever::quantity<double, si::joule>>);
static_assert(!std::is_convertible_v<lever::quantity<double, si::degree>, lever::quantity<double, si::radian>>);
static_assert(std::is_convertible_v<lever::quantity<int, si::metre>, lever::quantity<double, si::metre>>);
static_assert(!std::is_convertible_v<lever::quantity<double, si::metre>, lever::quantity<int, si::metre>>);
static_assert(!std::is_convertible_v<metres, seconds>);
static_assert(readable_in<kilometres, decltype(si::metre)> && !readable_in<metres, decltype(si::kilometre)>);
// Explicit conversions: truncated for integers; approximate for floating-point with any factor.
static_assert(castable<si::kilometre, metres> && !castable<si::second, metres>);
static_assert(castable_approximately<si::radian, lever::quantity<double, si::degree>> &&
              !castable_approximately<si::radian, lever::quantity<int, si::degree>>);

// Powers: integer exponents only.
static_assert(has_pow<2, metres> && has_pow<-1, lever::quantity<double, si::second>> && !has_pow<1/2_q, metres>);
static_assert(std::same_as<decltype(lever::pow<2>(metres())), lever::quantity<int, si::metre * si::metre>>);

// Constant evaluation.
static_assert(kinetic_energy_in_joules() == gf7(2));
static_assert((3 * si::kilometre + 500 * si::metre).value() == 3500);
static_assert(lever::cast<si::kilometre>(1999 * si::metre).value() == 1 && lever::cast<si::kilometre>(-1999 * si::metre).value() == -1);
static_assert(lever::cast<si::hour>(90 * si::minute).value() == 1);

// quantity_of<D>: the dimension, whatever the unit and the number type.
static_assert(lever::quantity_of<metres, dim::length> && lever::quantity_of<kilometres const&, dim::length> &&
              lever::quantity_of<lever::quantity<double, si::astronomical_unit>, dim::length>);
static_assert(!lever::quantity_of<seconds, dim::length> && !lever::quantity_of<int, dim::length> &&
              !lever::quantity_of<double, dim::dimensionless>);
static_assert(duration(3 * si::kilometre, 1.5 * si::metre / si::second).in(si::second) == 2000.0);

// The order is <=>, of the value type's category, in the common unit.
static_assert(std::same_as<decltype(metres{} <=> kilometres{}), std::strong_ordering>);
static_assert(std::same_as<decltype((1.0 * si::metre) <=> (1 * si::kilometre)), std::partial_ordering>);
static_assert((3 * si::kilometre <=> 3000 * si::metre) == 0 && (1 * si::hour <=> 59 * si::minute) > 0);

int main() {
    // The value is the number of units of the type; in() reads it in another unit, exactly.
    kilometres const a = 3 * si::kilometre;
    metres const b = a;
    LEVER_TEST_CHECK(b.value() == 3000 && a.in(si::metre) == 3000 && a == b && b == 3 * si::kilometre);
    LEVER_TEST_CHECK(a < 3001 * si::metre && 2999 * si::metre < a);

    // Products and quotients combine units; scalars on both sides.
    auto const v = (6 * si::metre) / (2 * si::second);
    LEVER_TEST_CHECK(v.value() == 3 && v * (2 * si::second) == 6 * si::metre);
    LEVER_TEST_CHECK(2 * b == b + b && b * 2 == b + b && b / 3 == 1000 * si::metre && -b == b * -1);
    LEVER_TEST_CHECK((1.0 / (2.0 * si::second)) == 0.5 * si::hertz);
    LEVER_TEST_CHECK(lever::pow<3>(2 * si::metre).value() == 8 && lever::pow<-1>(2.0 * si::second) == 0.5 * si::hertz);

    // Mixed units: 2 h + 30 min = 150 min; 1 day in seconds.
    LEVER_TEST_CHECK((2 * si::hour + 30 * si::minute).value() == 150);
    LEVER_TEST_CHECK((1 * si::day).in(si::second) == 86400);

    // Over double: a conversion by an integer factor, or the inverse of one, is one correctly rounded
    // operation.
    lever::quantity<double, si::kilometre> const k = 1234.5 * si::metre;
    LEVER_TEST_CHECK(k.value() == 1234.5 / 1000.0);
    LEVER_TEST_CHECK(lever::quantity<double, si::metre>(0.1 * si::kilometre).value() == 0.1 * 1000.0);

    // Approximate conversions: 180° = π rad (the double nearest π), 1 eV in joules, 1″ in radians.
    LEVER_TEST_CHECK(lever::cast<si::radian>(180.0 * si::degree, lever::approximate).value() == 0x1.921fb54442d18p+1);
    LEVER_TEST_CHECK(lever::cast<si::joule>(1.0 * si::electronvolt, lever::approximate).value() == 1.602176634e-19);
    double const arcsecond = lever::cast<si::radian>(1.0 * si::arcsecond, lever::approximate).value();
    LEVER_TEST_CHECK(arcsecond == 4.84813681109535993589914102357947975956e-6); // π/648000, rounded once

    // A module: a velocity vector holds one unit for all its components (S36).
    auto const w = (gf7(3) * si::metre) / (gf7(2) * si::second);
    LEVER_TEST_CHECK(w * (gf7(2) * si::second) == gf7(3) * si::metre);

    // The opt-in (a line over K) is covered by its conformance suite (design/decisions.md S2).
    auto const report = lever::conformance::check_vector_space<lever::quantity<gf7, si::metre>, gf7>(
        sample_length, lever::test::sample_modular<7>);
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
    return LEVER_TEST_RESULT();
}
