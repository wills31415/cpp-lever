// The laws on ℤ over double against the reference vectors (tools/references/probability.py: mpmath
// and exact rationals, rank 1), within their published guarantees: correctly rounded moments and
// quantiles, masses, distribution and survival functions within 0.51 ulp, log_pmf and entropies
// within 1 ulp; at run time, and a stride in constant evaluation.
#include <lever/probability.hpp>

#include "../support/check.hpp"
#include "check.hpp"

#include <cstdint>
#include <iterator>

namespace {

namespace laws = lever::probability::laws;
namespace reference = lever::test::probability_vectors;
using lever::test::probability::as_double;
using lever::test::probability::as_integer;
using lever::test::probability::failures_of;
using lever::test::probability::law_case;
using lever::test::probability::stride_holds;
using lever::test::probability::strided;

constexpr laws::discrete_uniform<> discrete_uniform_of(law_case const& c) {
    return laws::discrete_uniform({.lower = as_integer(c.a), .upper = as_integer(c.b)});
}
constexpr laws::binomial<> binomial_of(law_case const& c) {
    return laws::binomial({.trials = as_integer(c.a), .p = as_double(c.b)});
}
constexpr laws::geometric<> geometric_of(law_case const& c) { return laws::geometric({.p = as_double(c.a)}); }
constexpr laws::poisson<> poisson_of(law_case const& c) { return laws::poisson({.mean = as_double(c.a)}); }
constexpr laws::bernoulli<> bernoulli_of(law_case const& c) { return laws::bernoulli({.p = as_double(c.a)}); }

constexpr auto du_pmf = [](law_case const& c) { return discrete_uniform_of(c).pmf(as_integer(c.x), lever::approximate); };
constexpr auto du_cdf = [](law_case const& c) { return discrete_uniform_of(c).cdf(as_integer(c.x), lever::approximate); };
constexpr auto du_ccdf = [](law_case const& c) { return discrete_uniform_of(c).ccdf(as_integer(c.x), lever::approximate); };
constexpr auto du_log_pmf = [](law_case const& c) { return discrete_uniform_of(c).log_pmf(as_integer(c.x), lever::approximate); };
constexpr auto du_moment = [](law_case const& c) {
    auto const law = discrete_uniform_of(c);
    return c.x == 0 ? law.mean() : c.x == 1 ? law.variance() : law.entropy(lever::approximate);
};
// The quantile, an integer: its two's complement word (the vectors hold the word, not a double).
constexpr auto du_quantile = [](law_case const& c) { return discrete_uniform_of(c).quantile(as_double(c.x)); };

constexpr auto bernoulli_variance = [](law_case const& c) { return bernoulli_of(c).variance(); };
constexpr auto bernoulli_entropy = [](law_case const& c) { return bernoulli_of(c).entropy(lever::approximate); };
constexpr auto bernoulli_log_pmf = [](law_case const& c) { return bernoulli_of(c).log_pmf(as_integer(c.x)); };

constexpr auto binomial_pmf = [](law_case const& c) { return binomial_of(c).pmf(as_integer(c.x), lever::approximate); };
constexpr auto binomial_log_pmf = [](law_case const& c) { return binomial_of(c).log_pmf(as_integer(c.x), lever::approximate); };
constexpr auto binomial_cdf = [](law_case const& c) { return binomial_of(c).cdf(as_integer(c.x), lever::approximate); };
constexpr auto binomial_ccdf = [](law_case const& c) { return binomial_of(c).ccdf(as_integer(c.x), lever::approximate); };
constexpr auto binomial_moment = [](law_case const& c) {
    auto const law = binomial_of(c);
    return c.x == 0 ? law.mean() : c.x == 1 ? law.variance() : c.x == 2 ? law.excess_kurtosis() : law.skewness(lever::approximate);
};
constexpr auto binomial_quantile = [](law_case const& c) { return binomial_of(c).quantile(as_double(c.x), lever::approximate); };

constexpr auto geometric_pmf = [](law_case const& c) { return geometric_of(c).pmf(as_integer(c.x), lever::approximate); };
constexpr auto geometric_log_pmf = [](law_case const& c) { return geometric_of(c).log_pmf(as_integer(c.x), lever::approximate); };
constexpr auto geometric_cdf = [](law_case const& c) { return geometric_of(c).cdf(as_integer(c.x), lever::approximate); };
constexpr auto geometric_ccdf = [](law_case const& c) { return geometric_of(c).ccdf(as_integer(c.x), lever::approximate); };
constexpr auto geometric_moment = [](law_case const& c) {
    auto const law = geometric_of(c);
    return c.x == 0 ? law.mean() : c.x == 1 ? law.variance() : c.x == 2 ? law.excess_kurtosis() : law.entropy(lever::approximate);
};
constexpr auto geometric_quantile = [](law_case const& c) { return geometric_of(c).quantile(as_double(c.x), lever::approximate); };

constexpr auto poisson_pmf = [](law_case const& c) { return poisson_of(c).pmf(as_integer(c.x), lever::approximate); };
constexpr auto poisson_log_pmf = [](law_case const& c) { return poisson_of(c).log_pmf(as_integer(c.x), lever::approximate); };
constexpr auto poisson_cdf = [](law_case const& c) { return poisson_of(c).cdf(as_integer(c.x), lever::approximate); };
constexpr auto poisson_ccdf = [](law_case const& c) { return poisson_of(c).ccdf(as_integer(c.x), lever::approximate); };
constexpr auto poisson_moment = [](law_case const& c) { return poisson_of(c).excess_kurtosis(); };
constexpr auto poisson_quantile = [](law_case const& c) { return poisson_of(c).quantile(as_double(c.x), lever::approximate); };

// A quantile of a law on ℤ: the vector holds the bits of the integer as a double, except the
// discrete uniform law's (its integers exceed 2^53): the word itself.
int quantile_words(char const* name, law_case const (&cases)[std::size(reference::discrete_uniform_quantile)]) {
    int count = 0;
    for (auto const& c : cases) {
        if (du_quantile(c) != as_integer(c.rounded)) {
            std::fprintf(stderr, "%s(%#llx, %#llx, %a) = %lld, expected %lld\n", name, static_cast<unsigned long long>(c.a),
                         static_cast<unsigned long long>(c.b), as_double(c.x), static_cast<long long>(du_quantile(c)),
                         static_cast<long long>(as_integer(c.rounded)));
            ++count;
        }
    }
    std::printf("%-28s %4zu cases, exact\n", name, std::size(cases));
    return count;
}

// A stride of every table in constant evaluation.
static_assert(stride_holds<reference::discrete_uniform_pmf, du_pmf>(strided(reference::discrete_uniform_pmf)));
static_assert(stride_holds<reference::discrete_uniform_cdf, du_cdf>(strided(reference::discrete_uniform_cdf)));
static_assert(stride_holds<reference::discrete_uniform_moments, du_moment>(strided(reference::discrete_uniform_moments)));
static_assert(stride_holds<reference::bernoulli_entropy, bernoulli_entropy>(strided(reference::bernoulli_entropy)));
static_assert(stride_holds<reference::binomial_pmf, binomial_pmf>(strided(reference::binomial_pmf)));
static_assert(stride_holds<reference::binomial_log_pmf, binomial_log_pmf>(strided(reference::binomial_log_pmf)));
static_assert(stride_holds<reference::binomial_cdf, binomial_cdf>(strided(reference::binomial_cdf)));
static_assert(stride_holds<reference::binomial_moments, binomial_moment>(strided(reference::binomial_moments)));
static_assert(stride_holds<reference::geometric_pmf, geometric_pmf>(strided(reference::geometric_pmf)));
static_assert(stride_holds<reference::geometric_cdf, geometric_cdf>(strided(reference::geometric_cdf)));
static_assert(stride_holds<reference::geometric_moments, geometric_moment>(strided(reference::geometric_moments)));
static_assert(stride_holds<reference::geometric_quantile, geometric_quantile>(strided(reference::geometric_quantile)));
static_assert(stride_holds<reference::poisson_pmf, poisson_pmf>(strided(reference::poisson_pmf)));
static_assert(stride_holds<reference::poisson_ccdf, poisson_ccdf>(strided(reference::poisson_ccdf)));

} // namespace

int main() {
    int failures = 0;
    failures += failures_of("discrete_uniform pmf", reference::discrete_uniform_pmf, du_pmf);
    failures += failures_of("discrete_uniform cdf", reference::discrete_uniform_cdf, du_cdf);
    failures += failures_of("discrete_uniform ccdf", reference::discrete_uniform_ccdf, du_ccdf);
    failures += failures_of("discrete_uniform log_pmf", reference::discrete_uniform_log_pmf, du_log_pmf);
    failures += failures_of("discrete_uniform moments", reference::discrete_uniform_moments, du_moment);
    failures += quantile_words("discrete_uniform quantile", reference::discrete_uniform_quantile);
    failures += failures_of("bernoulli variance", reference::bernoulli_variance, bernoulli_variance);
    failures += failures_of("bernoulli entropy", reference::bernoulli_entropy, bernoulli_entropy);
    failures += failures_of("bernoulli log_pmf", reference::bernoulli_log_pmf, bernoulli_log_pmf);
    failures += failures_of("binomial pmf", reference::binomial_pmf, binomial_pmf);
    failures += failures_of("binomial log_pmf", reference::binomial_log_pmf, binomial_log_pmf);
    failures += failures_of("binomial cdf", reference::binomial_cdf, binomial_cdf);
    failures += failures_of("binomial ccdf", reference::binomial_ccdf, binomial_ccdf);
    failures += failures_of("binomial moments", reference::binomial_moments, binomial_moment);
    failures += failures_of("binomial quantile", reference::binomial_quantile, binomial_quantile);
    failures += failures_of("geometric pmf", reference::geometric_pmf, geometric_pmf);
    failures += failures_of("geometric log_pmf", reference::geometric_log_pmf, geometric_log_pmf);
    failures += failures_of("geometric cdf", reference::geometric_cdf, geometric_cdf);
    failures += failures_of("geometric ccdf", reference::geometric_ccdf, geometric_ccdf);
    failures += failures_of("geometric moments", reference::geometric_moments, geometric_moment);
    failures += failures_of("geometric quantile", reference::geometric_quantile, geometric_quantile);
    failures += failures_of("poisson pmf", reference::poisson_pmf, poisson_pmf);
    failures += failures_of("poisson log_pmf", reference::poisson_log_pmf, poisson_log_pmf);
    failures += failures_of("poisson cdf", reference::poisson_cdf, poisson_cdf);
    failures += failures_of("poisson ccdf", reference::poisson_ccdf, poisson_ccdf);
    failures += failures_of("poisson moments", reference::poisson_moments, poisson_moment);
    failures += failures_of("poisson quantile", reference::poisson_quantile, poisson_quantile);
    LEVER_TEST_CHECK(failures == 0);
    return LEVER_TEST_RESULT();
}
