// lever::measure_theory: the values [0, +∞] of a measure; Lebesgue's, counting and Dirac's measures;
// sums, multiples, restrictions, images by affine bijections; the identities f#λ = λ/|a| and
// f#δₓ = δ_f(x) on many intervals; constant evaluation; the types refused (a mass ring must be exact);
// and the conformance suite of a measure, run on every measure and construction of the library and
// refuting set functions that are not measures.
#include <lever/integer>
#include <lever/measure_theory>
#include <lever/rational>

#include <lever/notions/measure_theory/conformance.hpp>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <concepts>
#include <cstdint>
#include <string>

namespace {

namespace sets = lever::sets;
namespace meas = lever::measure_theory;
using sets::open;
using lever::integer;
using lever::rational;
using line = sets::interval<rational>;
using mass = meas::extended_nonnegative<rational>;

// [0, +∞]: 0 · ∞ = 0, x + ∞ = ∞, ∞ above every value.
constexpr bool extended_arithmetic() {
    mass const half = rational(1, 2);
    mass const infinite = sets::infinity;
    return half + half == 1 && half * 4 == 2 && half + infinite == infinite && mass(0) * infinite == 0 &&
           infinite * 0 == mass() && half * infinite == infinite && infinite + infinite == infinite && half < infinite &&
           !(infinite < infinite) && infinite <= infinite && mass() < half && half.value() == rational(1, 2) &&
           !infinite.is_finite();
}
static_assert(extended_arithmetic());
static_assert(std::regular<mass> && std::totally_ordered<mass>);

// The measures, in constant evaluation: one function per measure, so that a compiler refusing one
// names it.
constexpr auto lebesgue_line = meas::lebesgue<rational>;
constexpr bool lebesgue_holds() {
    return lebesgue_line(line(open(-1), rational(1, 2))) == rational(3, 2) && lebesgue_line(line(0, sets::infinity)) == mass(sets::infinity) &&
           lebesgue_line(line(3, 1)) == 0 && lebesgue_line(line(rational(1, 3))) == 0 && meas::total_mass(lebesgue_line) == mass(sets::infinity);
}
static_assert(lebesgue_holds());
constexpr bool counting_holds() {
    meas::counting_measure<integer> const counting;
    return counting(sets::interval<integer>(open(0), 10)) == 10 && counting(sets::interval<integer>(-3, open(-3))) == 0 &&
           counting(sets::interval<integer>(-sets::infinity, 0)) == meas::extended_nonnegative<integer>(sets::infinity);
}
static_assert(counting_holds());
constexpr bool dirac_holds() {
    auto const point = meas::dirac(rational(1, 3));
    return point(line(0, 1)) == 1 && point(line(open(rational(1, 3)), 1)) == 0 && meas::total_mass(point) == 1;
}
static_assert(dirac_holds());
constexpr bool sum_holds() {
    auto const mixture = rational(1, 2) * lebesgue_line + meas::dirac(rational(0));
    return mixture(line(0, 1)) == rational(3, 2) && mixture(line(open(0), 1)) == rational(1, 2);
}
static_assert(sum_holds());
constexpr bool pushforward_holds() {
    auto const image = meas::pushforward(lebesgue_line, meas::affine_map<rational>(3, 1));
    return image(line(1, 4)) == 1 && image(line(-sets::infinity, 0)) == mass(sets::infinity);
}
static_assert(pushforward_holds());
constexpr bool restriction_holds() {
    auto const uniform = meas::restriction(lebesgue_line, line(0, 1));
    return uniform(line(rational(1, 2), 5)) == rational(1, 2) && meas::total_mass(uniform) == 1;
}
static_assert(restriction_holds());

// What is a measure, and what is refused: the masses must be exact (a commutative ring by opt-in).
static_assert(meas::measure<meas::lebesgue_measure<rational>> && meas::measure<meas::counting_measure<integer>>);
static_assert(meas::measure<meas::counting_measure<int, integer>> && meas::measure<meas::dirac_measure<rational>>);
static_assert(meas::measure<meas::dirac_measure<double, rational>>);
template <class K>
concept lebesgue_exists = requires { typename meas::lebesgue_measure<K>; meas::lebesgue<K>; };
template <class Z, class K>
concept counting_exists = requires { meas::counting_measure<Z, K>{}; };
static_assert(!lebesgue_exists<double> && !lebesgue_exists<int> && !lebesgue_exists<integer>); // ℤ is no field
static_assert(!counting_exists<int, int> && !counting_exists<rational, rational> && counting_exists<int, integer>);
static_assert(!meas::mass_ring<int> && !meas::mass_ring<double> && meas::mass_ring<integer> && meas::mass_ring<rational>);

// Intervals of rationals and points: bounds from a pool with ties, each side of every kind.
rational const pool[10] = {-3, -1, rational(-1, 2), 0, rational(1, 3), rational(1, 2), 1, 2, rational(7, 3), 4};

line draw_line(std::uint64_t u) {
    rational const& low = pool[u % 10];
    rational const& high = pool[u / 10 % 10];
    switch (u / 100 % 7) {
    case 0:
        return line(low, high);
    case 1:
        return line(open(low), high);
    case 2:
        return line(low, open(high));
    case 3:
        return line(open(low), open(high));
    case 4:
        return line(-sets::infinity, (u / 700 % 2) == 0 ? line(low, low).upper() : high);
    case 5:
        return line(open(low), sets::infinity);
    default:
        return line(rational(1, 3) + rational(int(u / 700 % 5)), rational(1, 3) + rational(int(u / 3500 % 5)));
    }
}

rational draw_rational(std::uint64_t u) { return pool[u % 10] + rational(int(u / 10 % 3) - 1, 4); }

sets::interval<integer> draw_integers(std::uint64_t u) {
    integer const low = integer(int(u % 13) - 6);
    integer const high = integer(int(u / 13 % 13) - 6);
    switch (u / 169 % 4) {
    case 0:
        return {low, high};
    case 1:
        return {open(low), high};
    case 2:
        return {-sets::infinity, high};
    default:
        return {low, sets::infinity};
    }
}

integer draw_integer(std::uint64_t u) { return integer(int(u % 15) - 7); }

// Set functions that are not measures: the square of the length (not additive), one for every nonempty
// interval (not additive over a split), and a measure counted twice on one side (not modular).
struct squared_length : meas::additive_extension {
    using meas::additive_extension::operator();
    using value_type = rational;
    using mass_type = rational;
    using set_type = lever::sets::interval<value_type>;
    mass operator()(line const& set) const {
        mass const length = meas::lebesgue<rational>(set);
        return length * length;
    }
};
struct nonempty : meas::additive_extension {
    using meas::additive_extension::operator();
    using value_type = rational;
    using mass_type = rational;
    using set_type = lever::sets::interval<value_type>;
    mass operator()(line const& set) const { return set.is_empty() ? mass() : mass(1); }
};

template <class M, class N>
bool agree(M const& mu, N const& nu) {
    for (std::uint64_t u = 0; u < 3000; ++u) {
        line const set = draw_line(lever::mix(7, u));
        if (!(mu(set) == nu(set))) {
            return false;
        }
    }
    return true;
}

template <class M>
std::string check(M const& mu) {
    auto const report = lever::conformance::check_measure(mu, draw_line, draw_rational, {.cases = 1500});
    return report.passed && report.cases == 1500 ? std::string() : lever::test::failure(report);
}

} // namespace

int main() {
    auto const lambda = meas::lebesgue<rational>;
    meas::affine_map<rational> const f(-3, rational(1, 2));
    meas::affine_map<rational> const g(rational(2, 5), -7);

    // The conformance suite, on every measure and construction.
    LEVER_TEST_CHECK(check(lambda).empty());
    LEVER_TEST_CHECK(check(meas::dirac(rational(1, 3))).empty());
    // A Dirac mass at a double, measuring intervals of doubles, its masses rational.
    meas::dirac_measure<double, rational> const at_half(0.5);
    LEVER_TEST_CHECK(at_half(sets::interval<double>(0, 1)) == 1 && at_half(sets::interval<double>(open(0.5), 1)) == 0);
    auto const real_lines = [](std::uint64_t u) {
        double const low = static_cast<double>(u % 9) / 4 - 1;
        double const high = static_cast<double>(u / 9 % 9) / 4 - 1;
        return (u / 81 % 2) == 0 ? sets::interval<double>(low, high) : sets::interval<double>(open(low), high);
    };
    auto const real_points = [](std::uint64_t u) { return static_cast<double>(u % 17) / 8 - 1; };
    LEVER_TEST_CHECK(lever::conformance::check_measure(at_half, real_lines, real_points, {.cases = 1500}).passed);
    LEVER_TEST_CHECK(check(rational(5, 3) * lambda + meas::dirac(rational(-1, 2))).empty());
    LEVER_TEST_CHECK(check(meas::restriction(lambda, line(open(-1), 2)) + 2 * meas::dirac(rational(2))).empty());
    LEVER_TEST_CHECK(check(meas::pushforward(lambda, f)).empty() && check(meas::pushforward(lambda, g)).empty());
    LEVER_TEST_CHECK(check(meas::pushforward(meas::restriction(lambda, line(0, 1)) + meas::dirac(rational(0)), f)).empty());
    LEVER_TEST_CHECK(check(0 * lambda).empty());
    auto const integers = lever::conformance::check_measure(meas::counting_measure<integer>{}, draw_integers, draw_integer,
                                                            {.cases = 1500});
    LEVER_TEST_CHECK(integers.passed);
    auto const mixed = meas::restriction(meas::counting_measure<integer>{}, sets::interval<integer>(0, 10)) +
                       3 * meas::dirac(integer(7));
    LEVER_TEST_CHECK(lever::conformance::check_measure(mixed, draw_integers, draw_integer, {.cases = 1500}).passed);

    // The suite refutes set functions that are not measures, and names the law.
    LEVER_TEST_CHECK(check(squared_length{}).find("μ(A) = μ(A ∩ ]−∞, c[)") != std::string::npos);
    LEVER_TEST_CHECK(!check(nonempty{}).empty());

    // Identities of image measures: f#λ = λ/|a|, f#δₓ = δ_f(x), f#(μ + ν) = f#μ + f#ν, g#(f#μ) = (g∘f)#μ.
    LEVER_TEST_CHECK(agree(meas::pushforward(lambda, f), rational(1, 3) * lambda));
    LEVER_TEST_CHECK(agree(meas::pushforward(lambda, g), rational(5, 2) * lambda));
    LEVER_TEST_CHECK(agree(meas::pushforward(meas::dirac(rational(2, 7)), f), meas::dirac(f(rational(2, 7)))));
    auto const mu = meas::restriction(lambda, line(-1, 1)) + meas::dirac(rational(1, 2));
    LEVER_TEST_CHECK(agree(meas::pushforward(mu, f), meas::pushforward(meas::restriction(lambda, line(-1, 1)), f) +
                                                         meas::pushforward(meas::dirac(rational(1, 2)), f)));
    meas::affine_map<rational> const composed(g.slope() * f.slope(), g.slope() * f.intercept() + g.intercept());
    LEVER_TEST_CHECK(agree(meas::pushforward(meas::pushforward(mu, f), g), meas::pushforward(mu, composed)));
    // Images and preimages of intervals, exact, sides swapped by a decreasing map.
    LEVER_TEST_CHECK(f.image(line(0, open(1))) == line(open(rational(-5, 2)), rational(1, 2)));
    LEVER_TEST_CHECK(f.preimage(f.image(line(open(-2), sets::infinity))) == line(open(-2), sets::infinity));
    LEVER_TEST_CHECK(f.preimage(line(-sets::infinity, rational(1, 2))) == line(0, sets::infinity));
    LEVER_TEST_CHECK(f.image(line()).is_empty());

    // Run time agrees with constant evaluation.
    LEVER_TEST_CHECK(lebesgue_holds() && counting_holds() && dirac_holds() && sum_holds() && pushforward_holds() &&
                     restriction_holds() && extended_arithmetic());
    return LEVER_TEST_RESULT();
}
