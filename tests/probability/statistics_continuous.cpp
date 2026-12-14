// Statistical tests of the draws of the laws: the uniform, exponential and normal laws on ℝ (see statistics_support.hpp; the hypotheses of
// this executable are counted in tests/CMakeLists.txt).
#include "statistics_support.hpp"

namespace {
using namespace lever::test::probability_statistics;
} // namespace

int main() {
    lever::test::statistics::session s;
    constexpr std::uint64_t n = std::uint64_t{1} << 16;

    std::vector<double> bounds;
    // Laws on ℝ: 32 equiprobable bins.
    laws::uniform const u({.lower = 2, .upper = 6});
    auto const pu = bins_of(u, 32, bounds);
    s.goodness_of_fit("uniform(2, 6)", pu, n, continuous_experiment(bounds, [u](proba::space& omega) { return proba::variable(omega, u); }));
    laws::exponential const e({.rate = 2});
    auto const pe = bins_of(e, 32, bounds);
    s.goodness_of_fit("exponential(2), exact", pe, n,
                      continuous_experiment(bounds, [e](proba::space& omega) { return proba::variable(omega, e); }));
    laws::normal const z({.mean = 1, .stddev = 2});
    auto const pz = bins_of(z, 32, bounds);
    s.goodness_of_fit("normal(1, 2), exact", pz, n, continuous_experiment(bounds, [z](proba::space& omega) { return proba::variable(omega, z); }));
    return s.verdict();
}
