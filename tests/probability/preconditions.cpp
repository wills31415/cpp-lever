// Every kind of narrow contract of lever::probability (charter §4.4): under the enforce semantic, a
// violation is reported and the program terminates. One case per contract (LEVER_TEST_CASE,
// tests/CMakeLists.txt). The parameters go through a volatile value, so that nothing is decided at
// compile time.
#include <lever/probability>
#include <lever/rational>

#include <cstdint>

int main() {
    namespace proba = lever::probability;
    namespace laws = lever::probability::laws;
    using lever::rational;
    [[maybe_unused]] volatile int one = 1;
    [[maybe_unused]] lever::generators::philox4x64 g(1);
#if LEVER_TEST_CASE == 1
    bool const result = laws::binomial({.trials = -one, .p = 0.5}).mean() > 0;
#elif LEVER_TEST_CASE == 2
    bool const result = laws::geometric({.p = 0.0 * one}).mean() > 0;
#elif LEVER_TEST_CASE == 3
    bool const result = laws::normal({.mean = 0, .stddev = 0.0 * one}).mean() > 0;
#elif LEVER_TEST_CASE == 4
    bool const result = laws::normal({.mean = 0, .stddev = 1}).quantile(1.5 * one, lever::approximate) > 0;
#elif LEVER_TEST_CASE == 5
    bool const result = laws::discrete_uniform({.lower = one, .upper = 0}).mean() > 0;
#elif LEVER_TEST_CASE == 6
    bool const result = laws::bernoulli<rational>({.p = rational(2 * one)}).mean() > 0;
#elif LEVER_TEST_CASE == 7
    proba::space first;
    proba::space second;
    proba::variable const X(first, laws::bernoulli({.p = 0.5}));
    bool const result = X(proba::outcome(second, g)) > 0;
#elif LEVER_TEST_CASE == 8
    proba::space first;
    proba::space second;
    proba::variable const X(first, laws::bernoulli({.p = 0.5}));
    proba::variable const Y(second, laws::bernoulli({.p = 0.5}));
    bool const result = (X + Y)(g) > 0;
#elif LEVER_TEST_CASE == 9
    proba::space omega;
    proba::variable const X(omega, laws::discrete_uniform({.lower = INT64_MAX - one, .upper = INT64_MAX}));
    bool const result = (X + X)(g) > 0;
#elif LEVER_TEST_CASE == 10
    bool const result = laws::gamma({.shape = 0.0 * one, .rate = 1}).mean() > 0;
#elif LEVER_TEST_CASE == 11
    bool const result = laws::beta({.alpha = -1.0 * one, .beta = 1}).mean() > 0;
#elif LEVER_TEST_CASE == 12
    bool const result = laws::chi_squared({.degrees_of_freedom = 0x1p-1074 * one}).mean() > 0;
#elif LEVER_TEST_CASE == 13
    bool const result = laws::student_t({.degrees_of_freedom = 0.0 * one}).mode() > 0;
#elif LEVER_TEST_CASE == 14
    bool const result = laws::fisher_f({.d1 = 0x1p-1074 * one, .d2 = 1}).mode() > 0;
#elif LEVER_TEST_CASE == 15
    proba::space omega;
    proba::variable const X(omega, laws::bernoulli({.p = 0.5}));
    bool const result = proba::probability(X > 0, g, static_cast<std::uint64_t>(one - 1), lever::approximate) > 0;
#elif LEVER_TEST_CASE == 16
    proba::space first;
    proba::space second;
    proba::variable const X(first, laws::bernoulli<rational>({.p = rational(1, 2)}));
    proba::variable const Y(second, laws::bernoulli<rational>({.p = rational(1, 2)}));
    bool const result = proba::covariance(X, Y) == 0;
#elif LEVER_TEST_CASE == 17
    bool const result = laws::hypergeometric<rational>({.population = 5, .marked = 6 * one, .draws = 2}).mean() > 0;
#elif LEVER_TEST_CASE == 18
    bool const result = laws::negative_binomial<rational>({.successes = 2, .p = rational(0 * one)}).mean() > 0;
#elif LEVER_TEST_CASE == 19
    bool const result = laws::beta_binomial<rational>({.trials = 3, .alpha = rational(-one), .beta = rational(1)}).mean() > 0;
#elif LEVER_TEST_CASE == 20
    proba::space omega;
    laws::bernoulli<rational> const coin({.p = rational(1, 2)});
    proba::variable const X(omega, rational(one, 2) * coin); // a measure of mass 1/2: no law
    bool const result = X(g) >= 0;
#elif LEVER_TEST_CASE == 21
    laws::bernoulli<rational> const coin({.p = rational(1, 2)});
    bool const result = lever::measure_theory::total_mass(
                            proba::conditional(coin, lever::sets::interval<std::int64_t>(2 * one, 5))) == 1;
#elif LEVER_TEST_CASE == 22
    bool const result = laws::categorical<rational>({.probabilities = {rational(1, 2), rational(one, 3)}}).mean() > 0;
#elif LEVER_TEST_CASE == 23
    bool const result = laws::categorical<rational>({.probabilities = {rational(3, 2), rational(-one, 2)}}).mean() > 0;
#elif LEVER_TEST_CASE == 24
    bool const result = laws::categorical<rational>({.weights = {rational(0), rational(0 * one)}}).mean() > 0;
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result ? 0 : 1;
}
