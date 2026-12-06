// The statistical test helper itself (charter §2.2: the level 4 checks are tested too): its
// p-values against mpmath (tools/references/statistics.py), Holm's procedure and Pearson's
// statistic on cases worked by hand.
#include "../support/check.hpp"
#include "../support/statistics.hpp"
#include "chi_square_vectors.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace stats = lever::test::statistics;

int main() {
    double worst = 0;
    for (auto const& c : lever::test::chi_square_vectors::cases) {
        double const p = stats::chi_square_survival(c.x, c.df);
        double const error = std::fabs(p - c.p) / c.p;
        worst = error > worst ? error : worst;
        if (!(error <= 1e-11)) {
            std::fprintf(stderr, "df = %d, x = %a: p = %.17g, mpmath %.17g\n", c.df, c.x, p, c.p);
        }
        LEVER_TEST_CHECK(error <= 1e-11);
    }
    std::printf("chi-square survival: largest relative error %.3g\n", worst);
    LEVER_TEST_CHECK(stats::chi_square_survival(0, 3) == 1 && stats::chi_square_survival(-1, 3) == 1);

    // Holm at 0.05 over four hypotheses: sorted 0.005 ≤ 0.05/4 and 0.01 ≤ 0.05/3 are rejected;
    // 0.03 > 0.05/2 stops the procedure, so 0.04 is not rejected although 0.04 ≤ 0.05.
    {
        auto const r = stats::holm({0.01, 0.04, 0.03, 0.005}, 0.05);
        LEVER_TEST_CHECK(r == (std::vector<bool>{true, false, false, true}));
        LEVER_TEST_CHECK(stats::holm({0.001, 0.002}, 0.05) == (std::vector<bool>{true, true}));
        LEVER_TEST_CHECK(stats::holm({0.03, 0.026}, 0.05) == (std::vector<bool>{false, false}));
        LEVER_TEST_CHECK(stats::holm({0.5}, 0.05) == (std::vector<bool>{false}) && stats::holm({}, 0.05).empty());
    }

    // Pearson: counts (30, 10, 20) against (1/2, 1/4, 1/4) of 60: (0 + 25 + 25) / 15.
    LEVER_TEST_CHECK(std::fabs(stats::pearson({30, 10, 20}, {0.5, 0.25, 0.25}) - 50.0 / 15) < 1e-15);

    // Power: the hypothesis of tests/random/statistics.cpp rejects the modulo bias it is meant to
    // see. A word modulo n = 3 · 2^62 falls below 2^62 with probability 1/2 (those values have two
    // preimages), not 1/3: at the session's sample size the p-value is far below any level.
    {
        lever::generators::philox4x64 g(1);
        std::vector<std::uint64_t> counts(2, 0);
        for (int i = 0; i < 100000; ++i) {
            ++counts[g() % (std::uint64_t{3} << 62) < (std::uint64_t{1} << 62) ? 0 : 1];
        }
        double const p = stats::chi_square_survival(stats::pearson(counts, {1.0 / 3, 2.0 / 3}), 1);
        LEVER_TEST_CHECK(p < 1e-100);
    }
    return LEVER_TEST_RESULT();
}
