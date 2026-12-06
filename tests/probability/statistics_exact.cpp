// Statistical tests of the draws of the laws: the exact draws over lever::rational (see statistics_support.hpp; the hypotheses of
// this executable are counted in tests/CMakeLists.txt).
#include "statistics_support.hpp"

namespace {
using namespace lever::test::probability_statistics;
} // namespace

int main() {
    lever::test::statistics::session s;
    constexpr std::uint64_t n = std::uint64_t{1} << 16;

    // Over rational: the exact draws by inversion (slower: exact rationals at each step).
    constexpr std::uint64_t n_exact = n / 8;
    laws::binomial<rational> const exact_binomial({.trials = 10, .p = rational(1, 3)});
    s.goodness_of_fit("binomial<rational>(10, 1/3)", categories_of(exact_binomial, 0, 7), n_exact,
                      discrete_experiment(exact_binomial, 0, 7));
    laws::geometric<rational> const exact_geometric({.p = rational(1, 6)});
    s.goodness_of_fit("geometric<rational>(1/6)", categories_of(exact_geometric, 0, 20), n_exact,
                      discrete_experiment(exact_geometric, 0, 20));
    laws::bernoulli<rational> const exact_coin({.p = rational(1, 3)});
    s.goodness_of_fit("bernoulli<rational>(1/3)", categories_of(exact_coin, 0, 1), n_exact, discrete_experiment(exact_coin, 0, 1));
    return s.verdict();
}
