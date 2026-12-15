// Statistical tests of the draws of the laws: the exact draw of the beta-binomial law over lever::rational, by
// inversion (exact rationals at each step: the slowest draws, one law per executable so that each
// stays far below ctest's per-test limit under MSVC's debug build, issue #56). See
// statistics_support.hpp; the hypotheses of this executable are counted in tests/CMakeLists.txt.
#include "statistics_support.hpp"

namespace {
using namespace lever::test::probability_statistics;
} // namespace

int main() {
    lever::test::statistics::session s;
    constexpr std::uint64_t n_exact = (std::uint64_t{1} << 16) / 8;
    laws::beta_binomial<rational> const exact_beta_binomial({.trials = 10, .alpha = rational(3, 2), .beta = rational(2)});
    s.goodness_of_fit("beta_binomial<rational>(10, 3/2, 2)", categories_of(exact_beta_binomial, 0, 10), n_exact,
                      discrete_experiment(exact_beta_binomial, 0, 10));
    return s.verdict();
}
