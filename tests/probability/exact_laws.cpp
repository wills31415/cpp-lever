// The exact discrete laws of design/decisions.md S85 — hypergeometric, negative binomial, beta-binomial
// over lever::rational: against tools/references/exact_laws.py (other formulas: the beta-binomial as a
// mixture), the identities that tie them to the other laws (negative_binomial(1, p) = geometric(p), the
// convolution of r geometric laws, beta_binomial(n, 1, 1) uniform, the symmetry of the hypergeometric
// law), the conformance of a measure, exact probabilities of their variables, constant evaluation.
#include <lever/measure_theory>
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"
#include "exact_laws_vectors.hpp"

#include <cstdint>
#include <string_view>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
namespace meas = lever::measure_theory;
namespace vectors = lever::test::exact_law_vectors;
using lever::rational;
using interval = lever::sets::interval<std::int64_t>;
using exact_mass = meas::extended_nonnegative<rational>;

rational from_text(std::string_view text) { return *lever::from_decimal<rational>(text); }

static_assert(proba::exact_law<laws::hypergeometric<rational>> && proba::discrete_law<laws::hypergeometric<rational>>);
static_assert(proba::exact_law<laws::negative_binomial<rational>> && proba::discrete_law<laws::negative_binomial<rational>>);
static_assert(proba::exact_law<laws::beta_binomial<rational>> && proba::discrete_law<laws::beta_binomial<rational>>);

// The values of a law against its row.
template <class L>
void check_row(L const& law, vectors::law_case const& c) {
    LEVER_TEST_CHECK(law.mean() == from_text(c.mean) && law.variance() == from_text(c.variance));
    for (std::int64_t i = 0; i < 8; ++i) {
        std::int64_t const k = c.first + i;
        LEVER_TEST_CHECK(law.pmf(k) == from_text(c.pmf[i]) && law.cdf(k) == from_text(c.cdf[i]));
        LEVER_TEST_CHECK(law.ccdf(k) == 1 - from_text(c.cdf[i]) && law(interval(k, k)) == exact_mass(from_text(c.pmf[i])));
    }
    for (std::int64_t i = 0; i < 3; ++i) {
        LEVER_TEST_CHECK(law.quantile(from_text(vectors::quantile_points[i])) == c.quantiles[i]);
    }
    LEVER_TEST_CHECK(meas::total_mass(law) == exact_mass(rational(1)));
}

// Intervals of ℤ with bounds in [−4, 40], some unbounded, some open.
interval draw_interval(std::uint64_t i) {
    auto const a = static_cast<std::int64_t>(i % 45) - 4;
    auto const b = static_cast<std::int64_t>((i >> 8) % 45) - 4;
    switch ((i >> 16) % 5) {
    case 0:
        return interval(a, b);
    case 1:
        return interval(lever::sets::open(a), b);
    case 2:
        return interval(a, lever::sets::infinity);
    case 3:
        return interval(-lever::sets::infinity, b);
    default:
        return interval(lever::sets::open(a), lever::sets::open(b));
    }
}
std::int64_t draw_point(std::uint64_t i) { return static_cast<std::int64_t>(i % 45) - 4; }

template <class L>
void check_measure_of(L const& law) {
    LEVER_TEST_CHECK(lever::conformance::check_measure(law, draw_interval, draw_point, {.cases = 200, .seed = 0}).passed);
}

// Two measures on ℤ agree on every interval with bounds in [−3, 14], bounded or not.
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

constexpr bool constant_evaluation() {
    laws::hypergeometric<rational> const h({.population = 10, .successes = 4, .draws = 3});
    laws::negative_binomial<rational> const nb({.successes = 2, .p = rational(1, 3)});
    laws::beta_binomial<rational> const bb({.trials = 3, .alpha = rational(2), .beta = rational(1)});
    // C(4, 1) C(6, 2) / C(10, 3) = 60/120; C(2, 1) (1/3)² (2/3) = 4/27; C(3, 3) (2)₃ / (3)₃ = 24/60.
    return h.pmf(1) == rational(1, 2) && nb.pmf(1) == rational(4, 27) && bb.pmf(3) == rational(2, 5) &&
           h.mean() == rational(6, 5) && nb.mean() == 4 && bb.mean() == 2 && h.quantile(rational(1, 2)) == 1;
}
static_assert(constant_evaluation());

} // namespace

int main() {
    // Against the reference.
    for (auto const& c : vectors::law_cases) {
        if (c.law == vectors::hypergeometric) {
            check_row(laws::hypergeometric<rational>({.population = c.integers[0], .successes = c.integers[1],
                                                      .draws = c.integers[2]}), c);
        } else if (c.law == vectors::negative_binomial) {
            check_row(laws::negative_binomial<rational>({.successes = c.integers[0], .p = from_text(c.fractions[0])}), c);
        } else {
            check_row(laws::beta_binomial<rational>({.trials = c.integers[0], .alpha = from_text(c.fractions[0]),
                                                     .beta = from_text(c.fractions[1])}), c);
        }
    }

    // The negative binomial law extends the geometric one: r = 1 is geometric(p), r the convolution of
    // r geometric laws (the number of failures before the r-th success is a sum of r waits).
    for (rational const& p : {rational(1, 2), rational(1, 3), rational(5, 6)}) {
        laws::geometric<rational> const g({.p = p});
        LEVER_TEST_CHECK(agree(laws::negative_binomial<rational>({.successes = 1, .p = p}), g));
        LEVER_TEST_CHECK(agree(laws::negative_binomial<rational>({.successes = 3, .p = p}),
                               meas::convolution(meas::convolution(g, g), g)));
    }
    LEVER_TEST_CHECK(agree(laws::negative_binomial<rational>({.successes = 0, .p = rational(1, 4)}),
                           laws::negative_binomial<rational>({.successes = 5, .p = rational(1)})));
    // The beta-binomial law of α = β = 1 is uniform on {0, …, n}; n = 1 is Bernoulli(α/(α + β)).
    for (std::int64_t n = 0; n <= 9; ++n) {
        LEVER_TEST_CHECK(agree(laws::beta_binomial<rational>({.trials = n, .alpha = rational(1), .beta = rational(1)}),
                               laws::discrete_uniform<rational>({.lower = 0, .upper = n})));
    }
    LEVER_TEST_CHECK(agree(laws::beta_binomial<rational>({.trials = 1, .alpha = rational(2, 3), .beta = rational(5)}),
                           laws::bernoulli<rational>({.p = rational(2, 17)})));
    // The hypergeometric law is symmetric in K and n (choose the successes, or the draws, first).
    for (std::int64_t N = 0; N <= 12; ++N) {
        for (std::int64_t K = 0; K <= N; K += 3) {
            for (std::int64_t n = 0; n <= N; n += 2) {
                LEVER_TEST_CHECK(agree(laws::hypergeometric<rational>({.population = N, .successes = K, .draws = n}),
                                       laws::hypergeometric<rational>({.population = N, .successes = n, .draws = K})));
            }
        }
    }

    // Measures of measure_theory.
    check_measure_of(laws::hypergeometric<rational>({.population = 40, .successes = 15, .draws = 12}));
    check_measure_of(laws::negative_binomial<rational>({.successes = 3, .p = rational(2, 5)}));
    check_measure_of(laws::beta_binomial<rational>({.trials = 20, .alpha = rational(3, 2), .beta = rational(1, 3)}));

    // Their variables have exact probabilities: three hearts or more in a hand of five cards, and a
    // second success after at most two failures.
    proba::space omega;
    proba::variable const H(omega, laws::hypergeometric<rational>({.population = 52, .successes = 13, .draws = 5}));
    proba::variable const F(omega, laws::negative_binomial<rational>({.successes = 2, .p = rational(1, 2)}));
    LEVER_TEST_CHECK(proba::probability(H >= 3) == rational(3091, 33320));
    LEVER_TEST_CHECK(proba::probability(F <= 2) == rational(11, 16)); // 1/4 + 2/8 + 3/16
    LEVER_TEST_CHECK(proba::probability(H >= 3 && F <= 2) == rational(3091, 33320) * rational(11, 16));
    LEVER_TEST_CHECK(proba::expectation(H) == rational(5, 4) && proba::variance(F) == 4);
    return LEVER_TEST_RESULT();
}
