// Statistical tests of the draws of the laws: the laws on ℤ over double (see statistics_support.hpp; the hypotheses of
// this executable are counted in tests/CMakeLists.txt).
#include "statistics_support.hpp"

namespace {
using namespace lever::test::probability_statistics;
} // namespace

int main() {
    lever::test::statistics::session s;
    constexpr std::uint64_t n = std::uint64_t{1} << 16;

    laws::discrete_uniform const die({.lower = 1, .upper = 6});
    s.goodness_of_fit("discrete_uniform {1, …, 6}", categories_of(die, 1, 6), n, discrete_experiment(die, 1, 6));
    laws::bernoulli const coin({.p = 0.3});
    s.goodness_of_fit("bernoulli(0.3)", categories_of(coin, 0, 1), n, discrete_experiment(coin, 0, 1));
    laws::binomial const small({.trials = 20, .p = 0.3}); // inversion
    s.goodness_of_fit("binomial(20, 0.3), inversion", categories_of(small, 1, 12), n, discrete_experiment(small, 1, 12));
    laws::binomial const mirrored({.trials = 37, .p = 0.9}); // n(1 − p) < 10: inversion of 37 − X
    s.goodness_of_fit("binomial(37, 0.9), inversion mirrored", categories_of(mirrored, 28, 37), n,
                      discrete_experiment(mirrored, 28, 37));
    laws::binomial const large({.trials = 1000, .p = 0.4}); // BTRS
    s.goodness_of_fit("binomial(1000, 0.4), BTRS", categories_of(large, 370, 431), n, discrete_experiment(large, 370, 431));
    laws::geometric const g({.p = 0.2});
    s.goodness_of_fit("geometric(0.2)", categories_of(g, 0, 25), n, discrete_experiment(g, 0, 25));
    laws::poisson const few({.mean = 3.5}); // inversion
    s.goodness_of_fit("poisson(3.5), inversion", categories_of(few, 0, 11), n, discrete_experiment(few, 0, 11));
    laws::poisson const many({.mean = 1000}); // PTRS
    s.goodness_of_fit("poisson(1000), PTRS", categories_of(many, 950, 1051), n, discrete_experiment(many, 950, 1051));
    return s.verdict();
}
