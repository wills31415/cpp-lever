// exp, exp2, expm1, log, log2, log10, log1p and pow, correctly rounded in binary64 and binary32:
// against the reference vectors (mpmath, rank 1) at run time and, on a stride of them, in constant
// evaluation; the exact cases (exp2(n) = 2^n, log2(2^n) = n, log10(10^n) = n, pow on integers),
// the exceptional values and the signs of zero (rank 3).
#include <lever/elementary_functions>

#include "../support/check.hpp"
#include "check.hpp"

#include <bit>
#include <cstdint>
#include <iterator>
#include <limits>
#include <utility>

namespace {

namespace vectors = lever::test::elementary_vectors;
using lever::test::same;

template <class T>
using unary = T (*)(T);
template <class T>
using binary = T (*)(T, T);

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr float inff = std::numeric_limits<float>::infinity();

// A few values in constant evaluation.
static_assert(lever::exp(0.0) == 1.0 && lever::exp(1.0) == 0x1.5bf0a8b145769p+1);
static_assert(lever::exp(1.0f) == 0x1.5bf0a8p+1f && lever::exp2(-1074.0) == 0x1p-1074);
static_assert(lever::expm1(0x1p-60) == 0x1p-60 && lever::log1p(-0x1p-60) == -0x1p-60);
static_assert(lever::log(1.0) == 0.0 && lever::log2(8.0) == 3.0 && lever::log10(1000.0) == 3.0);
static_assert(lever::pow(2.0, 10.0) == 1024.0 && lever::pow(-3.0, 3.0) == -27.0 && lever::pow(4.0, 0.5) == 2.0);
static_assert(lever::pow(2.0f, -3.0f) == 0.125f);

// Exceptional values (IEEE 754 §9.2.1, Annex F of C), signs of zero included.
static_assert(same(lever::exp(-inf), 0.0) && lever::exp(inf) == inf && lever::exp(800.0) == inf);
static_assert(same(lever::exp(-800.0), 0.0) && same(lever::exp2(-1100.0), 0.0) && lever::exp2(1024.0) == inf);
static_assert(same(lever::expm1(-0.0), -0.0) && lever::expm1(-inf) == -1.0 && lever::expm1(-0.0f) == 0.0f);
static_assert(lever::log(0.0) == -inf && lever::log(-0.0) == -inf && lever::log(inf) == inf);
static_assert(same(lever::log(-1.0), nan) && same(lever::log2(-inf), nan) && same(lever::log10(-0x1p-1074), nan));
static_assert(same(lever::log1p(-0.0), -0.0) && lever::log1p(-1.0) == -inf && same(lever::log1p(-2.0), nan));
static_assert(same(lever::exp(nan), nan) && same(lever::log(nan), nan) && same(lever::expm1(nan), nan));
static_assert(lever::exp(-inff) == 0.0f && lever::log(0.0f) == -inff && same(lever::log(-1.0f), std::numeric_limits<float>::quiet_NaN()));
static_assert(lever::pow(nan, 0.0) == 1.0 && lever::pow(1.0, nan) == 1.0 && same(lever::pow(nan, 1.0), nan));
static_assert(same(lever::pow(-0.0, 3.0), -0.0) && same(lever::pow(-0.0, 2.0), 0.0) && lever::pow(-0.0, -3.0) == -inf);
static_assert(lever::pow(0.0, -2.0) == inf && same(lever::pow(-inf, -3.0), -0.0) && lever::pow(-inf, 3.0) == -inf);
static_assert(lever::pow(-1.0, inf) == 1.0 && same(lever::pow(0.5, inf), 0.0) && lever::pow(0.5, -inf) == inf);
static_assert(same(lever::pow(-2.0, 0.5), nan) && lever::pow(-2.0, 1e300) == inf && same(lever::pow(-2.0, -1e300), 0.0));

// Wide contracts, noexcept; the formats only: an integer or a long double argument alone is refused
// (ambiguous); mixed with a double, the double overload is the best (as <cmath>'s).
static_assert(noexcept(lever::exp(1.0)) && noexcept(lever::log(1.0f)) && noexcept(lever::pow(2.0, 3.0)));
template <class... A>
concept exp_accepts = requires(A... a) { lever::exp(a...); };
template <class... A>
concept pow_accepts = requires(A... a) { lever::pow(a...); };
static_assert(exp_accepts<double> && exp_accepts<float> && !exp_accepts<int> && !exp_accepts<long double>);
static_assert(pow_accepts<double, double> && pow_accepts<float, float> && !pow_accepts<int, int> &&
              !pow_accepts<long double, long double>);

// The reference vectors in constant evaluation, every 23rd case (a prime: the stride meets every
// kind of point of the generator, hard cases included).
constexpr std::size_t stride = 23;
template <class T, std::size_t n>
constexpr auto strided(T const (&)[n]) {
    return std::make_index_sequence<(n + stride - 1) / stride>{};
}
using lever::test::binary_stride;
using lever::test::unary_stride;
static_assert(unary_stride<stride, vectors::exp64, static_cast<unary<double>>(lever::exp)>(strided(vectors::exp64)));
static_assert(unary_stride<stride, vectors::exp32, static_cast<unary<float>>(lever::exp)>(strided(vectors::exp32)));
static_assert(unary_stride<stride, vectors::exp264, static_cast<unary<double>>(lever::exp2)>(strided(vectors::exp264)));
static_assert(unary_stride<stride, vectors::exp232, static_cast<unary<float>>(lever::exp2)>(strided(vectors::exp232)));
static_assert(unary_stride<stride, vectors::expm164, static_cast<unary<double>>(lever::expm1)>(strided(vectors::expm164)));
static_assert(unary_stride<stride, vectors::expm132, static_cast<unary<float>>(lever::expm1)>(strided(vectors::expm132)));
static_assert(unary_stride<stride, vectors::log64, static_cast<unary<double>>(lever::log)>(strided(vectors::log64)));
static_assert(unary_stride<stride, vectors::log32, static_cast<unary<float>>(lever::log)>(strided(vectors::log32)));
static_assert(unary_stride<stride, vectors::log264, static_cast<unary<double>>(lever::log2)>(strided(vectors::log264)));
static_assert(unary_stride<stride, vectors::log232, static_cast<unary<float>>(lever::log2)>(strided(vectors::log232)));
static_assert(unary_stride<stride, vectors::log1064, static_cast<unary<double>>(lever::log10)>(strided(vectors::log1064)));
static_assert(unary_stride<stride, vectors::log1032, static_cast<unary<float>>(lever::log10)>(strided(vectors::log1032)));
static_assert(unary_stride<stride, vectors::log1p64, static_cast<unary<double>>(lever::log1p)>(strided(vectors::log1p64)));
static_assert(unary_stride<stride, vectors::log1p32, static_cast<unary<float>>(lever::log1p)>(strided(vectors::log1p32)));
static_assert(binary_stride<stride, vectors::pow64, static_cast<binary<double>>(lever::pow)>(strided(vectors::pow64)));
static_assert(binary_stride<stride, vectors::pow32, static_cast<binary<float>>(lever::pow)>(strided(vectors::pow32)));

} // namespace

int main() {
    using lever::test::binary_failures;
    using lever::test::unary_failures;
    int failures = 0;
    failures += unary_failures("exp", vectors::exp64, static_cast<unary<double>>(lever::exp));
    failures += unary_failures("exp", vectors::exp32, static_cast<unary<float>>(lever::exp));
    failures += unary_failures("exp2", vectors::exp264, static_cast<unary<double>>(lever::exp2));
    failures += unary_failures("exp2", vectors::exp232, static_cast<unary<float>>(lever::exp2));
    failures += unary_failures("expm1", vectors::expm164, static_cast<unary<double>>(lever::expm1));
    failures += unary_failures("expm1", vectors::expm132, static_cast<unary<float>>(lever::expm1));
    failures += unary_failures("log", vectors::log64, static_cast<unary<double>>(lever::log));
    failures += unary_failures("log", vectors::log32, static_cast<unary<float>>(lever::log));
    failures += unary_failures("log2", vectors::log264, static_cast<unary<double>>(lever::log2));
    failures += unary_failures("log2", vectors::log232, static_cast<unary<float>>(lever::log2));
    failures += unary_failures("log10", vectors::log1064, static_cast<unary<double>>(lever::log10));
    failures += unary_failures("log10", vectors::log1032, static_cast<unary<float>>(lever::log10));
    failures += unary_failures("log1p", vectors::log1p64, static_cast<unary<double>>(lever::log1p));
    failures += unary_failures("log1p", vectors::log1p32, static_cast<unary<float>>(lever::log1p));
    failures += binary_failures("pow", vectors::pow64, static_cast<binary<double>>(lever::pow));
    failures += binary_failures("pow", vectors::pow32, static_cast<binary<float>>(lever::pow));
    LEVER_TEST_CHECK(failures == 0);

    // Exact cases, over their whole range.
    for (int n = -1074; n <= 1023; ++n) {
        double const p = lever::floating_point_arithmetic::detail::two_to<double>(n);
        LEVER_TEST_CHECK(lever::exp2(static_cast<double>(n)) == p && lever::log2(p) == static_cast<double>(n));
    }
    for (int n = -149; n <= 127; ++n) {
        float const p = lever::floating_point_arithmetic::detail::two_to<float>(n);
        LEVER_TEST_CHECK(lever::exp2(static_cast<float>(n)) == p && lever::log2(p) == static_cast<float>(n));
    }
    double power = 1;
    for (int n = 0; n <= 22; ++n, power *= 10) { // 10^n exact up to 10^22
        LEVER_TEST_CHECK(lever::log10(power) == static_cast<double>(n));
        LEVER_TEST_CHECK(lever::pow(10.0, static_cast<double>(n)) == power);
    }
    for (int x = 2; x < 200; ++x) { // integer powers, exact while below 2^53
        double exact = 1;
        for (int y = 1; y < 40; ++y) {
            exact *= x;
            if (exact >= 0x1p53) {
                break;
            }
            LEVER_TEST_CHECK(lever::pow(static_cast<double>(x), static_cast<double>(y)) == exact);
            LEVER_TEST_CHECK(lever::pow(-static_cast<double>(x), static_cast<double>(y)) == (y % 2 != 0 ? -exact : exact));
        }
    }
    return LEVER_TEST_RESULT();
}
