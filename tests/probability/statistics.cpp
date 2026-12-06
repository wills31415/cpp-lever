// Statistical tests of the draws of the laws (charter §2.2 rank 4; R5: tests/support/statistics.hpp,
// design/decisions.md S16 and S23). The exact draws are proven elsewhere, given uniform independent
// words (tests/probability/variables.cpp and continuous.cpp, on chosen words); here the words are
// Philox's, and the approximate draws (binomial, geometric, Poisson, uniform over double) have only
// these tests. Each hypothesis: "the frequencies of the categories follow the law", the categories'
// probabilities computed from the law's own functions (exact over lever::rational), rejected or not
// at the session's level. Every draw goes through a variable at a new outcome of the generator.
#include <lever/probability.hpp>
#include <lever/rational.hpp>

#include "../support/statistics.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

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
        p.push_back(as_double(law.cdf(first - 1)));
    }
    for (std::int64_t k = first; k < last; ++k) {
        p.push_back(as_double(law.pmf(k)));
    }
    p.push_back(as_double(law.ccdf(last - 1)));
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
            std::int64_t const k = X(g);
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
        bounds.push_back(law.quantile(static_cast<double>(i) / static_cast<double>(m)));
    }
    std::vector<double> p;
    double previous = 0;
    for (double const b : bounds) {
        double const f = law.cdf(b);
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
            double const x = variable(g);
            std::size_t bin = 0;
            while (bin < bounds.size() && x > bounds[bin]) { // the bins ]b_{i−1}, b_i]
                ++bin;
            }
            ++c[bin];
        }
        return c;
    };
}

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

    // Laws on ℝ: 32 equiprobable bins.
    std::vector<double> bounds;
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
    // A sum of independent variables at one outcome: X + Y of N(0, 1) each is N(0, 2); 2 + 1.5 X − Y
    // of the same X, Y is N(2, 3.25) (the occurrences of X take one value).
    laws::normal const standard({.mean = 0, .stddev = 1});
    laws::normal const sum_law({.mean = 0, .stddev = 0x1.6a09e667f3bcdp+0});
    auto const ps = bins_of(sum_law, 32, bounds);
    s.goodness_of_fit("X + Y, X and Y N(0, 1)", ps, n, continuous_experiment(bounds, [standard](prob::space& omega) {
                          prob::variable const X(omega, standard);
                          prob::variable const Y(omega, standard);
                          return X + Y;
                      }));
    laws::normal const combination_law({.mean = 2, .stddev = 0x1.cd82b446159f3p+0}); // √3.25
    auto const pc = bins_of(combination_law, 32, bounds);
    s.goodness_of_fit("2 + 2.5 X − X − Y", pc, n, continuous_experiment(bounds, [standard](prob::space& omega) {
                          prob::variable const X(omega, standard);
                          prob::variable const Y(omega, standard);
                          return 2.0 + 2.5 * X - X - Y;
                      }));
    // Two variables at one outcome are independent: the joint frequencies of two fair coins.
    s.goodness_of_fit("independence of two variables at one outcome", {0.25, 0.25, 0.25, 0.25}, n,
                      [](philox4x64 gen, std::uint64_t trials) {
                          prob::space omega;
                          prob::variable const A(omega, laws::bernoulli({.p = 0.5}));
                          prob::variable const B(omega, laws::bernoulli({.p = 0.5}));
                          counts c(4, 0);
                          for (std::uint64_t i = 0; i < trials; ++i) {
                              prob::outcome const w(omega, gen);
                              ++c[static_cast<std::size_t>(2 * A(w) + B(w))];
                          }
                          return c;
                      });
    return s.verdict();
}
