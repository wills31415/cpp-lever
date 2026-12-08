// The laws on ℝ over double against the reference vectors (tools/references/probability.py: mpmath
// and exact rationals, rank 1), within their published guarantees: correctly rounded moments,
// densities, distribution and survival functions and quantiles within 0.51 ulp, log_pdf and
// entropies within 1 ulp; at run time, and a stride in constant evaluation.
#include <lever/probability.hpp>

#include "../support/check.hpp"
#include "check.hpp"

namespace {

namespace laws = lever::probability::laws;
namespace reference = lever::test::probability_vectors;
using lever::test::probability::as_double;
using lever::test::probability::failures_of;
using lever::test::probability::law_case;
using lever::test::probability::stride_holds;
using lever::test::probability::strided;

constexpr laws::uniform<> uniform_of(law_case const& c) {
    return laws::uniform({.lower = as_double(c.a), .upper = as_double(c.b)});
}
constexpr laws::exponential<> exponential_of(law_case const& c) { return laws::exponential({.rate = as_double(c.a)}); }
constexpr laws::normal<> normal_of(law_case const& c) {
    return laws::normal({.mean = as_double(c.a), .stddev = as_double(c.b)});
}

constexpr auto uniform_pdf = [](law_case const& c) { return uniform_of(c).pdf(as_double(c.x), lever::approximate); };
constexpr auto uniform_cdf = [](law_case const& c) { return uniform_of(c).cdf(as_double(c.x), lever::approximate); };
constexpr auto uniform_ccdf = [](law_case const& c) { return uniform_of(c).ccdf(as_double(c.x), lever::approximate); };
constexpr auto uniform_quantile = [](law_case const& c) { return uniform_of(c).quantile(as_double(c.x), lever::approximate); };
constexpr auto uniform_cquantile = [](law_case const& c) { return uniform_of(c).cquantile(as_double(c.x), lever::approximate); };
constexpr auto uniform_entropy = [](law_case const& c) { return uniform_of(c).entropy(lever::approximate); };
constexpr auto uniform_moment = [](law_case const& c) {
    auto const law = uniform_of(c);
    return as_double(c.x) == 0 ? law.mean() : law.variance();
};

constexpr auto exponential_pdf = [](law_case const& c) { return exponential_of(c).pdf(as_double(c.x), lever::approximate); };
constexpr auto exponential_log_pdf = [](law_case const& c) { return exponential_of(c).log_pdf(as_double(c.x), lever::approximate); };
constexpr auto exponential_cdf = [](law_case const& c) { return exponential_of(c).cdf(as_double(c.x), lever::approximate); };
constexpr auto exponential_ccdf = [](law_case const& c) { return exponential_of(c).ccdf(as_double(c.x), lever::approximate); };
constexpr auto exponential_quantile = [](law_case const& c) { return exponential_of(c).quantile(as_double(c.x), lever::approximate); };
constexpr auto exponential_cquantile = [](law_case const& c) { return exponential_of(c).cquantile(as_double(c.x), lever::approximate); };
constexpr auto exponential_moment = [](law_case const& c) {
    auto const law = exponential_of(c);
    double const which = as_double(c.x);
    return which == 0 ? law.mean() : which == 1 ? law.variance() : which == 2 ? law.median(lever::approximate) : law.entropy(lever::approximate);
};

constexpr auto normal_pdf = [](law_case const& c) { return normal_of(c).pdf(as_double(c.x), lever::approximate); };
constexpr auto normal_log_pdf = [](law_case const& c) { return normal_of(c).log_pdf(as_double(c.x), lever::approximate); };
constexpr auto normal_cdf = [](law_case const& c) { return normal_of(c).cdf(as_double(c.x), lever::approximate); };
constexpr auto normal_ccdf = [](law_case const& c) { return normal_of(c).ccdf(as_double(c.x), lever::approximate); };
constexpr auto normal_quantile = [](law_case const& c) { return normal_of(c).quantile(as_double(c.x), lever::approximate); };
constexpr auto normal_cquantile = [](law_case const& c) { return normal_of(c).cquantile(as_double(c.x), lever::approximate); };
constexpr auto normal_moment = [](law_case const& c) {
    auto const law = normal_of(c);
    return as_double(c.x) == 1 ? law.variance() : law.entropy(lever::approximate);
};

static_assert(stride_holds<reference::uniform_cdf, uniform_cdf>(strided(reference::uniform_cdf)));
static_assert(stride_holds<reference::uniform_quantile, uniform_quantile>(strided(reference::uniform_quantile)));
static_assert(stride_holds<reference::exponential_pdf, exponential_pdf>(strided(reference::exponential_pdf)));
static_assert(stride_holds<reference::exponential_cdf, exponential_cdf>(strided(reference::exponential_cdf)));
static_assert(stride_holds<reference::exponential_quantile, exponential_quantile>(strided(reference::exponential_quantile)));
static_assert(stride_holds<reference::exponential_moments, exponential_moment>(strided(reference::exponential_moments)));
static_assert(stride_holds<reference::normal_pdf, normal_pdf>(strided(reference::normal_pdf)));
static_assert(stride_holds<reference::normal_cdf, normal_cdf>(strided(reference::normal_cdf)));
static_assert(stride_holds<reference::normal_ccdf, normal_ccdf>(strided(reference::normal_ccdf)));
static_assert(stride_holds<reference::normal_quantile, normal_quantile>(strided(reference::normal_quantile)));
static_assert(stride_holds<reference::normal_moments, normal_moment>(strided(reference::normal_moments)));

} // namespace

int main() {
    int failures = 0;
    failures += failures_of("uniform pdf", reference::uniform_pdf, uniform_pdf);
    failures += failures_of("uniform cdf", reference::uniform_cdf, uniform_cdf);
    failures += failures_of("uniform ccdf", reference::uniform_ccdf, uniform_ccdf);
    failures += failures_of("uniform quantile", reference::uniform_quantile, uniform_quantile);
    failures += failures_of("uniform cquantile", reference::uniform_cquantile, uniform_cquantile);
    failures += failures_of("uniform entropy", reference::uniform_entropy, uniform_entropy);
    failures += failures_of("uniform moments", reference::uniform_moments, uniform_moment);
    failures += failures_of("exponential pdf", reference::exponential_pdf, exponential_pdf);
    failures += failures_of("exponential log_pdf", reference::exponential_log_pdf, exponential_log_pdf);
    failures += failures_of("exponential cdf", reference::exponential_cdf, exponential_cdf);
    failures += failures_of("exponential ccdf", reference::exponential_ccdf, exponential_ccdf);
    failures += failures_of("exponential quantile", reference::exponential_quantile, exponential_quantile);
    failures += failures_of("exponential cquantile", reference::exponential_cquantile, exponential_cquantile);
    failures += failures_of("exponential moments", reference::exponential_moments, exponential_moment);
    failures += failures_of("normal pdf", reference::normal_pdf, normal_pdf);
    failures += failures_of("normal log_pdf", reference::normal_log_pdf, normal_log_pdf);
    failures += failures_of("normal cdf", reference::normal_cdf, normal_cdf);
    failures += failures_of("normal ccdf", reference::normal_ccdf, normal_ccdf);
    failures += failures_of("normal quantile", reference::normal_quantile, normal_quantile);
    failures += failures_of("normal cquantile", reference::normal_cquantile, normal_cquantile);
    failures += failures_of("normal moments", reference::normal_moments, normal_moment);
    LEVER_TEST_CHECK(failures == 0);
    return LEVER_TEST_RESULT();
}
