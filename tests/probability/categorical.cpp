// The categorical law over lever::rational (design/decisions.md S87): its values; its parameters named
// by words, the probabilities or the weights they are proportional to, never a bare list; the binomial
// law as the categorical law of its masses — the same measure, and the same draws on the same words
// (both invert F from 0); the uniform law; categories of probability 0 at the ends; the conformance of
// a measure; exact probabilities of its variables; constant evaluation.
#include <lever/measure_theory>
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
namespace meas = lever::measure_theory;
using lever::rational;
using lever::generators::philox4x64;
using interval = lever::sets::interval<std::int64_t>;

static_assert(proba::exact_law<laws::categorical<rational>> && proba::discrete_law<laws::categorical<rational>>);

// The parameters are named: a bare list says neither probabilities nor weights.
template <class L>
concept from_bare_list = requires { L({rational(1, 2), rational(1, 2)}); };
static_assert(!from_bare_list<laws::categorical<rational>>);

template <class M, class N>
bool agree(M const& mu, N const& nu) {
    for (std::int64_t a = -3; a <= 14; ++a) {
        if (!(mu(interval(a, lever::sets::infinity)) == nu(interval(a, lever::sets::infinity)))) {
            return false;
        }
        for (std::int64_t b = a; b <= 14; ++b) {
            if (!(mu(interval(a, b)) == nu(interval(a, b)))) {
                return false;
            }
        }
    }
    return true;
}

interval draw_interval(std::uint64_t i) {
    auto const a = static_cast<std::int64_t>(i % 16) - 3;
    auto const b = static_cast<std::int64_t>((i >> 8) % 16) - 3;
    switch ((i >> 16) % 4) {
    case 0:
        return interval(a, b);
    case 1:
        return interval(lever::sets::open(a), b);
    case 2:
        return interval(a, lever::sets::infinity);
    default:
        return interval(-lever::sets::infinity, b);
    }
}
std::int64_t draw_point(std::uint64_t i) { return static_cast<std::int64_t>(i % 16) - 3; }

constexpr bool constant_evaluation() {
    laws::categorical<rational> const c({.probabilities = {rational(1, 4), rational(0), rational(3, 4)}});
    laws::categorical<rational> const w({.weights = {1, 0, 3}});
    return c.pmf(2) == rational(3, 4) && c.cdf(1) == rational(1, 4) && c.mean() == rational(3, 2) &&
           c.variance() == rational(3, 4) && c.quantile(rational(1, 2)) == 2 && c.support().lower() == 0 && w == c;
}
static_assert(constant_evaluation());

} // namespace

int main() {
    // A loaded die, its faces numbered 0 to 5.
    laws::categorical<rational> const loaded({.probabilities = {rational(1, 10), rational(1, 10), rational(1, 10),
                                                                rational(1, 10), rational(1, 10), rational(1, 2)}});
    LEVER_TEST_CHECK(loaded.size() == 6 && loaded.pmf(5) == rational(1, 2) && loaded.cdf(3) == rational(2, 5));
    LEVER_TEST_CHECK(loaded.mean() == rational(7, 2) && loaded.variance() == rational(13, 4));
    LEVER_TEST_CHECK(loaded.pmf(-1) == 0 && loaded.pmf(6) == 0 && loaded.cdf(-1) == 0 && loaded.cdf(9) == 1);
    LEVER_TEST_CHECK(loaded.quantile(rational(0)) == 0 && loaded.quantile(rational(1, 2)) == 4 &&
                     loaded.quantile(rational(1, 2) + rational(1, 1000)) == 5 && loaded.quantile(rational(1)) == 5);

    // Weights: the law proportional to them, from a braced list or a sequence; scaled weights, the same
    // law.
    laws::categorical<rational> const urn({.weights = {3, 5, 2}}); // 3 red, 5 blue, 2 green balls
    LEVER_TEST_CHECK(urn == laws::categorical<rational>({.probabilities = {rational(3, 10), rational(1, 2), rational(1, 5)}}));
    LEVER_TEST_CHECK(urn.pmf(1) == rational(1, 2) && urn.cdf(1) == rational(4, 5) && urn.mean() == rational(9, 10));
    std::vector<rational> const balls{6, 10, 4};
    LEVER_TEST_CHECK(laws::categorical<rational>({.weights = balls}) == urn);
    LEVER_TEST_CHECK(laws::categorical<rational>({.weights = {1, 1, 1, 1, 1, 5}}) == loaded);
    LEVER_TEST_CHECK(laws::categorical<rational>({.weights = {rational(0), rational(2, 3), rational(0)}}).support() == interval(1, 1));

    // The binomial law is the categorical law of its masses: the same measure, the same moments, and
    // the same draws on the same words.
    laws::binomial<rational> const b({.trials = 9, .p = rational(2, 7)});
    std::vector<rational> masses;
    for (std::int64_t k = 0; k <= 9; ++k) masses.push_back(b.pmf(k));
    laws::categorical<rational> const c({.probabilities = masses});
    LEVER_TEST_CHECK(agree(c, b) && c.mean() == b.mean() && c.variance() == b.variance());
    {
        proba::space first, second;
        proba::variable const X(first, b);
        proba::variable const Y(second, c);
        philox4x64 g(7), h(7);
        bool same = true;
        for (int i = 0; i < 500; ++i) same = same && X(proba::outcome(first, g)) == Y(proba::outcome(second, h));
        LEVER_TEST_CHECK(same);
    }
    // Equal probabilities: the uniform law on {0, …, k − 1}.
    std::array<rational, 7> const equal{rational(1, 7), rational(1, 7), rational(1, 7), rational(1, 7),
                                        rational(1, 7), rational(1, 7), rational(1, 7)};
    LEVER_TEST_CHECK(agree(laws::categorical<rational>({.probabilities = equal}), laws::discrete_uniform<rational>({.lower = 0, .upper = 6})));
    // Categories of probability 0 at the ends: the support is that of the positive ones.
    laws::categorical<rational> const middle({.probabilities = {rational(0), rational(1, 3), rational(0), rational(2, 3), rational(0)}});
    LEVER_TEST_CHECK(middle.support() == interval(1, 3) && middle.quantile(rational(0)) == 1 && middle.mean() == rational(7, 3));
    LEVER_TEST_CHECK(laws::categorical<rational>({.probabilities = {rational(1)}}).support() == interval(0, 0));
    LEVER_TEST_CHECK(middle == laws::categorical<rational>({.weights = {0, 1, 0, 2, 0}}) &&
                     !(middle == loaded));

    // A measure; exact probabilities of its variables.
    LEVER_TEST_CHECK(lever::conformance::check_measure(loaded, draw_interval, draw_point, {.cases = 200, .seed = 0}).passed);
    LEVER_TEST_CHECK(meas::total_mass(middle) == meas::extended_nonnegative<rational>(rational(1)));
    proba::space omega;
    proba::variable const D(omega, loaded);
    proba::variable const E(omega, loaded);
    LEVER_TEST_CHECK(proba::probability(lever::equal(D, 5) && lever::equal(E, 5)) == rational(1, 4));
    LEVER_TEST_CHECK(proba::probability(D >= 4) == rational(3, 5) && proba::expectation(D) == rational(7, 2));
    return LEVER_TEST_RESULT();
}
