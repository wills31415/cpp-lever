// The product measure and the power (lever::measure_theory::product, power): the measure of a product
// of sets is the product of the measures of the factors; one notion — the power is a product, the
// product is associative, a product of sets is measured however it is written —; 0 · ∞ = 0; the
// constructions over a product; the joint law of two exact laws; against the reference vectors
// (the points of ℤ² counted one by one), and by the conformance suite on rectangles; constant
// evaluation.
#include <lever/integer>
#include <lever/measure_theory>
#include <lever/notions/integer/text.hpp>
#include <lever/notions/rational/text.hpp>
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "vectors.hpp"

#include <array>
#include <concepts>
#include <cstdint>
#include <string>
#include <tuple>

namespace {

namespace sets = lever::sets;
namespace meas = lever::measure_theory;
namespace vectors = lever::test::measure_vectors;
using lever::integer;
using lever::rational;
using line = sets::interval<rational>;
using grid = sets::interval<int>;
using mass = meas::extended_nonnegative<rational>;

inline constexpr auto lambda = meas::lebesgue<rational>;
inline constexpr meas::counting_measure<int, rational> points{};

// A product measure is a measure, on the products of the sets of its factors.
using area_type = decltype(meas::product(lambda, lambda));
static_assert(meas::measure<area_type> && std::same_as<area_type::set_type, decltype(sets::product(line(), line()))>);
static_assert(meas::measure<decltype(meas::power<3>(lambda))>);
static_assert(std::same_as<decltype(meas::power<3>(lambda))::set_type, decltype(sets::power<3>(line()))>);
static_assert(meas::measure<decltype(meas::product(lambda, points))>);                       // on ℚ × ℤ
// One notion: the product is associative, and of one measure it is that measure.
static_assert(std::same_as<decltype(meas::product(meas::product(lambda, points), lambda)), decltype(meas::product(lambda, points, lambda))>);
static_assert(std::same_as<decltype(meas::product(lambda, meas::product(points, lambda))), decltype(meas::product(lambda, points, lambda))>);
static_assert(std::same_as<decltype(meas::product(lambda)), std::remove_const_t<decltype(lambda)>>);
static_assert(std::same_as<decltype(meas::power<1>(lambda)), std::remove_const_t<decltype(lambda)>>);
static_assert(std::same_as<decltype(meas::power<2>(meas::product(lambda, points))), decltype(meas::product(lambda, points, lambda, points))>);

constexpr bool in_constant_evaluation() {
    auto const area = meas::product(lambda, lambda);
    auto const volume = meas::power<3>(lambda);
    auto const written_out = meas::product(lambda, lambda, lambda);
    line const i(0, 2), j(0, 3), k(1, rational(3, 2));
    auto const delta = meas::dirac(rational(0));
    return area(sets::product(i, j)) == mass(6) && volume(sets::power<3>(i)) == mass(8) && volume(sets::product(i, j, k)) == mass(3) &&
           // the power is a product: the same masses, on a product of sets however it is written
           written_out(sets::power<3>(i)) == mass(8) && written_out(sets::product(i, j, k)) == volume(sets::product(i, j, k)) &&
           meas::power<2>(lambda)(sets::product(i, j)) == area(sets::product(i, j)) &&
           // the empty set, and a set that one factor does not see: 0 · ∞ = 0
           area(sets::product(i, line())) == mass() && area(decltype(sets::product(i, j))()) == mass() &&
           meas::product(lambda, delta)(sets::product(line::entire(), line(1, 2))) == mass() &&
           !meas::product(lambda, delta)(sets::product(line::entire(), line(-1, 1))).is_finite() &&
           meas::product(lambda, delta)(sets::product(i, line(-1, 1))) == mass(2) &&
           // the whole space
           !meas::total_mass(area).is_finite() && meas::total_mass(meas::product(delta, meas::dirac(rational(5)))) == mass(1) &&
           // a product of measures of different families: λ ⊗ (the counting measure of ℤ)
           meas::product(lambda, points)(sets::product(i, grid(0, 4))) == mass(10);
}
static_assert(in_constant_evaluation());

line draw_line(std::uint64_t u) {
    static constexpr int pool[8] = {-3, -1, 0, 1, 2, 4, 5, 7};
    rational const low = rational(pool[u % 8], 2), high = rational(pool[u / 8 % 8], 3);
    switch (u / 64 % 5) {
    case 0:
        return {low, high};
    case 1:
        return {sets::open(low), high};
    case 2:
        return {low, sets::open(high)};
    case 3:
        return {-sets::infinity, high};
    default:
        return {low, sets::infinity};
    }
}
grid draw_grid(std::uint64_t u) {
    int const low = int(u % 9) - 4, high = int(u / 9 % 9) - 4;
    return u / 81 % 6 == 0 ? grid(low, sets::infinity) : grid(low, high);
}

template <class M, class Draw>
std::string check(M const& mu, Draw draw) {
    auto const report = lever::conformance::check_measure(mu, draw, {.cases = 1500});
    return report.passed && report.cases == 1500 ? std::string() : lever::test::failure(report);
}

// A set function that is no measure: the square of the area.
struct squared_area : meas::additive_extension {
    using meas::additive_extension::operator();
    using set_type = area_type::set_type;
    using mass_type = rational;
    mass operator()(set_type const& set) const {
        mass const a = meas::product(lambda, lambda)(set);
        return a * a;
    }
};

rational parse(std::string_view text) { return *lever::from_decimal<rational>(text); }

} // namespace

int main() {
    auto const area = meas::product(lambda, lambda);
    auto const rectangle = [](std::uint64_t u) { return sets::product(draw_line(lever::mix(u, 1)), draw_line(lever::mix(u, 2))); };
    auto const delta = meas::dirac(rational(1, 2));

    // The conformance suite on rectangles: the product measures and their constructions are measures.
    LEVER_TEST_CHECK(check(area, rectangle).empty());
    LEVER_TEST_CHECK(check(meas::product(lambda, delta), rectangle).empty());
    LEVER_TEST_CHECK(check(meas::product(delta, delta), rectangle).empty());
    LEVER_TEST_CHECK(check(rational(3, 2) * area + meas::product(delta, lambda), rectangle).empty());
    LEVER_TEST_CHECK(check(meas::restriction(area, sets::product(line(0, 1), line(-1, 2))), rectangle).empty());
    auto const lattice = meas::product(points, points);
    auto const cells = [](std::uint64_t u) { return sets::product(draw_grid(lever::mix(u, 1)), draw_grid(lever::mix(u, 2))); };
    LEVER_TEST_CHECK(check(lattice, cells).empty());
    auto const mixed = meas::product(lambda, points);
    auto const strips = [](std::uint64_t u) { return sets::product(draw_line(lever::mix(u, 1)), draw_grid(lever::mix(u, 2))); };
    LEVER_TEST_CHECK(check(mixed, strips).empty());
    auto const volume = meas::power<3>(lambda);
    auto const boxes = [](std::uint64_t u) { return sets::power<3>(draw_line(u)); };   // cubes, in the storage of a power
    LEVER_TEST_CHECK(check(volume, boxes).empty());
    // The suite refutes the square of the area, which is not additive: by one of the laws of additivity.
    auto const wrong = lever::conformance::check_measure(squared_area{}, rectangle, {.cases = 1500});
    std::string const why = lever::test::failure(wrong);
    LEVER_TEST_CHECK(!wrong.passed && (why.find("the pieces of A ∖ B") != std::string::npos || why.find("μ(A ∪ B)") != std::string::npos));

    // The reference vectors: the points of ℤ² in a rectangle, counted one by one; the area; λ ⊗ δ₁.
    auto const at_one = meas::product(lambda, meas::dirac(rational(1)));
    for (auto const& c : vectors::rectangle_cases) {
        LEVER_TEST_CHECK(lattice(sets::product(grid(c.a1, c.b1), grid(c.a2, c.b2))) == mass(parse(c.mass[0])));
        auto const sides = sets::product(line(c.a1, c.b1), line(c.a2, c.b2));
        LEVER_TEST_CHECK(area(sides) == mass(parse(c.mass[1])) && at_one(sides) == mass(parse(c.mass[2])));
    }

    // The identities of the product, on drawn rectangles: the mass is the product of the masses; the
    // product is bilinear; the restriction to a rectangle is the product of the restrictions; the power
    // is the product, on a product of sets however it is written.
    auto const sum = lambda + delta;
    line const bound_a(0, 2), bound_b(-1, 1);
    for (std::uint64_t u = 0; u < 2000; ++u) {
        line const a = draw_line(lever::mix(u, 1)), b = draw_line(lever::mix(u, 2)), c = draw_line(lever::mix(u, 3));
        auto const r = sets::product(a, b);
        LEVER_TEST_CHECK(area(r) == lambda(a) * lambda(b) && meas::product(lambda, delta)(r) == lambda(a) * delta(b));
        LEVER_TEST_CHECK(meas::product(rational(5, 3) * lambda, delta)(r) == (rational(5, 3) * meas::product(lambda, delta))(r));
        LEVER_TEST_CHECK(meas::product(sum, lambda)(r) == (meas::product(lambda, lambda) + meas::product(delta, lambda))(r));
        LEVER_TEST_CHECK(meas::restriction(area, sets::product(bound_a, bound_b))(r) ==
                         meas::product(meas::restriction(lambda, bound_a), meas::restriction(lambda, bound_b))(r));
        auto const cube = sets::product(a, b, c);
        LEVER_TEST_CHECK(volume(cube) == meas::product(lambda, lambda, lambda)(cube) && volume(cube) == lambda(a) * lambda(b) * lambda(c));
        LEVER_TEST_CHECK(volume(sets::power<3>(a)) == meas::product(lambda, lambda, lambda)(sets::power<3>(a)));
        LEVER_TEST_CHECK(meas::product(area, lambda)(cube) == volume(cube) && meas::product(lambda, area)(cube) == volume(cube));
    }

    // The measure of a finite union of rectangles: the sum over its pieces — whatever the pieces, the
    // area of a union is the area of A plus that of B less that of their intersection.
    for (std::uint64_t u = 0; u < 1500; ++u) {
        auto const a = rectangle(lever::mix(u, 7)), b = rectangle(lever::mix(u, 8));
        if (area(a).is_finite() && area(b).is_finite()) {
            LEVER_TEST_CHECK(area(a | b) + area(a & b) == area(a) + area(b) && area(a - b) + area(a & b) == area(a));
            LEVER_TEST_CHECK(area(a ^ b) + area(a & b) + area(a & b) == area(a) + area(b));
        }
    }
    auto const l_shape = sets::product(line(0, 2), line(0, 1)) | sets::product(line(0, 1), line(0, 2));   // an L of area 3
    // λ ⊗ δ_{1/2}: the length of the section of the L at the height 1/2, [0, 2].
    LEVER_TEST_CHECK(area(l_shape) == mass(3) && meas::product(lambda, delta)(l_shape) == mass(2));

    // The joint law of two independent variables: the product of their exact laws, a probability.
    namespace laws = lever::probability::laws;
    laws::bernoulli<rational> const coin({.p = rational(1, 3)});
    laws::uniform<rational> const unit({.lower = rational(0), .upper = rational(1)});
    auto const joint = meas::product(coin, unit);
    using events = sets::interval<std::int64_t>;
    LEVER_TEST_CHECK(joint(sets::product(events(1, 1), line(0, rational(1, 4)))) == mass(rational(1, 12)));
    LEVER_TEST_CHECK(joint(sets::product(events(0, 0), line(rational(1, 2), 5))) == mass(rational(1, 3)));
    LEVER_TEST_CHECK(meas::total_mass(joint) == mass(1) && joint(sets::product(events(2, 9), line(0, 1))) == mass());
    return LEVER_TEST_RESULT();
}
