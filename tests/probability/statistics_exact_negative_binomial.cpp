// Statistical tests of the draws of the laws: the exact draw of the negative binomial law over lever::rational, by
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
    laws::negative_binomial<rational> const exact_negative_binomial({.successes = 3, .p = rational(1, 3)});
    s.goodness_of_fit("negative_binomial<rational>(3, 1/3)", categories_of(exact_negative_binomial, 0, 16), n_exact,
                      discrete_experiment(exact_negative_binomial, 0, 16));
    return s.verdict();
}
