// A law is a probability measure (design/decisions.md S86): the constructions of measures over the
// rationals — mixtures, convolutions, conditional laws — are laws, their variables drawn exactly by
// inversion of their masses and their events of exact probability. The generic inversion gives the
// value of a law's own inversion on the same words, bit for bit; the probabilities are the masses;
// conditional laws (the geometric law forgets its past); the moments are refused for a construction;
// constant evaluation.
#include <lever/measure_theory>
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"

#include <cstdint>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
namespace meas = lever::measure_theory;
using lever::rational;
using lever::generators::philox4x64;
using interval = lever::sets::interval<std::int64_t>;

template <class X>
concept has_expectation = requires(X const& x) { proba::expectation(x); };
template <class X>
concept has_variance = requires(X const& x) { proba::variance(x); };

// The same law, once with its own algorithm (law) and once as a construction of measures (1 · law):
// two spaces, the same outcomes, the same stream for the first variable of each — the same value.
template <class L>
bool same_draws(L const& law, std::uint64_t seed) {
    proba::space own, constructed;
    proba::variable const X(own, law);
    proba::variable const Y(constructed, rational(1) * law);
    philox4x64 g(seed), h(seed);
    for (int i = 0; i < 400; ++i) {
        if (X(proba::outcome(own, g)) != Y(proba::outcome(constructed, h))) {
            return false;
        }
    }
    return true;
}

// Two measures on ℤ agree on every interval with bounds in [−12, 16], bounded or not.
template <class M, class N>
bool agree(M const& mu, N const& nu) {
    for (std::int64_t a = -12; a <= 16; ++a) {
        if (!(mu(interval(a, lever::sets::infinity)) == nu(interval(a, lever::sets::infinity))) ||
            !(mu(interval(-lever::sets::infinity, a)) == nu(interval(-lever::sets::infinity, a)))) {
            return false;
        }
        for (std::int64_t b = a; b <= 16; ++b) {
            if (!(mu(interval(a, b)) == nu(interval(a, b)))) {
                return false;
            }
        }
    }
    return true;
}

constexpr bool constant_evaluation() {
    laws::bernoulli<rational> const coin({.p = rational(1, 2)});
    proba::space omega;
    proba::variable const C(omega, meas::convolution(coin, coin)); // the heads of two coins
    philox4x64 g(11);
    std::int64_t const c = C(proba::outcome(omega, g));
    return proba::probability(lever::equal(C, 1)) == rational(1, 2) && proba::probability(C >= 1) == rational(3, 4) &&
           c >= 0 && c <= 2;
}
static_assert(constant_evaluation());

} // namespace

int main() {
    using lever::sets::infinity;
    // The generic inversion against the laws' own, on the same words: every law drawn by inversion.
    LEVER_TEST_CHECK(same_draws(laws::binomial<rational>({.trials = 12, .p = rational(2, 7)}), 1));
    LEVER_TEST_CHECK(same_draws(laws::geometric<rational>({.p = rational(1, 9)}), 2));
    LEVER_TEST_CHECK(same_draws(laws::negative_binomial<rational>({.successes = 4, .p = rational(1, 3)}), 3));
    LEVER_TEST_CHECK(same_draws(laws::hypergeometric<rational>({.population = 30, .successes = 11, .draws = 9}), 4));
    LEVER_TEST_CHECK(same_draws(laws::beta_binomial<rational>({.trials = 8, .alpha = rational(1, 2), .beta = rational(2)}), 5));
    // Below 0: the search goes down from 0. Against the walk of lever::probability::detail::invert
    // from the least point, on the same words.
    laws::discrete_uniform<rational> const low({.lower = -9, .upper = -2});
    laws::geometric<rational> const wait({.p = rational(1, 4)});
    auto const mixture = rational(1, 3) * low + rational(2, 3) * wait;
    for (std::uint64_t seed = 0; seed < 400; ++seed) {
        philox4x64 g(seed), h(seed);
        std::int64_t k = -10;
        auto const next = [&] {
            ++k;
            return mixture(interval(-infinity, k)).value();
        };
        LEVER_TEST_CHECK(proba::detail::invert_measure<std::int64_t>(mixture, g) == proba::detail::invert(std::int64_t{-9}, next, h));
    }

    // Exact probabilities: the masses of the construction.
    laws::discrete_uniform<rational> const die({.lower = 1, .upper = 6});
    proba::space omega;
    proba::variable const S(omega, meas::convolution(die, die));
    proba::variable const M(omega, mixture);
    for (std::int64_t k = 0; k <= 13; ++k) { // the sum of two dice: (6 − |k − 7|)/36 on {2, …, 12}
        rational const expected = k < 2 || k > 12 ? rational(0) : rational(6 - (k < 7 ? 7 - k : k - 7), 36);
        LEVER_TEST_CHECK(proba::probability(lever::equal(S, k)) == expected);
    }
    for (std::int64_t k = -11; k <= 6; ++k) {
        LEVER_TEST_CHECK(proba::probability(M <= k) == mixture(interval(-infinity, k)).value());
        LEVER_TEST_CHECK(proba::probability(M <= k && S > 7) == mixture(interval(-infinity, k)).value() * rational(15, 36));
    }

    // The conditional law: the geometric law given X ≥ 3 is the geometric law moved by 3 (it forgets
    // its past); the law given an interval it charges fully is itself.
    for (rational const& p : {rational(1, 2), rational(1, 5), rational(7, 8)}) {
        laws::geometric<rational> const g({.p = p});
        LEVER_TEST_CHECK(agree(proba::conditional(g, interval(3, infinity)), meas::convolution(g, meas::dirac_measure<std::int64_t, rational>(3))));
        LEVER_TEST_CHECK(agree(proba::conditional(g, interval(0, infinity)), g));
    }
    proba::variable const C(omega, proba::conditional(die, interval(5, infinity)));
    LEVER_TEST_CHECK(proba::probability(lever::equal(C, 6)) == rational(1, 2) && proba::probability(C < 5) == 0);

    // The moments of a construction are not known: refused, as for any variable whose law lacks them.
    static_assert(has_expectation<decltype(proba::variable(omega, die))> && !has_expectation<decltype(S)> &&
                  !has_variance<decltype(M)>);
    static_assert(proba::exact_law<decltype(mixture)> && !proba::probability_law<decltype(mixture)>);
    return LEVER_TEST_RESULT();
}
