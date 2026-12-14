// The elementary functions on certified numbers (lever/notions/elementary_functions/certified.hpp): inclusion (the
// correct rounding r of f at points t of the enclosure, its bounds, drawn points and the points
// next to the extrema of sin and cos, encloses f(t) in [r⁻, r⁺], its neighbours, and the result
// must contain them), tightness for the monotone functions (the bounds are the neighbours of the
// correct roundings at the bounds), points where a theorem makes the value exact, the domains
// (lever::outside_domain outside, lever::undecidable across an edge or a pole), float, and constant
// evaluation.
#include <lever/certified>
#include <lever/elementary_functions> // after the type: the order does not matter (S53)

#include "../support/check.hpp"
#include "../certified/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace {

using lever::certified;
using lever::max;
using lever::min;
using lever::test::enclosure;
using lever::test::same_bounds;
using C = certified<double>;

constexpr double inf = std::numeric_limits<double>::infinity();

// Points: exact values by theorem, the neighbours of the correct rounding otherwise.
static_assert(same_bounds(lever::exp(C(0)), 1.0, 1.0) && same_bounds(lever::log(C(1)), 0.0, 0.0));
static_assert(same_bounds(lever::exp2(C(-1074)), 0x1p-1074, 0x1p-1074) && same_bounds(lever::exp2(C(10)), 1024.0, 1024.0));
static_assert(same_bounds(lever::log2(C(0x1p-1074)), -1074.0, -1074.0) && same_bounds(lever::log10(C(1000)), 3.0, 3.0));
static_assert(same_bounds(lever::sin(C(0)), 0.0, 0.0) && same_bounds(lever::cos(C(0)), 1.0, 1.0));
static_assert(same_bounds(lever::tan(C(0)), 0.0, 0.0) && same_bounds(lever::atan(C(0)), 0.0, 0.0));
static_assert(same_bounds(lever::expm1(C(0)), 0.0, 0.0) && same_bounds(lever::log1p(C(0)), 0.0, 0.0));
static_assert(same_bounds(lever::sinh(C(0)), 0.0, 0.0) && same_bounds(lever::cosh(C(0)), 1.0, 1.0) && same_bounds(lever::tanh(C(0)), 0.0, 0.0));
static_assert(same_bounds(lever::asinh(C(0)), 0.0, 0.0) && same_bounds(lever::acosh(C(1)), 0.0, 0.0) && same_bounds(lever::atanh(C(0)), 0.0, 0.0));
static_assert(same_bounds(lever::asin(C(0)), 0.0, 0.0) && same_bounds(lever::acos(C(1)), 0.0, 0.0));
static_assert(same_bounds(lever::pow(C(2), C(10)), 1024.0, 1024.0) && same_bounds(lever::pow(C(3), C(-1)), 0x1.5555555555554p-2, 0x1.5555555555556p-2));
static_assert(same_bounds(lever::pow(C(0.5), C(3)), 0.125, 0.125) && same_bounds(lever::pow(C(7), C(1)), 7.0, 7.0));
static_assert(same_bounds(lever::atan2(C(0), C(2)), 0.0, 0.0));
static_assert(same_bounds(lever::exp(C(1)), 0x1.5bf0a8b145768p1, 0x1.5bf0a8b14576ap1)); // e = 0x1.5bf0a8b1457695…p1
static_assert(same_bounds(lever::exp2(C(0.5)), 0x1.6a09e667f3bccp0, 0x1.6a09e667f3bcep0)); // √2 = 0x1.6a09e667f3bcc9…p0

// Ranges kept (infinite bounds: at run time, as GCC refuses an overflow in constant evaluation).
static_assert(lever::sin(enclosure(0.0, 3.2)).upper() == 1 && lever::sin(enclosure(0.0, 3.2)).lower() < 0);
static_assert(lever::cos(enclosure(-0.1, 0.1)).upper() == 1 && lever::cos(enclosure(3.0, 3.3)).lower() == -1);
static_assert(lever::sin(enclosure(0.0, 1.5)).upper() < 1 && lever::cos(enclosure(0.1, 3.0)).lower() > -1);

// Rounded correctly at the bounds, a bound is within one ulp of the tightest.
static_assert(same_bounds(lever::log(enclosure(2.0, 3.0)), lever::floating_point_arithmetic::predecessor(lever::log(2.0)), lever::floating_point_arithmetic::successor(lever::log(3.0))));

template <class E, class Function>
bool throws(Function f) {
    try {
        static_cast<void>(f());
    } catch (E const&) {
        return true;
    }
    return false;
}

// R contains both neighbours of r, the correct rounding of f at t, so that it contains f(t) itself;
// within the range [floor, ceiling] of f, which bounds f(t) too.
bool holds(C const& r_enclosure, double r, double floor, double ceiling) {
    double const below = lever::floating_point_arithmetic::predecessor(r) < floor ? floor : lever::floating_point_arithmetic::predecessor(r);
    double const above = ceiling < lever::floating_point_arithmetic::successor(r) ? ceiling : lever::floating_point_arithmetic::successor(r);
    return r_enclosure.lower() <= below && above <= r_enclosure.upper();
}

int failures = 0;

void expect(bool ok, char const* what, C const& x) {
    if (!ok && ++failures <= 20) {
        std::fprintf(stderr, "%s on [%a, %a]\n", what, x.lower(), x.upper());
    }
}

double uniform(std::uint64_t u, double a, double b) {
    return a + (b - a) * (static_cast<double>(u >> 11) * 0x1p-53);
}

// f(I) against f at the bounds, at 32 drawn points and at the given points of I. Outside the domain
// or across its edge, the exception is checked elsewhere.
template <class Point, class Enclosure>
void check_inclusion(char const* name, C const& x, Point f, Enclosure f_of, std::initializer_list<double> extra = {},
                     double floor = -inf, double ceiling = inf) {
    C r;
    try {
        r = f_of(x);
    } catch (lever::undecidable const&) {
        return;
    } catch (lever::outside_domain const&) {
        return;
    }
    auto const inside = [&](double t) {
        if (t < x.lower() || x.upper() < t) {
            return;
        }
        double const v = f(t);
        if (v == v && t != 0) {
            expect(holds(r, v, floor, ceiling), name, x);
        } else if (v == v) {
            expect(r.lower() <= v && v <= r.upper(), name, x); // t = 0: f(0) may be exact
        }
    };
    inside(x.lower());
    inside(x.upper());
    for (std::uint64_t k = 0; k < 32; ++k) {
        inside(uniform(lever::mix(std::bit_cast<std::uint64_t>(x.lower()), k), x.lower(), x.upper()));
    }
    for (double const t : extra) {
        inside(t);
    }
}

} // namespace

// exact_power (whether a^n is a floating-point number, for pow's exact corners) against exact rational
// arithmetic, the check it replaced (S53): odd significands times powers of two, every n in [−64, 64],
// across the exponent range, in binary64 and binary32.
// The protocol of enclosures (S53): certified numbers declare it; a type with bounds but no access of
// the library does not, and gets no function.
struct bounds_only {
    using lever_enclosure_bounds = double;
    double lower() const { return 0; }
    double upper() const { return 1; }
};
static_assert(lever::enclosure<lever::certified<double>> && lever::enclosure<lever::certified<float>>);
template <class X>
concept has_exp = requires(X const& x) { lever::exp(x); };
static_assert(!lever::enclosure<bounds_only> && !has_exp<bounds_only> && has_exp<lever::certified<double>>);

template <class F>
void check_exact_power() {
    for (std::uint64_t m : {1u, 3u, 5u, 7u, 9u, 15u, 255u, 1023u, 4095u, 94906265u, 2097151u}) {
        for (int e : {-1074, -1000, -600, -149, -126, -60, -1, 0, 1, 7, 52, 100, 500, 1000}) {
            F const a = static_cast<F>(static_cast<double>(m) * lever::floating_point_arithmetic::detail::two_to<double>(e < -1022 ? -1022 : e) *
                                       (e < -1022 ? lever::floating_point_arithmetic::detail::two_to<double>(e + 1022) : 1.0));
            if (!(a > F(0)) || !lever::floating_point_arithmetic::detail::is_finite(a)) {
                continue;
            }
            for (int n = -64; n <= 64; ++n) {
                if (n == 0) {
                    continue;
                }
                lever::rational const q = lever::pow(lever::rational(a), n);
                F const r = static_cast<F>(q);
                bool const expected = lever::floating_point_arithmetic::detail::is_finite(r) && lever::rational(r) == q;
                if (lever::elementary_functions::detail::exact_power(a, n) != expected) {
                    std::fprintf(stderr, "exact_power(%a, %d): expected %d\n", static_cast<double>(a), n, expected);
                    ++lever::test::failures;
                }
            }
        }
    }
}

int main() {
    check_exact_power<double>();
    check_exact_power<float>();
    double const half_pi = 0x1.921fb54442d18p0;
    for (std::uint64_t i = 0; i < 2000; ++i) {
        double a = uniform(lever::mix(107, 3 * i), -50, 50);
        double b = uniform(lever::mix(107, 3 * i + 1), -50, 50);
        if (b < a) {
            double const t = a;
            a = b;
            b = t;
        }
        if (i % 3 == 0) {
            b = a + uniform(lever::mix(107, 3 * i + 2), 0, 1e-3); // narrow enclosures
        }
        C const x = enclosure(a, b);
        check_inclusion("exp", x, [](double t) { return lever::exp(t); }, [](C const& u) { return lever::exp(u); }, {}, 0.0);
        check_inclusion("exp2", x, [](double t) { return lever::exp2(t); }, [](C const& u) { return lever::exp2(u); }, {}, 0.0);
        check_inclusion("expm1", x, [](double t) { return lever::expm1(t); }, [](C const& u) { return lever::expm1(u); }, {},
                        -1.0);
        check_inclusion("log", x, [](double t) { return lever::log(t); }, [](C const& u) { return lever::log(u); });
        check_inclusion("log2", x, [](double t) { return lever::log2(t); }, [](C const& u) { return lever::log2(u); });
        check_inclusion("log10", x, [](double t) { return lever::log10(t); }, [](C const& u) { return lever::log10(u); });
        check_inclusion("log1p", x, [](double t) { return lever::log1p(t); }, [](C const& u) { return lever::log1p(u); });
        check_inclusion("atan", x, [](double t) { return lever::atan(t); }, [](C const& u) { return lever::atan(u); });
        check_inclusion("tan", x, [](double t) { return lever::tan(t); }, [](C const& u) { return lever::tan(u); });
        check_inclusion("sinh", x, [](double t) { return lever::sinh(t); }, [](C const& u) { return lever::sinh(u); });
        check_inclusion("cosh", x, [](double t) { return lever::cosh(t); }, [](C const& u) { return lever::cosh(u); },
                        {0.0, -0x1p-30, 0x1p-30}, 1.0);
        check_inclusion("tanh", x, [](double t) { return lever::tanh(t); }, [](C const& u) { return lever::tanh(u); }, {}, -1.0,
                        1.0);
        check_inclusion("asinh", x, [](double t) { return lever::asinh(t); }, [](C const& u) { return lever::asinh(u); });
        C const above_one = enclosure(1 + (a < 0 ? -a : a), 1 + (a < 0 ? -a : a) + (b - a));
        check_inclusion("acosh", above_one, [](double t) { return lever::acosh(t); }, [](C const& u) { return lever::acosh(u); }, {},
                        0.0);
        C const inside = enclosure(a / 51, b / 51);
        check_inclusion("atanh", inside, [](double t) { return lever::atanh(t); }, [](C const& u) { return lever::atanh(u); });
        check_inclusion("asin", inside, [](double t) { return lever::asin(t); }, [](C const& u) { return lever::asin(u); });
        check_inclusion("acos", inside, [](double t) { return lever::acos(t); }, [](C const& u) { return lever::acos(u); }, {}, 0.0);
        // sin and cos: also the doubles around the extrema k·π/2 near the enclosure.
        double const k = static_cast<double>(static_cast<long long>(a / half_pi)) - 1;
        std::initializer_list<double> const near = {
            k * half_pi, (k + 1) * half_pi, lever::floating_point_arithmetic::successor((k + 1) * half_pi), (k + 2) * half_pi,
            lever::floating_point_arithmetic::predecessor((k + 2) * half_pi), (k + 3) * half_pi, (k + 4) * half_pi};
        check_inclusion("sin", x, [](double t) { return lever::sin(t); }, [](C const& u) { return lever::sin(u); }, near, -1.0,
                        1.0);
        check_inclusion("cos", x, [](double t) { return lever::cos(t); }, [](C const& u) { return lever::cos(u); }, near, -1.0,
                        1.0);
        // Two-argument functions: in the second argument at its bounds and at drawn points.
        C const y = enclosure(uniform(lever::mix(108, i), 0.5, 2.0), 2.5);
        C const z = enclosure(-1.5, uniform(lever::mix(109, i), -1.0, 3.0));
        C const positive = enclosure(a < 0 ? -a / 10 : a / 10, (b < 0 ? -b : b) / 10 + (a < 0 ? -a : a) / 10 + 0x1p-20);
        for (double const s : {y.lower(), y.upper(), uniform(lever::mix(110, i), y.lower(), y.upper())}) {
            check_inclusion("atan2", x, [s](double t) { return lever::atan2(t, s); }, [&](C const& u) { return lever::atan2(u, y); });
        }
        for (double const s : {z.lower(), z.upper(), uniform(lever::mix(111, i), z.lower(), z.upper())}) {
            check_inclusion("pow", positive, [s](double t) { return lever::pow(t, s); }, [&](C const& u) { return lever::pow(u, z); },
                            {}, 0.0);
        }
        for (double const s : {-2.0, -1.0, uniform(lever::mix(112, i), -2.0, -1.0)}) {
            check_inclusion("atan2 (left half-plane)", x, [s](double t) { return lever::atan2(t, s); },
                            [](C const& u) { return lever::atan2(u, enclosure(-2.0, -1.0)); });
        }
        // Tightness of the monotone functions: the neighbours of the correct roundings at the bounds.
        if (a != 0 && b != 0) {
            expect(same_bounds(lever::exp(x), lever::floating_point_arithmetic::predecessor(lever::exp(a)), lever::floating_point_arithmetic::successor(lever::exp(b))),
                   "exp tight", x);
            expect(same_bounds(lever::atan(x), lever::floating_point_arithmetic::predecessor(lever::atan(a)), lever::floating_point_arithmetic::successor(lever::atan(b))),
                   "atan tight", x);
            expect(same_bounds(lever::sinh(x), lever::floating_point_arithmetic::predecessor(lever::sinh(a)), lever::floating_point_arithmetic::successor(lever::sinh(b))),
                   "sinh tight", x);
        }
    }

    // Infinite bounds, as limits; ranges kept.
    LEVER_TEST_CHECK(same_bounds(lever::exp(enclosure(-inf, 0.0)), 0.0, 1.0) && same_bounds(lever::expm1(enclosure(-inf, 0.0)), -1.0, 0.0));
    LEVER_TEST_CHECK(lever::exp(C(-1000)).lower() == 0 && lever::exp(C(1000)).upper() == inf);
    LEVER_TEST_CHECK(same_bounds(lever::sin(enclosure(-inf, 0.0)), -1.0, 1.0) && same_bounds(lever::cos(enclosure(0.0, 0x1p60)), -1.0, 1.0));
    LEVER_TEST_CHECK(same_bounds(lever::tanh(enclosure(-inf, inf)), -1.0, 1.0) && same_bounds(lever::sinh(enclosure(-inf, 0.0)), -inf, 0.0));
    LEVER_TEST_CHECK(same_bounds(lever::cosh(enclosure(-inf, 0.0)), 1.0, inf) && lever::cosh(enclosure(-2.0, 1.0)).lower() == 1.0);
    LEVER_TEST_CHECK(lever::cosh(enclosure(-2.0, 1.0)).upper() == lever::floating_point_arithmetic::successor(lever::cosh(2.0)));
    LEVER_TEST_CHECK(same_bounds(lever::asinh(enclosure(-inf, 0.0)), -inf, 0.0) && same_bounds(lever::acosh(enclosure(1.0, inf)), 0.0, inf));

    // Domains: outside, lever::outside_domain; across the edge, lever::undecidable.
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::log(enclosure(-1.0, 1.0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::log(enclosure(0.0, 1.0)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::log(enclosure(-2.0, 0.0)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::log2(C(0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::log1p(enclosure(-1.0, 0.0)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::log1p(enclosure(-3.0, -1.0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::tan(enclosure(1.0, 2.0)); })); // π/2 inside
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::acosh(enclosure(0.0, 0.5)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::acosh(enclosure(0.0, 2.0)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::atanh(enclosure(1.0, 2.0)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::atanh(C(-1)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::atanh(enclosure(0.0, 1.0)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::asin(enclosure(2.0, 3.0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::acos(enclosure(0.0, 2.0)); }));
    LEVER_TEST_CHECK(same_bounds(lever::acos(enclosure(-1.0, 1.0)), 0.0, lever::floating_point_arithmetic::successor(0x1.921fb54442d18p1)));
    LEVER_TEST_CHECK(lever::asin(enclosure(-1.0, 1.0)).upper() == lever::floating_point_arithmetic::successor(0x1.921fb54442d18p0));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::tan(enclosure(-inf, 0.0)); }));
    LEVER_TEST_CHECK(lever::tan(enclosure(-1.0, 1.0)).upper() < 2 && lever::tan(C(half_pi)).lower() > 1e16);
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::pow(enclosure(0.0, 2.0), enclosure(-1.0, 1.0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::pow(enclosure(-1.0, 2.0), C(2)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::pow(enclosure(-2.0, -1.0), C(2)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::pow(C(0), enclosure(-2.0, 0.0)); }));
    LEVER_TEST_CHECK(same_bounds(lever::pow(enclosure(0.0, 2.0), enclosure(1.0, 2.0)), 0.0, 4.0));
    LEVER_TEST_CHECK(same_bounds(lever::pow(enclosure(2.0, inf), C(2)), 0.0, inf));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return lever::atan2(C(0), C(0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::atan2(enclosure(-1.0, 1.0), enclosure(-1.0, 1.0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return lever::atan2(enclosure(-1.0, 0.0), enclosure(-2.0, -1.0)); })); // the cut
    LEVER_TEST_CHECK(lever::atan2(enclosure(0.0, 1.0), enclosure(-2.0, -1.0)).upper() >= 0x1.921fb54442d18p1); // π included
    LEVER_TEST_CHECK(lever::atan2(C(0), C(-1)).lower() <= 0x1.921fb54442d18p1 && 0x1.921fb54442d19p1 <= lever::atan2(C(0), C(-1)).upper());
    LEVER_TEST_CHECK(same_bounds(lever::sqrt(max(enclosure(-1e-17, 4.0), 0)), 0.0, 2.0));

    // float.
    auto const e = lever::exp(certified<float>(1));
    LEVER_TEST_CHECK(e.lower() == lever::floating_point_arithmetic::predecessor(lever::exp(1.0f)) && e.upper() == lever::floating_point_arithmetic::successor(lever::exp(1.0f)));
    auto const s = lever::sin(lever::test::enclosure(1.0f, 2.0f));
    LEVER_TEST_CHECK(s.upper() == 1.0f && s.lower() == lever::floating_point_arithmetic::predecessor(lever::sin(1.0f)));
    LEVER_TEST_CHECK(same_bounds(lever::log10(certified<float>(10000000000LL)), 10.0f, 10.0f));

    LEVER_TEST_CHECK(failures == 0);
    return LEVER_TEST_RESULT();
}
