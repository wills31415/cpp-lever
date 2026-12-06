// Statistical tests of the draws of the laws: the laws on ℝ, the gamma family included (see statistics_support.hpp; the hypotheses of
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
    s.goodness_of_fit("uniform(2, 6)", pu, n, continuous_experiment(bounds, [u](prob::space& omega) { return prob::variable(omega, u); }));
    laws::exponential const e({.rate = 2});
    auto const pe = bins_of(e, 32, bounds);
    s.goodness_of_fit("exponential(2), exact", pe, n,
                      continuous_experiment(bounds, [e](prob::space& omega) { return prob::variable(omega, e); }));
    laws::normal const z({.mean = 1, .stddev = 2});
    auto const pz = bins_of(z, 32, bounds);
    s.goodness_of_fit("normal(1, 2), exact", pz, n, continuous_experiment(bounds, [z](prob::space& omega) { return prob::variable(omega, z); }));
    // The gamma family (S24): approximate draws, each regime of Marsaglia and Tsang's method.
    auto const fit = [&s, &bounds](char const* name, auto const& law) {
        auto const probabilities = bins_of(law, 32, bounds);
        s.goodness_of_fit(name, probabilities, n,
                          continuous_experiment(bounds, [law](prob::space& omega) { return prob::variable(omega, law); }));
    };
    fit("gamma(2.5, 2)", laws::gamma({.shape = 2.5, .rate = 2}));
    fit("gamma(0.3, 1), Γ(a + 1) U^(1/a)", laws::gamma({.shape = 0.3, .rate = 1}));
    fit("chi_squared(3)", laws::chi_squared({.degrees_of_freedom = 3}));
    fit("beta(2, 5)", laws::beta({.alpha = 2, .beta = 5}));
    fit("beta(0.5, 0.25), in logarithms", laws::beta({.alpha = 0.5, .beta = 0.25}));
    fit("student_t(5)", laws::student_t({.degrees_of_freedom = 5}));
    fit("student_t(0.7)", laws::student_t({.degrees_of_freedom = 0.7}));
    fit("fisher_f(5, 10)", laws::fisher_f({.d1 = 5, .d2 = 10}));
    fit("fisher_f(1, 0.5), in logarithms", laws::fisher_f({.d1 = 1, .d2 = 0.5}));
    return s.verdict();
}
