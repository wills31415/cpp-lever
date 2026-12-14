// beta, lbeta, ibeta, ibetac, ibeta_inv and ibetac_inv in binary64 and binary32, within their
// published bounds: against the reference vectors (mpmath, rank 1) at run time and, on a stride of
// them, in constant evaluation; the exceptional values, closed forms, symmetries, complements and
// round trips (rank 3).
#include <lever/special_functions>

#include "../support/check.hpp"
#include "check.hpp"
#include "parametric_vectors.hpp"

#include <initializer_list>
#include <limits>

namespace {

namespace vectors = lever::test::special_vectors;
using lever::test::same;
using lever::test::stride_holds;
using lever::test::strided;

template <class T>
using binary = T (*)(T, T, lever::approximate_t);
template <class T>
using ternary = T (*)(T, T, T, lever::approximate_t);

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr float inff = std::numeric_limits<float>::infinity();

// Exceptional values and exact cases, in constant evaluation.
static_assert(lever::beta(1.0, 1.0, lever::approximate) == 1 && lever::beta(1.0, 4.0, lever::approximate) == 0.25 && lever::lbeta(1.0, 1.0, lever::approximate) == 0 && same(lever::beta(0.0, 1.0, lever::approximate), nan));
static_assert(same(lever::beta(inf, 2.0, lever::approximate), 0.0) && lever::lbeta(2.0, inf, lever::approximate) == -inf && same(lever::lbeta(nan, 1.0, lever::approximate), nan) && same(lever::beta(-1.0, 2.0, lever::approximate), nan));
static_assert(lever::beta(1.0, 0x1p-1074, lever::approximate) == inf && lever::lbeta(1.0f, inff, lever::approximate) == -inff);
static_assert(lever::ibeta(2.0, 3.0, 0.0, lever::approximate) == 0 && lever::ibeta(2.0, 3.0, 1.0, lever::approximate) == 1 && lever::ibetac(2.0, 3.0, 0.0, lever::approximate) == 1 && lever::ibetac(2.0, 3.0, 1.0, lever::approximate) == 0);
static_assert(same(lever::ibeta(-1.0, 2.0, 0.5, lever::approximate), nan) && same(lever::ibeta(1.0, 2.0, 1.5, lever::approximate), nan) && same(lever::ibetac(1.0, nan, 0.5, lever::approximate), nan));
static_assert(lever::ibeta(inf, 2.0, 0.5, lever::approximate) == 0 && lever::ibeta(inf, 2.0, 1.0, lever::approximate) == 1 && lever::ibeta(2.0, inf, 0.5, lever::approximate) == 1 && same(lever::ibeta(inf, inf, 0.5, lever::approximate), nan));
static_assert(lever::ibeta_inv(2.0, 3.0, 0.0, lever::approximate) == 0 && lever::ibeta_inv(2.0, 3.0, 1.0, lever::approximate) == 1 && lever::ibetac_inv(2.0, 3.0, 0.0, lever::approximate) == 1 && lever::ibetac_inv(2.0, 3.0, 1.0, lever::approximate) == 0);
static_assert(same(lever::ibeta_inv(-1.0, 3.0, 0.5, lever::approximate), nan) && same(lever::ibeta_inv(1.0, 3.0, 2.0, lever::approximate), nan) && same(lever::ibetac_inv(1.0, nan, 0.5, lever::approximate), nan));
static_assert(same(lever::ibeta_inv(inf, 3.0, 0.5, lever::approximate), nan) && lever::ibeta_inv(0.5, 0.5, 0.5, lever::approximate) == 0.5 && lever::ibeta(1.0f, 1.0f, 0.25f, lever::approximate) == 0.25f);

// Wide contracts, noexcept; the formats only, all arguments of one type.
static_assert(noexcept(lever::beta(1.0, 1.0, lever::approximate)) && noexcept(lever::lbeta(1.0f, 1.0f, lever::approximate)) && noexcept(lever::ibeta(1.0, 1.0, 0.5, lever::approximate)) &&
              noexcept(lever::ibetac(1.0f, 1.0f, 0.5f, lever::approximate)) && noexcept(lever::ibeta_inv(1.0, 1.0, 0.5, lever::approximate)) && noexcept(lever::ibetac_inv(1.0f, 1.0f, 0.5f, lever::approximate)));
template <class... A>
concept ibeta_accepts = requires(A... a) { lever::ibeta(a..., lever::approximate); };
static_assert(ibeta_accepts<double, double, double> && ibeta_accepts<float, float, float> && !ibeta_accepts<int, int, int> &&
              !ibeta_accepts<long double, long double, long double> && !ibeta_accepts<float, float, double>);

// The reference vectors in constant evaluation.
static_assert(stride_holds<lever::test::special_stride, vectors::beta64, static_cast<binary<double>>(lever::beta)>(strided(vectors::beta64)));
static_assert(stride_holds<lever::test::special_stride, vectors::beta32, static_cast<binary<float>>(lever::beta)>(strided(vectors::beta32)));
static_assert(stride_holds<lever::test::special_stride, vectors::lbeta64, static_cast<binary<double>>(lever::lbeta)>(strided(vectors::lbeta64)));
static_assert(stride_holds<lever::test::special_stride, vectors::lbeta32, static_cast<binary<float>>(lever::lbeta)>(strided(vectors::lbeta32)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibeta64, static_cast<ternary<double>>(lever::ibeta)>(strided(vectors::ibeta64)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibeta32, static_cast<ternary<float>>(lever::ibeta)>(strided(vectors::ibeta32)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibetac64, static_cast<ternary<double>>(lever::ibetac)>(strided(vectors::ibetac64)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibetac32, static_cast<ternary<float>>(lever::ibetac)>(strided(vectors::ibetac32)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibeta_inv64, static_cast<ternary<double>>(lever::ibeta_inv)>(strided(vectors::ibeta_inv64)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibeta_inv32, static_cast<ternary<float>>(lever::ibeta_inv)>(strided(vectors::ibeta_inv32)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibetac_inv64, static_cast<ternary<double>>(lever::ibetac_inv)>(strided(vectors::ibetac_inv64)));
static_assert(stride_holds<lever::test::special_stride, vectors::ibetac_inv32, static_cast<ternary<float>>(lever::ibetac_inv)>(strided(vectors::ibetac_inv32)));

// |a − b| ≤ bound, on doubles (a check of a property, not of the vectors).
bool near(double a, double b, double bound) {
    double const d = a - b;
    return d <= bound && -d <= bound;
}

double gap(double x) {
    return lever::floating_point_arithmetic::successor(x) - x;
}

} // namespace

int main() {
    using lever::test::failures_of;
    int failures = 0;
    failures += failures_of("beta", vectors::beta64, static_cast<binary<double>>(lever::beta));
    failures += failures_of("beta", vectors::beta32, static_cast<binary<float>>(lever::beta));
    failures += failures_of("lbeta", vectors::lbeta64, static_cast<binary<double>>(lever::lbeta));
    failures += failures_of("lbeta", vectors::lbeta32, static_cast<binary<float>>(lever::lbeta));
    failures += failures_of("ibeta", vectors::ibeta64, static_cast<ternary<double>>(lever::ibeta));
    failures += failures_of("ibeta", vectors::ibeta32, static_cast<ternary<float>>(lever::ibeta));
    failures += failures_of("ibetac", vectors::ibetac64, static_cast<ternary<double>>(lever::ibetac));
    failures += failures_of("ibetac", vectors::ibetac32, static_cast<ternary<float>>(lever::ibetac));
    failures += failures_of("ibeta_inv", vectors::ibeta_inv64, static_cast<ternary<double>>(lever::ibeta_inv));
    failures += failures_of("ibeta_inv", vectors::ibeta_inv32, static_cast<ternary<float>>(lever::ibeta_inv));
    failures += failures_of("ibetac_inv", vectors::ibetac_inv64, static_cast<ternary<double>>(lever::ibetac_inv));
    failures += failures_of("ibetac_inv", vectors::ibetac_inv32, static_cast<ternary<float>>(lever::ibetac_inv));
    LEVER_TEST_CHECK(failures == 0);

    // The uniform law I_x(1, 1) = x, exactly; I_x(3, 1) = x³ within 1.5 ulps; I + (1 − I) = 1;
    // I_x(a, b) = 1 − I_(1−x)(b, a) (1 − x exact for x ≥ 1/2), bit for bit.
    for (double x : {1e-300, 1e-8, 0.1, 0.5, 0.77, 1 - 1e-9}) {
        LEVER_TEST_CHECK(lever::ibeta(1.0, 1.0, x, lever::approximate) == x);
        double const cube = x * x * x;
        LEVER_TEST_CHECK(cube == 0 || near(lever::ibeta(3.0, 1.0, x, lever::approximate), cube, 1.5 * gap(cube)));
        LEVER_TEST_CHECK(near(lever::ibeta(2.5, 4.0, x, lever::approximate) + lever::ibetac(2.5, 4.0, x, lever::approximate), 1.0, 0x1p-52));
        if (x >= 0.5) {
            LEVER_TEST_CHECK(lever::ibeta(2.5, 4.0, x, lever::approximate) == lever::ibetac(4.0, 2.5, 1 - x, lever::approximate));
        }
    }
    // The inverses of the uniform law; B and log B are symmetric, bit for bit; B(1, b) = 1/b.
    for (double p : {1e-300, 1e-9, 0.25, 0.5, 0.875}) {
        LEVER_TEST_CHECK(lever::ibeta_inv(1.0, 1.0, p, lever::approximate) == p && lever::ibetac_inv(1.0, 1.0, p, lever::approximate) == 1 - p);
    }
    for (double a : {1e-30, 0.3, 2.5, 17.0, 1e6, 1e30}) {
        for (double b : {1e-8, 0.75, 3.0, 400.0}) {
            LEVER_TEST_CHECK(lever::beta(a, b, lever::approximate) == lever::beta(b, a, lever::approximate) && lever::lbeta(a, b, lever::approximate) == lever::lbeta(b, a, lever::approximate));
        }
        LEVER_TEST_CHECK(lever::lbeta(1.0, a, lever::approximate) == -lever::log(a) && lever::lbeta(a, 1.0, lever::approximate) == -lever::log(a));
    }
    // Round trips: I at ibeta_inv(p) is as near p as the slope of I allows.
    for (double a : {0.01, 0.5, 2.0, 30.0}) {
        for (double b : {0.2, 1.5, 9.0}) {
            for (double p : {1e-200, 1e-6, 0.1, 0.5, 0.99}) {
                double const x = lever::ibeta_inv(a, b, p, lever::approximate);
                if (x > 0x1p-1000 && x < 1) {
                    double const back = lever::ibeta(a, b, x, lever::approximate);
                    double const up = lever::ibeta(a, b, lever::floating_point_arithmetic::successor(x), lever::approximate);
                    double const down = lever::ibeta(a, b, lever::floating_point_arithmetic::predecessor(x), lever::approximate);
                    LEVER_TEST_CHECK(near(back, p, (up - down) + 2 * gap(p)));
                }
            }
        }
    }
    return LEVER_TEST_RESULT();
}
