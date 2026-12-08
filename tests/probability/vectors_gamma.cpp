// The gamma family over double (gamma, χ², beta, Student, Fisher; design/decisions.md S24) against
// the reference vectors (tools/references/probability.py: mpmath and exact rationals, rank 1), within
// their published guarantees: correctly rounded moments, densities, distribution and survival
// functions, quantiles and skewnesses within 0.51 ulp, log_pdf and entropies within 1 ulp; at run
// time, and a stride in constant evaluation (the incomplete gamma and beta functions take many steps:
// tests/CMakeLists.txt raises the limits for this file).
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

constexpr laws::gamma<> gamma_of(law_case const& c) { return laws::gamma({.shape = as_double(c.a), .rate = as_double(c.b)}); }
constexpr laws::chi_squared<> chi_squared_of(law_case const& c) { return laws::chi_squared({.degrees_of_freedom = as_double(c.a)}); }
constexpr laws::beta<> beta_of(law_case const& c) { return laws::beta({.alpha = as_double(c.a), .beta = as_double(c.b)}); }
constexpr laws::student_t<> student_t_of(law_case const& c) { return laws::student_t({.degrees_of_freedom = as_double(c.a)}); }
constexpr laws::fisher_f<> fisher_f_of(law_case const& c) { return laws::fisher_f({.d1 = as_double(c.a), .d2 = as_double(c.b)}); }

// The moments by number: 0 mean, 1 variance, 2 mode, 3 skewness, 4 excess kurtosis, 5 entropy.
template <class L>
constexpr double moment_of(L const& law, double which) {
    if (which == 0) {
        return law.mean();
    }
    if (which == 1) {
        return law.variance();
    }
    if (which == 2) {
        return law.mode();
    }
    if (which == 3) {
        return law.skewness(lever::approximate);
    }
    if (which == 4) {
        return law.excess_kurtosis();
    }
    return law.entropy(lever::approximate);
}

#define LEVER_TEST_FUNCTIONS(name)                                                                                     \
    constexpr auto name##_pdf = [](law_case const& c) { return name##_of(c).pdf(as_double(c.x), lever::approximate); };                     \
    constexpr auto name##_log_pdf = [](law_case const& c) { return name##_of(c).log_pdf(as_double(c.x), lever::approximate); };             \
    constexpr auto name##_cdf = [](law_case const& c) { return name##_of(c).cdf(as_double(c.x), lever::approximate); };                     \
    constexpr auto name##_ccdf = [](law_case const& c) { return name##_of(c).ccdf(as_double(c.x), lever::approximate); };                   \
    constexpr auto name##_quantile = [](law_case const& c) { return name##_of(c).quantile(as_double(c.x), lever::approximate); };           \
    constexpr auto name##_cquantile = [](law_case const& c) { return name##_of(c).cquantile(as_double(c.x), lever::approximate); };         \
    constexpr auto name##_moment = [](law_case const& c) { return moment_of(name##_of(c), as_double(c.x)); };

LEVER_TEST_FUNCTIONS(gamma)
LEVER_TEST_FUNCTIONS(chi_squared)
LEVER_TEST_FUNCTIONS(beta)
LEVER_TEST_FUNCTIONS(student_t)
LEVER_TEST_FUNCTIONS(fisher_f)
#undef LEVER_TEST_FUNCTIONS

static_assert(stride_holds<reference::gamma_pdf, gamma_pdf>(strided(reference::gamma_pdf)));
static_assert(stride_holds<reference::gamma_cdf, gamma_cdf>(strided(reference::gamma_cdf)));
static_assert(stride_holds<reference::gamma_ccdf, gamma_ccdf>(strided(reference::gamma_ccdf)));
static_assert(stride_holds<reference::gamma_quantile, gamma_quantile>(strided(reference::gamma_quantile)));
static_assert(stride_holds<reference::gamma_moments, gamma_moment>(strided(reference::gamma_moments)));
static_assert(stride_holds<reference::chi_squared_cdf, chi_squared_cdf>(strided(reference::chi_squared_cdf)));
static_assert(stride_holds<reference::beta_pdf, beta_pdf>(strided(reference::beta_pdf)));
static_assert(stride_holds<reference::beta_cdf, beta_cdf>(strided(reference::beta_cdf)));
static_assert(stride_holds<reference::beta_moments, beta_moment>(strided(reference::beta_moments)));
static_assert(stride_holds<reference::student_t_pdf, student_t_pdf>(strided(reference::student_t_pdf)));
static_assert(stride_holds<reference::student_t_cdf, student_t_cdf>(strided(reference::student_t_cdf)));
static_assert(stride_holds<reference::student_t_quantile, student_t_quantile>(strided(reference::student_t_quantile)));
static_assert(stride_holds<reference::fisher_f_pdf, fisher_f_pdf>(strided(reference::fisher_f_pdf)));
static_assert(stride_holds<reference::fisher_f_cdf, fisher_f_cdf>(strided(reference::fisher_f_cdf)));

} // namespace

int main() {
    int failures = 0;
#define LEVER_TEST_TABLES(name)                                                                                        \
    failures += failures_of(#name " pdf", reference::name##_pdf, name##_pdf);                                         \
    failures += failures_of(#name " log_pdf", reference::name##_log_pdf, name##_log_pdf);                             \
    failures += failures_of(#name " cdf", reference::name##_cdf, name##_cdf);                                         \
    failures += failures_of(#name " ccdf", reference::name##_ccdf, name##_ccdf);                                      \
    failures += failures_of(#name " quantile", reference::name##_quantile, name##_quantile);                          \
    failures += failures_of(#name " cquantile", reference::name##_cquantile, name##_cquantile);                       \
    failures += failures_of(#name " moments", reference::name##_moments, name##_moment);
    LEVER_TEST_TABLES(gamma)
    LEVER_TEST_TABLES(chi_squared)
    LEVER_TEST_TABLES(beta)
    LEVER_TEST_TABLES(student_t)
    LEVER_TEST_TABLES(fisher_f)
#undef LEVER_TEST_TABLES
    LEVER_TEST_CHECK(failures == 0);
    return LEVER_TEST_RESULT();
}
