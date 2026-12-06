// erf, erfc, erf_inv and erfc_inv in binary64 and binary32, within their published bounds: against
// the reference vectors (mpmath, rank 1) at run time and, on a stride of them, in constant evaluation;
// the exceptional values and signs of zero, symmetries, complements and round trips (rank 3).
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

// Exceptional values (Annex F of C for erf and erfc), signs of zero included, in constant evaluation.
static_assert(same(lever::erf(0.0), 0.0) && same(lever::erf(-0.0), -0.0) && lever::erf(inf) == 1.0 && lever::erf(-inf) == -1.0);
static_assert(lever::erfc(0.0) == 1.0 && lever::erfc(-0.0) == 1.0 && same(lever::erfc(inf), 0.0) && lever::erfc(-inf) == 2.0);
static_assert(same(lever::erf(nan), nan) && same(lever::erfc(nan), nan) && same(lever::erf_inv(nan), nan) && same(lever::erfc_inv(nan), nan));
static_assert(same(lever::erf_inv(0.0), 0.0) && same(lever::erf_inv(-0.0), -0.0));
static_assert(lever::erf_inv(1.0) == inf && lever::erf_inv(-1.0) == -inf && same(lever::erf_inv(1.5), nan) && same(lever::erf_inv(-inf), nan));
static_assert(lever::erfc_inv(0.0) == inf && lever::erfc_inv(2.0) == -inf && same(lever::erfc_inv(1.0), 0.0));
static_assert(same(lever::erfc_inv(-0.5), nan) && same(lever::erfc_inv(2.5), nan) && same(lever::erfc_inv(inf), nan));
static_assert(same(lever::erf(-0.0f), -0.0f) && lever::erfc(-inff) == 2.0f && same(lever::erf_inv(2.0f), nanf));
static_assert(lever::erf(0x1p-1074) == 0x1p-1074 && lever::erf(6.0) == 1.0 && lever::erfc(-6.0) == 2.0 && same(lever::erfc(28.0), 0.0));
static_assert(lever::erf_inv(0x1p-1074) == 0x1p-1074 && lever::erfc_inv(0x1p-1074) > 27.0 && lever::erfc_inv(0x1p-1074) < 27.3);

// Wide contracts, noexcept; the formats only: an integer or a long double argument alone is refused
// (ambiguous between the two overloads).
static_assert(noexcept(lever::erf(1.0)) && noexcept(lever::erfc(1.0f)) && noexcept(lever::erf_inv(0.5)) && noexcept(lever::erfc_inv(0.5f)));
template <class... A>
concept erf_accepts = requires(A... a) { lever::erf(a...); };
static_assert(erf_accepts<double> && erf_accepts<float> && !erf_accepts<int> && !erf_accepts<long double>);

// The reference vectors in constant evaluation.
static_assert(stride_holds<lever::test::special_stride, vectors::erf64, static_cast<unary<double>>(lever::erf)>(strided(vectors::erf64)));
static_assert(stride_holds<lever::test::special_stride, vectors::erf32, static_cast<unary<float>>(lever::erf)>(strided(vectors::erf32)));
static_assert(stride_holds<lever::test::special_stride, vectors::erfc64, static_cast<unary<double>>(lever::erfc)>(strided(vectors::erfc64)));
static_assert(stride_holds<lever::test::special_stride, vectors::erfc32, static_cast<unary<float>>(lever::erfc)>(strided(vectors::erfc32)));
static_assert(stride_holds<lever::test::special_stride, vectors::erf_inv64, static_cast<unary<double>>(lever::erf_inv)>(strided(vectors::erf_inv64)));
static_assert(stride_holds<lever::test::special_stride, vectors::erf_inv32, static_cast<unary<float>>(lever::erf_inv)>(strided(vectors::erf_inv32)));
static_assert(stride_holds<lever::test::special_stride, vectors::erfc_inv64, static_cast<unary<double>>(lever::erfc_inv)>(strided(vectors::erfc_inv64)));
static_assert(stride_holds<lever::test::special_stride, vectors::erfc_inv32, static_cast<unary<float>>(lever::erfc_inv)>(strided(vectors::erfc_inv32)));

// |a − b| ≤ bound, on doubles (a check of a property, not of the vectors).
bool near(double a, double b, double bound) {
    double const d = a - b;
    return d <= bound && -d <= bound;
}

} // namespace

int main() {
    using lever::test::failures_of;
    int failures = 0;
    failures += failures_of("erf", vectors::erf64, static_cast<unary<double>>(lever::erf));
    failures += failures_of("erf", vectors::erf32, static_cast<unary<float>>(lever::erf));
    failures += failures_of("erfc", vectors::erfc64, static_cast<unary<double>>(lever::erfc));
    failures += failures_of("erfc", vectors::erfc32, static_cast<unary<float>>(lever::erfc));
    failures += failures_of("erf_inv", vectors::erf_inv64, static_cast<unary<double>>(lever::erf_inv));
    failures += failures_of("erf_inv", vectors::erf_inv32, static_cast<unary<float>>(lever::erf_inv));
    failures += failures_of("erfc_inv", vectors::erfc_inv64, static_cast<unary<double>>(lever::erfc_inv));
    failures += failures_of("erfc_inv", vectors::erfc_inv32, static_cast<unary<float>>(lever::erfc_inv));
    LEVER_TEST_CHECK(failures == 0);

    // Symmetries and complements (rank 3): erf is odd by construction; erf + erfc = 1 and erfc(x) +
    // erfc(−x) = 2 within the roundings.
    for (int i = -560; i <= 560; ++i) {
        if (i == 0) {
            continue; // the signs of zero are checked above, in constant evaluation
        }
        double const x = i * 0.0125;
        LEVER_TEST_CHECK(same(lever::erf(-x), -lever::erf(x)));
        LEVER_TEST_CHECK(near(lever::erf(x) + lever::erfc(x), 1.0, 0x1.6p-52));
        LEVER_TEST_CHECK(near(lever::erfc(x) + lever::erfc(-x), 2.0, 0x1.6p-51));
    }
    // Round trips: erf(erf⁻¹(y)) = y within the slope of erf; erfc(erfc⁻¹(z)) = z relatively within
    // the condition number of erfc at x (about 2x²).
    for (int i = -99; i <= 99; ++i) {
        double const y = i / 100.0;
        LEVER_TEST_CHECK(near(lever::erf(lever::erf_inv(y)), y, 0x1p-51));
    }
    for (double z = 0x1p-1022; z < 0.5; z *= 1.7) { // normal results: a subnormal erfc(x) is coarse

        double const x = lever::erfc_inv(z);
        LEVER_TEST_CHECK(near(lever::erfc(x) / z, 1.0, 0x1p-51 * (2 * x * x + 1)));
    }
    return LEVER_TEST_RESULT();
}
