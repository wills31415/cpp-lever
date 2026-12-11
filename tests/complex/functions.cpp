// The elementary functions on lever::complex<double> (design/decisions.md S49) against mpmath at 200
// bits (tools/references/complex_functions.py): each part within its published bound, in units in the
// last place of the exact value (abs 1.5, exp 3 or 5, log 3, sqrt 3); arg correctly rounded; the
// branch cuts, signed zeros and infinities of C's Annex G; the untagged calls refused.
#include <lever/elementary.hpp> // before the type: the order does not matter (S53)
#include <lever/complex.hpp>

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
    double const unit = lever::fpa::detail::ulp_of(hi);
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
                   requires(Z z) { lever::sqrt(z); } || requires(Z z) { lever::abs(z); };
static_assert(!untagged<C>);

} // namespace

int main() {
    using lever::approximate;
    int index = 0;
    for (auto const& c : vectors::cases) {
        C const z{from(c.a), from(c.b)};
        check(index, 0, lever::abs(z, approximate), c.abs, 1.5, "abs");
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
    std::printf("%d points; worst errors (ulps): abs %.3f, exp %.3f %.3f, log %.3f, sqrt %.3f %.3f\n", index, worst[0],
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
    LEVER_TEST_CHECK(lever::abs(C{nan, inf}, approximate) == inf && lever::abs(C{nan, 1.0}, approximate) != lever::abs(C{nan, 1.0}, approximate));
    LEVER_TEST_CHECK(lever::abs(C{3.0, 4.0}, approximate) == 5.0 && lever::arg(C{0.0, -1.0}) == -pi / 2);
    return LEVER_TEST_RESULT();
}
