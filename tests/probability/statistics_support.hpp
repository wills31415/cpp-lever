// Helpers of the statistical tests of the laws (tests/probability/statistics_*.cpp; charter §2.2 rank 4;
// R5: tests/support/statistics.hpp, design/decisions.md S16 and S23). Each hypothesis: "the
// frequencies of the categories follow the law", the categories' probabilities computed from the
// law's own functions (exact over lever::rational), rejected or not at the session's level. Every
// draw goes through a variable at a new outcome of the generator. The tests are split by family so
// that each stays far below ctest's per-test limit in the slowest configuration (issue #56).
#pragma once

#include <lever/probability.hpp>
#include <lever/rational.hpp>

#include "../support/statistics.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace lever::test::probability_statistics {

namespace prob = lever::probability;
namespace laws = lever::probability::laws;
using lever::rational;
using lever::generators::philox4x64;
using counts = std::vector<std::uint64_t>;

// A law on ℤ: the categories k = first … last − 1 and the two tails (k < first, k ≥ last) where
// they have mass.
template <class L>
std::vector<double> categories_of(L const& law, std::int64_t first, std::int64_t last) {
    std::vector<double> p;
    auto const as_double = [](auto const& x) { return static_cast<double>(x); };
    if (first > law.support().lower()) {
        p.push_back(as_double(law.cdf(first - 1, lever::approximate)));
    }
    for (std::int64_t k = first; k < last; ++k) {
        p.push_back(as_double(law.pmf(k, lever::approximate)));
    }
    p.push_back(as_double(law.ccdf(last - 1, lever::approximate)));
    return p;
}

template <class L>
auto discrete_experiment(L law, std::int64_t first, std::int64_t last) {
    bool const lower_tail = first > law.support().lower();
    return [law, first, last, lower_tail](philox4x64 g, std::uint64_t n) {
        prob::space omega;
        prob::variable const X(omega, law);
        counts c(static_cast<std::size_t>(last - first) + 1 + (lower_tail ? 1 : 0), 0);
        for (std::uint64_t i = 0; i < n; ++i) {
            std::int64_t const k = X(g, lever::approximate);
            std::size_t const bin = k < first ? 0 : k >= last ? c.size() - 1 : static_cast<std::size_t>(k - first) + (lower_tail ? 1 : 0);
            ++c[bin];
        }
        return c;
    };
}

// A law on ℝ: m equiprobable bins, bounded by its quantiles i/m; the bin of x counted by its
// distribution function (the probabilities are those of the cdf at the computed bounds).
template <class L>
std::vector<double> bins_of(L const& law, std::size_t m, std::vector<double>& bounds) {
    bounds.clear();
    for (std::size_t i = 1; i < m; ++i) {
        bounds.push_back(law.quantile(static_cast<double>(i) / static_cast<double>(m), lever::approximate));
    }
    std::vector<double> p;
    double previous = 0;
    for (double const b : bounds) {
        double const f = law.cdf(b, lever::approximate);
        p.push_back(f - previous);
        previous = f;
    }
    p.push_back(1 - previous);
    return p;
}

template <class X>
auto continuous_experiment(std::vector<double> bounds, X make) {
    return [bounds, make](philox4x64 g, std::uint64_t n) {
        prob::space omega;
        auto const variable = make(omega);
        counts c(bounds.size() + 1, 0);
        for (std::uint64_t i = 0; i < n; ++i) {
            double const x = variable(g, lever::approximate);
            std::size_t bin = 0;
            while (bin < bounds.size() && x > bounds[bin]) { // the bins ]b_{i−1}, b_i]
                ++bin;
            }
            ++c[bin];
        }
        return c;
    };
}

} // namespace lever::test::probability_statistics
