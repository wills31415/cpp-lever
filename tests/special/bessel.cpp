// cyl_bessel_i in binary64 and binary32, within its published bound: against the reference vectors
// (mpmath, rank 1) at run time and, on a stride of them, in constant evaluation; the exceptional
// values, the reflections in ν and x, a closed form and the recurrence (rank 3).
#include <lever/special.hpp>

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
using binary = T (*)(T, T);

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr float inff = std::numeric_limits<float>::infinity();

// Exceptional values, in constant evaluation.
static_assert(lever::cyl_bessel_i(0.0, 0.0) == 1 && same(lever::cyl_bessel_i(1.0, 0.0), 0.0) && same(lever::cyl_bessel_i(0.5, 0.0), 0.0));
static_assert(same(lever::cyl_bessel_i(inf, 2.0), 0.0) && lever::cyl_bessel_i(2.0, inf) == inf && same(lever::cyl_bessel_i(inf, inf), 0.0));
static_assert(same(lever::cyl_bessel_i(nan, 1.0), nan) && same(lever::cyl_bessel_i(1.0, nan), nan) && same(lever::cyl_bessel_i(-0.5, 1.0), nan));
static_assert(same(lever::cyl_bessel_i(0.5, -1.0), nan) && same(lever::cyl_bessel_i(-inf, 1.0), nan) && lever::cyl_bessel_i(3.0f, -inff) == -inff);
static_assert(same(lever::cyl_bessel_i(1e300, 1.0), 0.0) && lever::cyl_bessel_i(1e308, 1e308) == inf && same(lever::cyl_bessel_i(1e308, 1e307), 0.0));

// Wide contracts, noexcept; the formats only, both arguments of one type.
static_assert(noexcept(lever::cyl_bessel_i(1.0, 1.0)) && noexcept(lever::cyl_bessel_i(1.0f, 1.0f)));
template <class... A>
concept bessel_accepts = requires(A... a) { lever::cyl_bessel_i(a...); };
static_assert(bessel_accepts<double, double> && bessel_accepts<float, float> && !bessel_accepts<int, int> &&
              !bessel_accepts<long double, long double> && !bessel_accepts<double, float>);

// The reference vectors in constant evaluation.
static_assert(stride_holds<lever::test::special_stride, vectors::cyl_bessel_i64, static_cast<binary<double>>(lever::cyl_bessel_i)>(strided(vectors::cyl_bessel_i64)));
static_assert(stride_holds<lever::test::special_stride, vectors::cyl_bessel_i32, static_cast<binary<float>>(lever::cyl_bessel_i)>(strided(vectors::cyl_bessel_i32)));

// |a − b| ≤ bound, on doubles (a check of a property, not of the vectors).
bool near(double a, double b, double bound) {
    double const d = a - b;
    return d <= bound && -d <= bound;
}

} // namespace

int main() {
    using lever::test::failures_of;
    int failures = 0;
    failures += failures_of("cyl_bessel_i", vectors::cyl_bessel_i64, static_cast<binary<double>>(lever::cyl_bessel_i));
    failures += failures_of("cyl_bessel_i", vectors::cyl_bessel_i32, static_cast<binary<float>>(lever::cyl_bessel_i));
    LEVER_TEST_CHECK(failures == 0);

    for (double x : {1e-200, 1e-3, 0.5, 2.0, 17.5, 59.0, 61.0, 300.0, 700.0}) {
        // I_(−n) = I_n and I_n(−x) = (−1)ⁿ I_n(x), bit for bit.
        for (double n : {0.0, 1.0, 2.0, 7.0, 50.0, 51.0, 120.0}) {
            double const v = lever::cyl_bessel_i(n, x);
            LEVER_TEST_CHECK(same(lever::cyl_bessel_i(-n, x), v));
            bool const odd = static_cast<int>(n) % 2 == 1;
            LEVER_TEST_CHECK(same(lever::cyl_bessel_i(n, -x), odd ? -v : v));
        }
        // I_(1/2)(x) = √(2/(πx)) sinh x = (e^x − e^(−x)) / √(2πx), within a few roundings.
        if (x >= 0.5) {
            double const closed = (lever::exp(x) - lever::exp(-x)) / lever::fpa::sqrt(2 * 3.141592653589793 * x);
            LEVER_TEST_CHECK(near(lever::cyl_bessel_i(0.5, x), closed, 0x1p-50 * closed));
        }
        // The recurrence I_(ν−1)(x) − I_(ν+1)(x) = (2ν/x) I_ν(x), across the switches of regime.
        for (double nu : {1.75, 3.25, 49.5, 50.5, 80.0}) {
            double const left = lever::cyl_bessel_i(nu - 1, x) - lever::cyl_bessel_i(nu + 1, x);
            double const right = 2 * nu / x * lever::cyl_bessel_i(nu, x);
            if (right > 0x1p-900 && right < 0x1p900) {
                LEVER_TEST_CHECK(near(left, right, 0x1p-45 * (lever::cyl_bessel_i(nu - 1, x) + right)));
            }
        }
    }
    return LEVER_TEST_RESULT();
}
