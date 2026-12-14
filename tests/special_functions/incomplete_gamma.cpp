// gamma_p, gamma_q, gamma_p_inv and gamma_q_inv in binary64 and binary32, within their published
// bounds: against the reference vectors (mpmath, rank 1) at run time and, on a stride of them, in
// constant evaluation; the exceptional values, closed forms, complements, round trips and monotony
// beyond the vectors (rank 3).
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

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr float inff = std::numeric_limits<float>::infinity();

// Exceptional values, in constant evaluation.
static_assert(lever::gamma_p(2.5, 0.0, lever::approximate) == 0 && lever::gamma_q(2.5, 0.0, lever::approximate) == 1 && lever::gamma_p(2.5, inf, lever::approximate) == 1 && lever::gamma_q(2.5, inf, lever::approximate) == 0);
static_assert(same(lever::gamma_p(-1.0, 2.0, lever::approximate), nan) && same(lever::gamma_q(0.0, 2.0, lever::approximate), nan) && same(lever::gamma_p(1.0, -1.0, lever::approximate), nan));
static_assert(same(lever::gamma_p(nan, 1.0, lever::approximate), nan) && same(lever::gamma_q(1.0, nan, lever::approximate), nan) && same(lever::gamma_p(inf, inf, lever::approximate), nan));
static_assert(lever::gamma_p(inf, 5.0, lever::approximate) == 0 && lever::gamma_q(inf, 5.0, lever::approximate) == 1 && lever::gamma_q(2.5f, inff, lever::approximate) == 0);
static_assert(lever::gamma_p_inv(2.5, 0.0, lever::approximate) == 0 && lever::gamma_p_inv(2.5, 1.0, lever::approximate) == inf && lever::gamma_q_inv(2.5, 1.0, lever::approximate) == 0 && lever::gamma_q_inv(2.5, 0.0, lever::approximate) == inf);
static_assert(same(lever::gamma_p_inv(2.5, 1.5, lever::approximate), nan) && same(lever::gamma_q_inv(-1.0, 0.5, lever::approximate), nan) && same(lever::gamma_p_inv(nan, 0.5, lever::approximate), nan));
static_assert(same(lever::gamma_p_inv(inf, 0.5, lever::approximate), nan) && same(lever::gamma_q_inv(2.5, nan, lever::approximate), nan) && lever::gamma_p_inv(2.5f, 1.0f, lever::approximate) == inff);

// Wide contracts, noexcept; the formats only, both arguments of one type.
static_assert(noexcept(lever::gamma_p(1.0, 1.0, lever::approximate)) && noexcept(lever::gamma_q(1.0f, 1.0f, lever::approximate)) && noexcept(lever::gamma_p_inv(1.0, 0.5, lever::approximate)) && noexcept(lever::gamma_q_inv(1.0f, 0.5f, lever::approximate)));
template <class... A>
concept gamma_p_accepts = requires(A... a) { lever::gamma_p(a..., lever::approximate); };
static_assert(gamma_p_accepts<double, double> && gamma_p_accepts<float, float> && !gamma_p_accepts<int, int> &&
              !gamma_p_accepts<long double, long double> && !gamma_p_accepts<float, double>);

// The reference vectors in constant evaluation.
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_p64, static_cast<binary<double>>(lever::gamma_p)>(strided(vectors::gamma_p64)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_p32, static_cast<binary<float>>(lever::gamma_p)>(strided(vectors::gamma_p32)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_q64, static_cast<binary<double>>(lever::gamma_q)>(strided(vectors::gamma_q64)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_q32, static_cast<binary<float>>(lever::gamma_q)>(strided(vectors::gamma_q32)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_p_inv64, static_cast<binary<double>>(lever::gamma_p_inv)>(strided(vectors::gamma_p_inv64)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_p_inv32, static_cast<binary<float>>(lever::gamma_p_inv)>(strided(vectors::gamma_p_inv32)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_q_inv64, static_cast<binary<double>>(lever::gamma_q_inv)>(strided(vectors::gamma_q_inv64)));
static_assert(stride_holds<lever::test::special_stride, vectors::gamma_q_inv32, static_cast<binary<float>>(lever::gamma_q_inv)>(strided(vectors::gamma_q_inv32)));

// |a − b| ≤ bound, on doubles (a check of a property, not of the vectors).
bool near(double a, double b, double bound) {
    double const d = a - b;
    return d <= bound && -d <= bound;
}

double magnitude(double x) {
    return x < 0 ? -x : x;
}

// The spacing of the doubles at x > 0 (the gap above it).
double gap(double x) {
    return lever::floating_point_arithmetic::successor(x) - x;
}

} // namespace

int main() {
    using lever::test::failures_of;
    int failures = 0;
    failures += failures_of("gamma_p", vectors::gamma_p64, static_cast<binary<double>>(lever::gamma_p));
    failures += failures_of("gamma_p", vectors::gamma_p32, static_cast<binary<float>>(lever::gamma_p));
    failures += failures_of("gamma_q", vectors::gamma_q64, static_cast<binary<double>>(lever::gamma_q));
    failures += failures_of("gamma_q", vectors::gamma_q32, static_cast<binary<float>>(lever::gamma_q));
    failures += failures_of("gamma_p_inv", vectors::gamma_p_inv64, static_cast<binary<double>>(lever::gamma_p_inv));
    failures += failures_of("gamma_p_inv", vectors::gamma_p_inv32, static_cast<binary<float>>(lever::gamma_p_inv));
    failures += failures_of("gamma_q_inv", vectors::gamma_q_inv64, static_cast<binary<double>>(lever::gamma_q_inv));
    failures += failures_of("gamma_q_inv", vectors::gamma_q_inv32, static_cast<binary<float>>(lever::gamma_q_inv));
    LEVER_TEST_CHECK(failures == 0);

    for (double x : {1e-300, 1e-5, 0.3, 1.0, 7.5, 40.0, 700.0}) {
        // P(1, x) = 1 − e^(−x), within an ulp (both within 0.51 ulp of it); Q(1/2, x) = erfc(√x), within
        // two (erfc magnifies the rounding of √x by 2x ≤ 2); P + Q = 1.
        double const e1 = -lever::expm1(-x);
        LEVER_TEST_CHECK(near(lever::gamma_p(1.0, x, lever::approximate), e1, gap(e1)));
        if (x <= 1) {
            double const e2 = lever::erfc(lever::floating_point_arithmetic::sqrt(x), lever::approximate);
            LEVER_TEST_CHECK(near(lever::gamma_q(0.5, x, lever::approximate), e2, 2 * gap(e2)));
        }
        LEVER_TEST_CHECK(near(lever::gamma_p(3.0, x, lever::approximate) + lever::gamma_q(3.0, x, lever::approximate), 1.0, 0x1p-52));
    }
    // Round trips: P(a, gamma_p_inv(a, p)) is as near p as the slope of P allows.
    for (double a : {1e-5, 0.3, 1.0, 4.5, 77.0, 1e5, 1e12}) {
        for (double p : {1e-300, 1e-8, 0.01, 0.37, 0.5, 0.9, 1 - 1e-12}) {
            double const x = lever::gamma_p_inv(a, p, lever::approximate);
            if (x > 0x1p-1000 && x < 0x1p1000) {
                double const back = lever::gamma_p(a, x, lever::approximate);
                double const up = lever::gamma_p(a, lever::floating_point_arithmetic::successor(x), lever::approximate);
                double const down = lever::gamma_p(a, lever::floating_point_arithmetic::predecessor(x), lever::approximate);
                LEVER_TEST_CHECK(near(back, p, magnitude(up - p) + magnitude(down - p) + 2 * gap(p)));
            }
        }
    }
    // Beyond the vectors (a up to 10^300): P and Q in [0, 1], P + Q = 1, P increasing in x.
    for (double a : {1e7, 7e9, 1e12, 1e15, 1e50, 1e300}) {
        double previous = 0;
        double const root = lever::floating_point_arithmetic::sqrt(a);
        for (int i = -200; i <= 200; ++i) {
            double const x = i < -100 ? a * lever::exp2(-0.25 * (-100 - i)) : i > 100 ? a * lever::exp2(0.05 * (i - 100)) : a + 0.25 * i * root;
            double const p = lever::gamma_p(a, x, lever::approximate), q = lever::gamma_q(a, x, lever::approximate);
            LEVER_TEST_CHECK(p >= 0 && p <= 1 && q >= 0 && q <= 1 && near(p + q, 1.0, 0x1p-52) && p >= previous);
            previous = p;
        }
    }
    return LEVER_TEST_RESULT();
}
