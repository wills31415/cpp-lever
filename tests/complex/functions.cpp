// The elementary functions on lever::complex<double> (design/decisions.md S49) against mpmath at 200
// bits (tools/references/complex_functions.py): each part within its published bound, in units in the
// last place of the exact value (abs correctly rounded, bit for bit; exp 3 or 5, log 3, sqrt 3; sin, cos, sinh, cosh 3 or 5, tan
// and tanh 5, asin, acos, asinh, acosh 5, atan and atanh 3); arg correctly rounded; the branch cuts,
// signed zeros and infinities of C's Annex G; the untagged calls refused.
#include <lever/elementary_functions> // before the type: the order does not matter (S53)
#include <lever/complex>

#include "../support/check.hpp"
#include "function_vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

using C = lever::complex<double>;
namespace vectors = lever::test::complex_function_vectors;

double from(std::uint64_t b) { return std::bit_cast<double>(b); }

double worst[6] = {};

// The error of x in units in the last place of the exact value hi + lo.
double ulps(double x, vectors::value v) {
    double const hi = from(v.hi), lo = from(v.lo);
    if (hi != hi || x != x) return x != x && hi != hi ? 0 : 1e9;
    if (hi == std::numeric_limits<double>::infinity() || hi == -std::numeric_limits<double>::infinity()) {
        return x == hi ? 0 : 1e9;
    }
    double const unit = lever::floating_point_arithmetic::detail::ulp_of(hi);
    double const error = (x - hi) - lo; // x − hi exact when x is near hi (Sterbenz)
    return (error < 0 ? -error : error) / unit;
}

void check(int index, int which, double x, vectors::value v, double bound, char const* name) {
    double const e = ulps(x, v);
    if (e > worst[which]) worst[which] = e;
    if (!(e <= bound)) {
        std::fprintf(stderr, "case %d: %s off by %g ulps (bound %g): %a\n", index, name, e, bound, x);
        ++lever::test::failures;
    }
}

template <class Z>
concept untagged = requires(Z z) { lever::exp(z); } || requires(Z z) { lever::log(z); } ||
                   requires(Z z) { lever::sqrt(z); } ||
                   requires(Z z) { lever::sin(z); } || requires(Z z) { lever::acos(z); } ||
                   requires(Z z) { lever::tanh(z); } || requires(Z z) { lever::atanh(z); };
static_assert(!untagged<C>);

// |z| correctly rounded, untagged (S57): exact hypotenuses, a midpoint (ties to even), the extremes.
static_assert(lever::abs(C{3.0, 4.0}) == 5.0 && lever::abs(C{-0.0, 0.0}) == 0.0);
static_assert(lever::abs(C{0x1.97c0bf3a322b9p+52, 0x1.97c0d34b5fbe0p+52}) == 0x1.205330ae25a5cp+53); // 10144532729738425
static_assert(lever::abs(C{0x1.fffffffffffffp+1023, 0x1.fffffffffffffp+1023}) == std::numeric_limits<double>::infinity());
static_assert(lever::abs(C{0x1p-1074, 0x1p-1074}) == 0x1p-1074 && lever::abs(C{0x1p-1074, 0x1p-1073}) == 0x1p-1073);

// The twelve trigonometric and hyperbolic functions, in the order of the vectors.
C function(int f, C const& z) {
    using lever::approximate;
    switch (f) {
    case 0: return lever::sin(z, approximate);
    case 1: return lever::cos(z, approximate);
    case 2: return lever::tan(z, approximate);
    case 3: return lever::asin(z, approximate);
    case 4: return lever::acos(z, approximate);
    case 5: return lever::atan(z, approximate);
    case 6: return lever::sinh(z, approximate);
    case 7: return lever::cosh(z, approximate);
    case 8: return lever::tanh(z, approximate);
    case 9: return lever::asinh(z, approximate);
    case 10: return lever::acosh(z, approximate);
    default: return lever::atanh(z, approximate);
    }
}

char const* const names[] = {"sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh"};

// The published bound of function f at z (sin and cos beyond |b| = 709, sinh and cosh beyond |a| = 709:
// 5, as exp).
double bound(int f, C const& z) {
    double const b = z.imag() < 0 ? -z.imag() : z.imag(), a = z.real() < 0 ? -z.real() : z.real();
    switch (f) {
    case 0: case 1: return b > 709 ? 5.0 : 3.0;
    case 6: case 7: return a > 709 ? 5.0 : 3.0;
    case 5: case 11: return 3.0;
    default: return 5.0;
    }
}

double worst_trigonometric[12] = {};

void trigonometric() {
    int index = 0;
    for (auto const& c : vectors::trigonometric_cases) {
        C const z{from(c.a), from(c.b)};
        for (int f = 0; f < 12; ++f) {
            C const r = function(f, z);
            double const limit = bound(f, z);
            for (int part = 0; part < 2; ++part) {
                vectors::value const v = c.parts[2 * f + part];
                if (from(v.hi) != from(v.hi)) {
                    continue; // beyond the range of the parts: not measured
                }
                double const e = ulps(part == 0 ? r.real() : r.imag(), v);
                if (e > worst_trigonometric[f]) worst_trigonometric[f] = e;
                if (!(e <= limit)) {
                    std::fprintf(stderr, "case %d: %s %s off by %g ulps (bound %g) at %a %+ai\n", index, part == 0 ? "Re" : "Im",
                                 names[f], e, limit, z.real(), z.imag());
                    ++lever::test::failures;
                }
            }
        }
        ++index;
    }
    std::printf("%d points; worst errors (ulps):", index);
    for (int f = 0; f < 12; ++f) std::printf(" %s %.3f", names[f], worst_trigonometric[f]);
    std::printf("\n");
}

bool negative(double x) { return std::bit_cast<std::uint64_t>(x) >> 63 != 0; }

} // namespace

int main() {
    using lever::approximate;
    int index = 0;
    for (auto const& c : vectors::cases) {
        C const z{from(c.a), from(c.b)};
        // abs is correctly rounded: compared bit for bit (a measure in ulps, computed by the test outside
        // a protected region, may be off by one under Clang's -fassociative-math).
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(lever::abs(z)) == c.abs.hi);
        C const e = lever::exp(z, approximate);
        double const exp_bound = z.real() > 709.0 ? 5.0 : 3.0;
        check(index, 1, e.real(), c.exp_re, exp_bound, "Re exp");
        check(index, 2, e.imag(), c.exp_im, exp_bound, "Im exp");
        C const l = lever::log(z, approximate);
        check(index, 3, l.real(), c.log_re, 3.0, "Re log");
        LEVER_TEST_CHECK(l.imag() == lever::atan2(z.imag(), z.real()) && lever::arg(z) == l.imag());
        C const r = lever::sqrt(z, approximate);
        check(index, 4, r.real(), c.sqrt_re, 3.0, "Re sqrt");
        check(index, 5, r.imag(), c.sqrt_im, 3.0, "Im sqrt");
        ++index;
    }
    std::printf("%d points; worst errors (ulps): exp %.3f %.3f, log %.3f, sqrt %.3f %.3f\n", index,
                worst[1], worst[2], worst[3], worst[4], worst[5]);

    // Annex G: branch cuts and signed zeros, exact cases, infinities.
    double const inf = std::numeric_limits<double>::infinity();
    double const nan = std::numeric_limits<double>::quiet_NaN();
    double const pi = 0x1.921fb54442d18p+1;
    LEVER_TEST_CHECK(lever::log(C{-1.0, 0.0}, approximate) == (C{0.0, pi}));
    LEVER_TEST_CHECK(lever::log(C{-1.0, -0.0}, approximate) == (C{0.0, -pi}));
    LEVER_TEST_CHECK(lever::sqrt(C{-4.0, 0.0}, approximate) == (C{0.0, 2.0}));
    LEVER_TEST_CHECK(lever::sqrt(C{-4.0, -0.0}, approximate) == (C{0.0, -2.0}));
    LEVER_TEST_CHECK(lever::sqrt(C{9.0, -0.0}, approximate) == (C{3.0, -0.0}) &&
                     std::bit_cast<std::uint64_t>(lever::sqrt(C{9.0, -0.0}, approximate).imag()) == std::bit_cast<std::uint64_t>(-0.0));
    LEVER_TEST_CHECK(lever::exp(C{1.0, -0.0}, approximate).real() == lever::exp(1.0) &&
                     std::bit_cast<std::uint64_t>(lever::exp(C{1.0, -0.0}, approximate).imag()) == std::bit_cast<std::uint64_t>(-0.0));
    LEVER_TEST_CHECK(lever::log(C{0.0, 0.0}, approximate).real() == -inf && lever::log(C{-0.0, 0.0}, approximate).imag() == pi);
    LEVER_TEST_CHECK(lever::sqrt(C{nan, inf}, approximate) == (C{inf, inf}));
    LEVER_TEST_CHECK(lever::sqrt(C{-inf, 1.0}, approximate) == (C{0.0, inf}) && lever::sqrt(C{inf, -1.0}, approximate) == (C{inf, -0.0}));
    LEVER_TEST_CHECK(lever::exp(C{-inf, 1.0}, approximate) == (C{0.0, 0.0}));
    LEVER_TEST_CHECK(lever::abs(C{nan, inf}) == inf && lever::abs(C{nan, 1.0}) != lever::abs(C{nan, 1.0}));
    LEVER_TEST_CHECK(lever::abs(C{3.0, 4.0}) == 5.0 && lever::arg(C{0.0, -1.0}) == -pi / 2);

    // The trigonometric and hyperbolic functions: the cuts and signed zeros of Annex G.
    trigonometric();
    double const half_pi = pi / 2;
    C const above = lever::asin(C{2.0, 0.0}, approximate), below = lever::asin(C{2.0, -0.0}, approximate);
    LEVER_TEST_CHECK(above.real() == half_pi && below.real() == half_pi && above.imag() > 1.3 && below.imag() == -above.imag());
    LEVER_TEST_CHECK(lever::acos(C{2.0, 0.0}, approximate).imag() < 0 && lever::acos(C{2.0, -0.0}, approximate).imag() > 0);
    LEVER_TEST_CHECK(lever::acos(C{-2.0, 0.0}, approximate).real() == pi && lever::acos(C{1.0, 0.0}, approximate) == (C{0.0, -0.0}));
    LEVER_TEST_CHECK(lever::atanh(C{2.0, 0.0}, approximate).imag() == half_pi && lever::atanh(C{2.0, -0.0}, approximate).imag() == -half_pi);
    LEVER_TEST_CHECK(lever::atanh(C{1.0, 0.0}, approximate).real() == inf && lever::atanh(C{-1.0, 0.0}, approximate).real() == -inf);
    LEVER_TEST_CHECK(lever::atan(C{0.0, 2.0}, approximate).real() == half_pi && lever::atan(C{-0.0, 2.0}, approximate).real() == -half_pi);
    LEVER_TEST_CHECK(lever::asinh(C{0.0, 2.0}, approximate).real() > 0 && lever::asinh(C{-0.0, 2.0}, approximate).real() < 0);
    LEVER_TEST_CHECK(lever::acosh(C{-2.0, 0.0}, approximate).imag() == pi && lever::acosh(C{-2.0, -0.0}, approximate).imag() == -pi);
    LEVER_TEST_CHECK(lever::acosh(C{0.5, 0.0}, approximate).real() == 0 && lever::acosh(C{1.0, 0.0}, approximate) == (C{0.0, 0.0}));
    // On the real axis, the real functions themselves (correctly rounded), the zero kept.
    LEVER_TEST_CHECK(lever::sinh(C{0.75, -0.0}, approximate).real() == lever::sinh(0.75) &&
                     negative(lever::sinh(C{0.75, -0.0}, approximate).imag()));
    LEVER_TEST_CHECK(lever::tanh(C{0.75, -0.0}, approximate) == (C{lever::tanh(0.75), -0.0}));
    LEVER_TEST_CHECK(lever::sin(C{0.75, 0.0}, approximate).real() == lever::sin(0.75) && lever::cos(C{0.75, 0.0}, approximate).real() == lever::cos(0.75));
    LEVER_TEST_CHECK(lever::asin(C{0.5, -0.0}, approximate).imag() == 0 && negative(lever::asin(C{0.5, -0.0}, approximate).imag()));
    // Far away: the asymptotic forms, no overflow.
    C const far = lever::asin(C{1e308, 1e308}, approximate);
    LEVER_TEST_CHECK(far.real() == pi / 4 && far.imag() > 709 && far.imag() < 711);
    LEVER_TEST_CHECK(lever::tanh(C{30.0, 1.0}, approximate).real() == 1.0 && lever::tan(C{1.0, -30.0}, approximate).imag() == -1.0);
    return LEVER_TEST_RESULT();
}
