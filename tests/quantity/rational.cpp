// Physical quantities over lever::rational: exact physics with order, and every conversion with a
// rational factor exact and implicit (km → m and m → km, minutes and hours, eV → J); a vector of ℚ³ as
// the value of a velocity (S36: the unit outside).
#include <lever/linear_algebra>
#include <lever/quantity>
#include <lever/rational>

#include <lever/notions/algebra/conformance.hpp>

#include "../support/check.hpp"

#include <concepts>
#include <cstdint>

namespace si = lever::si;

namespace {

using lever::rational;
using length = lever::quantity<rational, si::metre>;

// ½mv² for m = 3/2 kg and v = 4/3 m/s: 4/3 J, exactly, at compile time.
constexpr bool kinetic_energy_holds() {
    auto const m = rational(3, 2) * si::kilogram;
    auto const v = rational(4, 3) * si::metre / si::second;
    auto const e = rational(1, 2) * m * lever::pow<2>(v);
    return e == rational(4, 3) * si::joule && lever::quantity<rational, si::joule>(e).value() == rational(4, 3);
}

length sample_length(std::uint64_t u) {
    return rational(static_cast<int>(u % 41) - 20, static_cast<int>(u / 41 % 9) + 1) * si::metre;
}

rational sample_scalar(std::uint64_t u) {
    return rational(static_cast<int>(u % 31) - 15, static_cast<int>(u / 31 % 7) + 1);
}

} // namespace

static_assert(lever::vector_space<length, rational> && std::totally_ordered<rational>);
static_assert(std::is_convertible_v<length, lever::quantity<rational, si::kilometre>>);  // a field: any rational factor
static_assert(std::is_convertible_v<lever::quantity<rational, si::electronvolt>, lever::quantity<rational, si::joule>>);
static_assert(!std::is_convertible_v<lever::quantity<rational, si::degree>, lever::quantity<rational, si::radian>>); // π ∉ ℚ
static_assert(kinetic_energy_holds());

int main() {
    auto const d = rational(3) * si::metre;
    auto const t = rational(2) * si::second;
    auto const v = d / t;
    LEVER_TEST_CHECK(v.value() == rational(3, 2) && v * t == d && 2 * d == d + d && d / 3 == rational(1) * si::metre);

    // Order within one dimension: ℚ has one; across units, compared in the common unit.
    auto const e = lever::integer(7) / 3 * si::metre;
    LEVER_TEST_CHECK(d > e && e < d && e <= e && d >= e && d - e == rational(2, 3) * si::metre);
    LEVER_TEST_CHECK(rational(1, 2) * si::kilometre == 500 * si::metre);

    // Conversions with rational factors, exact both ways.
    lever::quantity<rational, si::kilometre> const k = rational(1234) * si::metre;
    LEVER_TEST_CHECK(k.value() == rational(1234, 1000) && k.in(si::metre) == 1234);
    LEVER_TEST_CHECK((rational(90) * si::minute).in(si::hour) == rational(3, 2));
    LEVER_TEST_CHECK((rational(1) * si::electronvolt).in(si::joule) == rational(1602176634, 1) / lever::pow(lever::integer(10), 28));

    // Powers with integer exponents, exact; negative ones through the division of ℚ.
    LEVER_TEST_CHECK(lever::pow<-2>(t).value() == rational(1, 4) && lever::pow<3>(d).value() == 27);

    // A velocity whose value is a vector of ℚ³: the unit applies to the whole vector.
    using velocity = lever::quantity<lever::vector<rational, 3>, si::metre / si::second>;
    velocity const u(lever::vector<rational, 3>{1, 2, 3});
    auto const displacement = u * (rational(2) * si::second);
    LEVER_TEST_CHECK(displacement.value() == (lever::vector<rational, 3>{2, 4, 6}));
    LEVER_TEST_CHECK((u + u).value() == 2 * u.value());

    // The opt-in (a line over ℚ) is covered by its conformance suite (design/decisions.md S2).
    auto const report = lever::conformance::check_vector_space<length, rational>(sample_length, sample_scalar);
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
    return LEVER_TEST_RESULT();
}
