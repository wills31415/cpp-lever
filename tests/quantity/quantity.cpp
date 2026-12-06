// Physical quantities: dimensions with exact rational exponents, units, quantities over a field,
// the refusals at compile time, and the conformance suite of the opt-in.
#include <lever/quantity.hpp>

#include <lever/algebra/conformance.hpp>

#include "../support/check.hpp"
#include "../support/modular.hpp"

#include <concepts>
#include <cstdint>
#include <type_traits>

using namespace lever::literals;
namespace dim = lever::dimensions;
namespace si = lever::si;

namespace quantity_test {

// A toy ordered field for the order of quantities: fractions of small integers, exact as long as
// the values stay small (the tests' do). Declared a field by explicit opt-in, as a test type.
struct fraction {
    using lever_structure = lever::structures::field;
    std::int64_t p = 0, q = 1;

    constexpr fraction() = default;
    constexpr fraction(int n) : p(n) {}
    constexpr fraction(std::int64_t n, std::int64_t d) : p(n), q(d) {
        if (q < 0) p = -p, q = -q;
        for (std::int64_t a = p < 0 ? -p : p, b = q; b != 0;) {
            std::int64_t const r = a % b;
            a = b;
            b = r;
            if (b == 0) p /= a, q /= a;
        }
    }

    friend constexpr fraction operator+(fraction a, fraction b) { return {a.p * b.q + b.p * a.q, a.q * b.q}; }
    friend constexpr fraction operator-(fraction a, fraction b) { return {a.p * b.q - b.p * a.q, a.q * b.q}; }
    friend constexpr fraction operator-(fraction a) { return {-a.p, a.q}; }
    friend constexpr fraction operator*(fraction a, fraction b) { return {a.p * b.p, a.q * b.q}; }
    friend constexpr fraction operator/(fraction a, fraction b) { return {a.p * b.q, a.q * b.p}; }
    friend constexpr bool operator==(fraction, fraction) = default;
    friend constexpr bool operator<(fraction a, fraction b) { return a.p * b.q < b.p * a.q; }
    friend constexpr bool operator>(fraction a, fraction b) { return b < a; }
    friend constexpr bool operator<=(fraction a, fraction b) { return !(b < a); }
    friend constexpr bool operator>=(fraction a, fraction b) { return !(a < b); }
};

// Small fractions, n/d with |n| < 8 and 0 < d < 8: the conformance suite stays far from overflow.
inline fraction sample_fraction(std::uint64_t u) {
    return {static_cast<std::int64_t>(u % 15) - 7, static_cast<std::int64_t>(u / 15 % 7) + 1};
}

} // namespace quantity_test

using quantity_test::fraction;

namespace {

using gf7 = lever::test::modular<7>;

using length = lever::quantity<dim::length, gf7>;
using duration = lever::quantity<dim::time, gf7>;

// Sum and difference exist only within one dimension; the requires-expressions say so.
template <class A, class B>
concept addable = requires(A a, B b) {
    a + b;
    a - b;
};

template <class A, class B>
concept comparable = requires(A a, B b) { a == b; };

template <class A, class B>
concept ordered = requires(A a, B b) { a < b; };

// The scalar of `k * unit` is a field: an int is refused, a field element is accepted.
template <class K>
concept scales_a_unit = requires(K k) { k * si::metre; };

// The value of a quantity is read for a dimensionless one only.
template <class Q>
concept has_value = requires(Q q) { q.value(); };

// pow<y>(q) exists when the value of x^y lies in K: integer exponents only.
template <lever::ratio y, class Q>
concept has_pow = requires(Q q) { lever::pow<y>(q); };

// Every operation is constexpr: a computation of physics at compile time, in Z/7Z.
constexpr gf7 kinetic_energy_in_joules() {
    auto const m = gf7(2) * si::kilogram;
    auto const v = gf7(3) * si::metre / si::second;
    auto const e = gf7(1) / gf7(2) * m * pow<2>(v); // ½mv² = 9 J ≡ 2 (mod 7)
    return (e / si::joule).value();
}

length sample_length(std::uint64_t u) { return gf7(static_cast<int>(u % 7)) * si::metre; }

} // namespace

// Dimensions: exponents are exact rationals, computed at compile time.
static_assert(dim::velocity == dim::length / dim::time);
static_assert(dim::force == dim::mass * dim::length / lever::pow<2>(dim::time));
static_assert(dim::energy == dim::force * dim::length && dim::power == dim::energy / dim::time);
static_assert(dim::area / dim::area == dim::dimensionless && dim::length != dim::time);
static_assert(lever::dimension{} == dim::dimensionless && dim::frequency == lever::pow<-1>(dim::time));
static_assert(dim::force.mass == 1 && dim::force.length == 1 && dim::force.time == -2 && dim::force.current == 0);
// Rational exponents: roots of dimensions, exact.
static_assert(lever::pow<1/2_q>(dim::area) == dim::length && lever::root<2>(dim::area) == dim::length);
static_assert(lever::root<3>(dim::volume) == dim::length && lever::pow<3/2_q>(dim::area) == dim::volume);
static_assert(lever::pow<1/2_q>(dim::length).length == 1/2_q && lever::pow<0>(dim::force) == dim::dimensionless);
static_assert(lever::pow<1/3_q>(lever::pow<1/2_q>(dim::length)) == lever::root<6>(dim::length));
static_assert(lever::pow<2/3_q>(dim::length) * lever::pow<1/3_q>(dim::length) == dim::length);
// The noise spectral density of a voltage: V/√Hz, a half-integer exponent of time.
static_assert((dim::voltage / lever::root<2>(dim::frequency)).time == -5/2_q);

// Units: constants whose products and quotients follow their dimensions.
static_assert(std::same_as<decltype(si::metre / si::second), lever::unit<dim::velocity>>);
static_assert(si::newton == si::kilogram * si::metre / (si::second * si::second));
static_assert(si::joule == si::newton * si::metre && si::watt == si::joule / si::second);
static_assert(si::volt == si::watt / si::ampere && si::ohm == si::volt / si::ampere);
static_assert(si::coulomb == si::ampere * si::second && si::pascal == si::newton / (si::metre * si::metre));
static_assert(std::same_as<std::remove_cv_t<decltype(si::hertz)>, lever::unit<dim::frequency>>);
static_assert(si::brochure_edition == 9 && si::brochure_year == 2019);

// A quantity is K · unit, K deduced from the scalar; an int is no field.
static_assert(std::same_as<decltype(gf7(3) * si::metre / si::second), lever::quantity<dim::velocity, gf7>>);
static_assert(scales_a_unit<gf7> && !scales_a_unit<int> && !scales_a_unit<double>);
static_assert(std::regular<length> && lever::vector_space<length, gf7>);
// No quantity over a type that is not a field.
static_assert(!lever::field<int> && !lever::field<double>);

// Sum, difference and comparison within one dimension only (charter §4.4: detected at compile time).
static_assert(addable<length, length> && !addable<length, duration> && !addable<duration, length>);
static_assert(comparable<length, length> && !comparable<length, duration>);
static_assert(!addable<length, gf7> && !addable<lever::quantity<dim::dimensionless, gf7>, gf7>);
// Order only where K has one: Z/7Z has none.
static_assert(!ordered<length, length> && ordered<lever::quantity<dim::length, fraction>, lever::quantity<dim::length, fraction>>);
static_assert(!ordered<lever::quantity<dim::length, fraction>, lever::quantity<dim::time, fraction>>);

// A value only for a dimensionless quantity, that is through a unit.
static_assert(!has_value<length> && has_value<decltype(length() / si::metre)>);

// Powers: integer exponents are exact in K; a root is refused, its dimension is not.
static_assert(has_pow<2, length> && has_pow<-1, length> && has_pow<4/2_q, length>);
static_assert(!has_pow<1/2_q, length> && !has_pow<1/3_q, length>);
static_assert(std::same_as<decltype(lever::pow<2>(length())), lever::quantity<dim::area, gf7>>);
static_assert(std::same_as<decltype(lever::pow<-1>(duration())), lever::quantity<dim::frequency, gf7>>);

// Constant evaluation: ½ · 2 kg · (3 m/s)² = 9 J ≡ 2 in Z/7Z.
static_assert(kinetic_energy_in_joules() == gf7(2));
static_assert((gf7(3) * si::metre + gf7(5) * si::metre) / si::metre == gf7(1) * (si::metre / si::metre));

int main() {
    // K · unit, and the value read through the unit.
    length const d = gf7(3) * si::metre;
    duration const t = gf7(2) * si::second;
    LEVER_TEST_CHECK((d / si::metre).value() == gf7(3) && (t / si::second).value() == gf7(2));
    LEVER_TEST_CHECK((length() / si::metre).value() == gf7(0));

    // Sum and difference within one dimension; product and quotient combine dimensions.
    LEVER_TEST_CHECK((d + d) / si::metre == gf7(6) * (si::metre / si::metre));
    LEVER_TEST_CHECK(((d - gf7(5) * si::metre) / si::metre).value() == gf7(5)); // 3 − 5 ≡ 5
    LEVER_TEST_CHECK(((-d) / si::metre).value() == gf7(4));
    auto const v = d / t;
    static_assert(std::same_as<decltype(v), lever::quantity<dim::velocity, gf7> const>);
    LEVER_TEST_CHECK((v / (si::metre / si::second)).value() == gf7(3) / gf7(2));
    LEVER_TEST_CHECK(v * t == d);
    LEVER_TEST_CHECK(((d * d) / (si::metre * si::metre)).value() == gf7(2)); // 9 ≡ 2

    // Scalar multiplication on both sides, division by a scalar; an int converts to K, as in K.
    LEVER_TEST_CHECK(gf7(2) * d == d * gf7(2) && 2 * d == gf7(2) * d && (d * gf7(2)) / gf7(2) == d);
    LEVER_TEST_CHECK(((gf7(1) / t) * si::second).value() == gf7(4)); // 1/2 ≡ 4
    LEVER_TEST_CHECK(gf7(1) / si::second == gf7(1) * si::hertz);

    // Derived units: 2 kg · 3 m / (1 s)² = 6 N.
    auto const f = gf7(2) * si::kilogram * (gf7(3) * si::metre) / pow<2>(gf7(1) * si::second);
    LEVER_TEST_CHECK(f == gf7(6) * si::newton);
    LEVER_TEST_CHECK((f * d / si::joule).value() == gf7(4)); // 6 · 3 = 18 ≡ 4

    // Powers: integer exponents, negative ones through K's division.
    LEVER_TEST_CHECK((pow<3>(d) / (si::metre * si::metre * si::metre)).value() == gf7(6)); // 27 ≡ 6
    LEVER_TEST_CHECK((pow<-1>(t) / si::hertz).value() == gf7(4));
    LEVER_TEST_CHECK((pow<0>(d)).value() == gf7(1) && pow<1>(d) == d && pow<-2>(t) * pow<2>(t) == gf7(1) * (si::second / si::second));

    // Order within one dimension, over an ordered field.
    auto const a = fraction(1, 2) * si::metre;
    auto const b = fraction(2, 3) * si::metre;
    LEVER_TEST_CHECK(a < b && b > a && a <= a && a >= a && !(b < a) && a != b);
    LEVER_TEST_CHECK((a + b) / si::metre == fraction(7, 6) * (si::metre / si::metre));

    // The toy ordered field is a field by its conformance suite too.
    auto const field_report = lever::conformance::check_field<fraction>(quantity_test::sample_fraction);
    LEVER_TEST_CHECK(field_report.passed);

    // The opt-in (a line over K) is covered by its conformance suite (design/decisions.md S2).
    auto const report = lever::conformance::check_vector_space<length, gf7>(sample_length, lever::test::sample_modular<7>);
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
    return LEVER_TEST_RESULT();
}
