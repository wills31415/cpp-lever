// The convolution of measures (lever::measure_theory::convolution): on ℤ, against the reference
// vectors (the pairs of atoms, tools/references/measure_theory.py) and against the identities of the
// laws — the sum of two dice, binomial ∗ binomial = binomial, geometric ∗ geometric, Bernoulli ∗
// Bernoulli ∗ Bernoulli = binomial —; on the line, with a Dirac mass, a shift; the conformance suite;
// what is refused; constant evaluation.
#include <lever/integer>
#include <lever/measure_theory>
#include <lever/notions/integer/text.hpp>
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "vectors.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace {

namespace sets = lever::sets;
namespace meas = lever::measure_theory;
namespace laws = lever::probability::laws;
namespace vectors = lever::test::measure_vectors;
using lever::integer;
using lever::rational;
using counts = sets::interval<std::int64_t>;
using line = sets::interval<rational>;
using mass = meas::extended_nonnegative<rational>;

// A convolution is a measure on the points of its operands.
using dice_type = decltype(meas::convolution(laws::discrete_uniform<rational>({.lower = 1, .upper = 6}),
                                             laws::discrete_uniform<rational>({.lower = 1, .upper = 6})));
static_assert(meas::measure<dice_type> && std::same_as<dice_type::set_type, counts>);
static_assert(meas::measure<decltype(meas::convolution(meas::lebesgue<rational>, meas::dirac(rational(1))))>);

constexpr bool in_constant_evaluation() {
    meas::dirac_measure<int, rational> const one(1), three(3);
    auto const pair = meas::convolution(one + rational(2) * three, one + three);   // atoms 2, 4 (1 + 2), 6 (2)
    using ints = sets::interval<int>;
    return pair(ints(2, 2)) == mass(1) && pair(ints(4, 4)) == mass(3) && pair(ints(6, 6)) == mass(2) && pair(ints(3, 5)) == mass(3) &&
           pair(ints::entire()) == mass(6) && pair(ints(5, sets::infinity)) == mass(2) && pair(ints(-sets::infinity, 1)) == mass();
}
static_assert(in_constant_evaluation());

template <class F>
bool refuses(F compute) {
    try {
        compute();
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

counts drawn(std::uint64_t u) {
    std::int64_t const low = std::int64_t(u % 17) - 4, high = std::int64_t(u / 17 % 17) - 4;
    switch (u / 289 % 4) {
    case 0:
        return {low, high};
    case 1:
        return {sets::open(low), high};
    case 2:
        return {-sets::infinity, high};
    default:
        return {low, sets::infinity};
    }
}

template <class Argument>
sets::interval<integer> build(Argument const& lower, Argument const& upper) {
    auto const value = [](std::string_view text) { return *lever::from_decimal(text); };
    auto const with_upper = [&](auto const& low) {
        switch (upper.kind) {
        case 0:
            return sets::interval<integer>(low, value(upper.value));
        case 1:
            return sets::interval<integer>(low, sets::open(value(upper.value)));
        case 2:
            return sets::interval<integer>(low, sets::infinity);
        default:
            return sets::interval<integer>(low, -sets::infinity);
        }
    };
    switch (lower.kind) {
    case 0:
        return with_upper(value(lower.value));
    case 1:
        return with_upper(sets::open(value(lower.value)));
    case 2:
        return with_upper(sets::infinity);
    default:
        return with_upper(-sets::infinity);
    }
}

} // namespace

int main() {
    // Against the pairs of atoms.
    using whole = sets::interval<integer>;
    meas::counting_measure<integer> const count;
    auto const first = meas::restriction(count, whole(0, 3)) + 2 * meas::dirac(integer(1)) + meas::dirac(integer(-5));
    auto const second = meas::dirac(integer(-2)) + 3 * meas::restriction(count, whole(5, 9));
    auto const both = meas::convolution(first, second);
    for (auto const& c : vectors::convolution_cases) {
        LEVER_TEST_CHECK(both(build(c.lower, c.upper)) == meas::extended_nonnegative<integer>(*lever::from_decimal(c.mass)));
    }

    // The sum of two dice: the number of the 36 pairs that give it.
    laws::discrete_uniform<rational> const die({.lower = 1, .upper = 6});
    auto const dice = meas::convolution(die, die);
    for (std::int64_t s = 0; s <= 14; ++s) {
        int pairs = 0;
        for (int a = 1; a <= 6; ++a) pairs += (s - a >= 1 && s - a <= 6) ? 1 : 0;
        LEVER_TEST_CHECK(dice(counts(s, s)) == mass(rational(pairs, 36)));
    }
    LEVER_TEST_CHECK(dice(counts::entire()) == mass(1) && dice(counts(8, sets::infinity)) == mass(rational(15, 36)));

    // binomial(3, p) ∗ binomial(5, p) = binomial(8, p), on every interval near the support.
    laws::binomial<rational> const b3({.trials = 3, .p = rational(1, 3)}), b5({.trials = 5, .p = rational(1, 3)}), b8({.trials = 8, .p = rational(1, 3)});
    auto const b3_b5 = meas::convolution(b3, b5);
    for (std::uint64_t u = 0; u < 1156; ++u) {
        counts const set = drawn(u);
        LEVER_TEST_CHECK(b3_b5(set) == b8(set));
    }
    // Bernoulli ∗ Bernoulli ∗ Bernoulli = binomial(3, p): a convolution is a measure on ℤ again.
    laws::bernoulli<rational> const coin({.p = rational(1, 3)});
    auto const three = meas::convolution(meas::convolution(coin, coin), coin);
    for (std::uint64_t u = 0; u < 1156; ++u) LEVER_TEST_CHECK(three(drawn(u)) == b3(drawn(u)));

    // geometric(p) ∗ geometric(p): P(k) = (k + 1) p² (1 − p)^k.
    laws::geometric<rational> const g({.p = rational(1, 4)});
    auto const twice = meas::convolution(g, g);
    rational power(1);
    for (std::int64_t k = 0; k <= 25; ++k) {
        LEVER_TEST_CHECK(twice(counts(k, k)) == mass(rational(k + 1) * rational(1, 16) * power));
        power = power * rational(3, 4);
    }
    LEVER_TEST_CHECK(twice(counts(-5, -1)) == mass() && twice(counts::entire()) == mass(1));
    LEVER_TEST_CHECK(twice(counts(10, sets::infinity)) + twice(counts(-sets::infinity, 9)) == mass(1));

    // The conformance suite, on ℤ.
    auto const point = [](std::uint64_t u) { return std::int64_t(u % 17) - 4; };
    auto const check = [&](auto const& mu) {
        auto const report = lever::conformance::check_measure(mu, drawn, point, {.cases = 600});
        return report.passed ? std::string() : lever::test::failure(report);
    };
    LEVER_TEST_CHECK(check(dice).empty() && check(b3_b5).empty() && check(three).empty() && check(twice).empty());
    LEVER_TEST_CHECK(check(rational(1, 2) * dice + meas::restriction(twice, counts(0, 6))).empty());

    // On the line, with a Dirac mass: a shift. δₐ ∗ δ_b = δ_{a+b}.
    auto const lambda = meas::lebesgue<rational>;
    auto const unit = meas::restriction(lambda, line(0, 1));
    auto const moved = meas::convolution(unit, meas::dirac(rational(1, 2)));
    LEVER_TEST_CHECK(moved(line(rational(1, 2), rational(3, 2))) == mass(1) && moved(line(0, rational(1, 2))) == mass());
    LEVER_TEST_CHECK(meas::convolution(meas::dirac(rational(1, 2)), unit)(line(1, 2)) == mass(rational(1, 2)));
    auto const sum_of_points = meas::convolution(meas::dirac(rational(1, 3)), meas::dirac(rational(1, 2)));
    for (int k = -4; k <= 4; ++k) {
        line const set(rational(k, 6), rational(k + 3, 6));
        LEVER_TEST_CHECK(sum_of_points(set) == meas::dirac(rational(5, 6))(set));
    }
    LEVER_TEST_CHECK(meas::convolution(lambda, meas::dirac(rational(7)))(line(0, 3)) == mass(3));

    // What is refused: an infinite measure; the zero measure convolves into the zero measure.
    LEVER_TEST_CHECK(refuses([&] { return meas::convolution(count, second); }));
    auto const nothing = meas::convolution(0 * first, second);
    LEVER_TEST_CHECK(nothing(whole::entire()) == meas::extended_nonnegative<integer>() && nothing(whole(0, 5)) == meas::extended_nonnegative<integer>());
    return LEVER_TEST_RESULT();
}
