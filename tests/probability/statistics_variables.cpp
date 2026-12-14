// Statistical tests of the draws of the laws: sums of variables at one outcome, independence (see statistics_support.hpp; the hypotheses of
// this executable are counted in tests/CMakeLists.txt).
#include "statistics_support.hpp"

namespace {
using namespace lever::test::probability_statistics;
} // namespace

int main() {
    lever::test::statistics::session s;
    constexpr std::uint64_t n = std::uint64_t{1} << 16;

    std::vector<double> bounds;
    // A sum of independent variables at one outcome: X + Y of N(0, 1) each is N(0, 2); 2 + 1.5 X − Y
    // of the same X, Y is N(2, 3.25) (the occurrences of X take one value).
    laws::normal const standard({.mean = 0, .stddev = 1});
    laws::normal const sum_law({.mean = 0, .stddev = 0x1.6a09e667f3bcdp+0});
    auto const ps = bins_of(sum_law, 32, bounds);
    s.goodness_of_fit("X + Y, X and Y N(0, 1)", ps, n, continuous_experiment(bounds, [standard](proba::space& omega) {
                          proba::variable const X(omega, standard);
                          proba::variable const Y(omega, standard);
                          return X + Y;
                      }));
    laws::normal const combination_law({.mean = 2, .stddev = 0x1.cd82b446159f3p+0}); // √3.25
    auto const pc = bins_of(combination_law, 32, bounds);
    s.goodness_of_fit("2 + 2.5 X − X − Y", pc, n, continuous_experiment(bounds, [standard](proba::space& omega) {
                          proba::variable const X(omega, standard);
                          proba::variable const Y(omega, standard);
                          return 2.0 + 2.5 * X - X - Y;
                      }));
    // Two variables at one outcome are independent: the joint frequencies of two fair coins.
    s.goodness_of_fit("independence of two variables at one outcome", {0.25, 0.25, 0.25, 0.25}, n,
                      [](philox4x64 gen, std::uint64_t trials) {
                          proba::space omega;
                          proba::variable const A(omega, laws::bernoulli({.p = 0.5}));
                          proba::variable const B(omega, laws::bernoulli({.p = 0.5}));
                          counts c(4, 0);
                          for (std::uint64_t i = 0; i < trials; ++i) {
                              proba::outcome const w(omega, gen);
                              ++c[static_cast<std::size_t>(2 * A(w) + B(w))];
                          }
                          return c;
                      });
    return s.verdict();
}
