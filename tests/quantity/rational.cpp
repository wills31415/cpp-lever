// Physical quantities over lever::rational: exact physics, with order. The scalar still names the
// number type, rational(3) * si::metre (design/decisions.md S9, S7).
#include <lever/quantity.hpp>
#include <lever/rational.hpp>

#include <lever/algebra/conformance.hpp>

#include "../support/check.hpp"

#include <concepts>
#include <cstdint>

namespace dim = lever::dimensions;
namespace si = lever::si;

namespace {

using lever::rational;
using length = lever::quantity<dim::length, rational>;

template <class K>
concept scales_a_unit = requires(K k) { k * si::metre; };

// ½mv² for m = 3/2 kg and v = 4/3 m/s: 4/3 J, exactly, at compile time.
constexpr bool kinetic_energy_holds() {
    auto const m = rational(3, 2) * si::kilogram;
    auto const v = rational(4, 3) * si::metre / si::second;
    auto const e = rational(1, 2) * m * pow<2>(v);
    return e == rational(4, 3) * si::joule && (e / si::joule).value() == rational(4, 3);
}

length sample_length(std::uint64_t u) {
    return rational(static_cast<int>(u % 41) - 20, static_cast<int>(u / 41 % 9) + 1) * si::metre;
}

rational sample_scalar_q(std::uint64_t u) {
    return rational(static_cast<int>(u % 31) - 15, static_cast<int>(u / 31 % 7) + 1);
}

} // namespace

static_assert(std::same_as<decltype(rational(3) * si::metre / si::second), lever::quantity<dim::velocity, rational>>);
static_assert(lever::vector_space<length, rational> && std::totally_ordered<rational>);
// An int is still no field, and names no number type (an open question: design/decisions.md S7).
static_assert(scales_a_unit<rational> && !scales_a_unit<int>);
static_assert(kinetic_energy_holds());

int main() {
    auto const d = rational(3) * si::metre;
    auto const t = rational(2) * si::second;
    auto const v = d / t;
    LEVER_TEST_CHECK((v / (si::metre / si::second)).value() == rational(3, 2));
    LEVER_TEST_CHECK(v * t == d && 2 * d == d + d && d / 3 == rational(1) * si::metre);

    // Order within one dimension: ℚ has one.
    auto const e = lever::integer(7) / 3 * si::metre;
    LEVER_TEST_CHECK(d > e && e < d && e <= e && d >= e && d - e == rational(2, 3) * si::metre);

    // Powers with integer exponents, exact; negative ones through the division of ℚ.
    LEVER_TEST_CHECK((pow<-2>(t) / (si::hertz * si::hertz)).value() == rational(1, 4));
    LEVER_TEST_CHECK((pow<3>(d) / (si::metre * si::metre * si::metre)).value() == 27);

    // The opt-in (a line over ℚ) is covered by its conformance suite (design/decisions.md S2).
    auto const report = lever::conformance::check_vector_space<length, rational>(sample_length, sample_scalar_q);
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
    return LEVER_TEST_RESULT();
}
