// tgamma, lgamma and digamma in binary64 and binary32, within their published bounds: against the
// reference vectors (mpmath, rank 1) at run time and, on a stride of them, in constant evaluation;
// the exceptional values, exact factorials, the sign of Γ and the recurrences (rank 3).
#include <lever/special.hpp>

#include "../support/check.hpp"
#include "check.hpp"
#include "vectors.hpp"

#include <limits>

namespace {

namespace vectors = lever::test::special_vectors;
using lever::test::same;
using lever::test::stride_holds;
using lever::test::strided;

template <class T>
using unary = T (*)(T);

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr float inff = std::numeric_limits<float>::infinity();
constexpr float nanf = std::numeric_limits<float>::quiet_NaN();

// Exceptional values (Annex F of C for lgamma and tgamma), in constant evaluation.
static_assert(same(lever::lgamma(1.0), 0.0) && same(lever::lgamma(2.0), 0.0) && same(lever::lgamma(1.0f), 0.0f));
static_assert(lever::lgamma(0.0) == inf && lever::lgamma(-0.0) == inf && lever::lgamma(-3.0) == inf && lever::lgamma(-inf) == inf);
static_assert(lever::lgamma(inf) == inf && lever::lgamma(2.6e305) == inf && lever::lgamma(-0x1p60) == inf && same(lever::lgamma(nan), nan));
static_assert(lever::tgamma(0.0) == inf && lever::tgamma(-0.0) == -inf && same(lever::tgamma(-3.0), nan) && same(lever::tgamma(-0x1p60), nan));
static_assert(same(lever::tgamma(-inf), nan) && lever::tgamma(inf) == inf && lever::tgamma(172.0) == inf && same(lever::tgamma(nan), nan));
static_assert(lever::tgamma(0x1p-1074) == inf && lever::tgamma(-0x1p-1074) == -inf && lever::tgamma(-0.0f) == -inff);
static_assert(lever::digamma(0.0) == -inf && lever::digamma(-0.0) == inf && same(lever::digamma(-2.0), nan) && same(lever::digamma(-inf), nan));
static_assert(lever::digamma(inf) == inf && same(lever::digamma(nan), nan) && lever::digamma(0x1p-1074) == -inf && same(lever::digamma(-1.0f), nanf));
static_assert(lever::tgamma(5.0) == 24.0 && lever::tgamma(0.5f) == 0x1.c5bf8ap+0f && lever::lgamma(0.5) == 0x1.250d048e7a1bdp-1);
static_assert(lever::tgamma(35.5f) == inff && lever::lgamma(-inff) == inff);

// Wide contracts, noexcept; the formats only.
static_assert(noexcept(lever::tgamma(1.0)) && noexcept(lever::lgamma(1.0f)) && noexcept(lever::digamma(1.0)));
template <class... A>
concept tgamma_accepts = requires(A... a) { lever::tgamma(a...); };
static_assert(tgamma_accepts<double> && tgamma_accepts<float> && !tgamma_accepts<int> && !tgamma_accepts<long double>);

// The reference vectors in constant evaluation.
static_assert(stride_holds<lever::test::special_stride, vectors::tgamma64, static_cast<unary<double>>(lever::tgamma)>(strided(vectors::tgamma64)));
static_assert(stride_holds<lever::test::special_stride, vectors::tgamma32, static_cast<unary<float>>(lever::tgamma)>(strided(vectors::tgamma32)));
static_assert(stride_holds<lever::test::special_stride, vectors::lgamma64, static_cast<unary<double>>(lever::lgamma)>(strided(vectors::lgamma64)));
static_assert(stride_holds<lever::test::special_stride, vectors::lgamma32, static_cast<unary<float>>(lever::lgamma)>(strided(vectors::lgamma32)));
static_assert(stride_holds<lever::test::special_stride, vectors::digamma64, static_cast<unary<double>>(lever::digamma)>(strided(vectors::digamma64)));
static_assert(stride_holds<lever::test::special_stride, vectors::digamma32, static_cast<unary<float>>(lever::digamma)>(strided(vectors::digamma32)));

// |a − b| ≤ bound, on doubles (a check of a property, not of the vectors).
bool near(double a, double b, double bound) {
    double const d = a - b;
    return d <= bound && -d <= bound;
}

} // namespace

int main() {
    using lever::test::failures_of;
    int failures = 0;
    failures += failures_of("tgamma", vectors::tgamma64, static_cast<unary<double>>(lever::tgamma));
    failures += failures_of("tgamma", vectors::tgamma32, static_cast<unary<float>>(lever::tgamma));
    failures += failures_of("lgamma", vectors::lgamma64, static_cast<unary<double>>(lever::lgamma));
    failures += failures_of("lgamma", vectors::lgamma32, static_cast<unary<float>>(lever::lgamma));
    failures += failures_of("digamma", vectors::digamma64, static_cast<unary<double>>(lever::digamma));
    failures += failures_of("digamma", vectors::digamma32, static_cast<unary<float>>(lever::digamma));
    LEVER_TEST_CHECK(failures == 0);

    // Exact factorials (rank 3): Γ(n) = (n − 1)!, exact in double up to 22!.
    double factorial = 1;
    for (int n = 1; n <= 23; ++n) {
        LEVER_TEST_CHECK(lever::tgamma(static_cast<double>(n)) == factorial);
        factorial *= n;
    }
    // The sign of Γ: negative on (−1, 0), (−3, −2)…; positive on (−2, −1)…
    for (int i = -41; i < 0; ++i) {
        double const x = i * 0.5 + 0.25;
        bool const negative = (static_cast<int>(-x) % 2) == 0;
        LEVER_TEST_CHECK((lever::tgamma(x) < 0) == negative);
    }
    // Recurrences: Γ(x + 1) = x Γ(x), ψ(x + 1) = ψ(x) + 1/x, lgamma(x + 1) = lgamma(x) + log x, within
    // a few roundings (x a multiple of 1/16, so that x + 1 is exact).
    for (int i = 1; i < 400; ++i) {
        double const x = i / 16.0;
        LEVER_TEST_CHECK(near(lever::tgamma(x + 1) / (x * lever::tgamma(x)), 1.0, 0x1p-50));
        LEVER_TEST_CHECK(near(lever::digamma(x + 1), lever::digamma(x) + 1 / x, 0x1p-49 * (1 + 1 / x)));
        LEVER_TEST_CHECK(near(lever::lgamma(x + 1), lever::lgamma(x) + lever::log(x), 0x1p-49 * (1 + lever::lgamma(x + 1))));
    }
    return LEVER_TEST_RESULT();
}
