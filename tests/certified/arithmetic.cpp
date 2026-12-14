// lever::certified<F>, + − × ÷ sqrt abs min max, the comparisons and the correct rounding, against
// exact rational arithmetic (lever::rational, an independent exact implementation, itself checked
// against Python's Fraction): on deterministic samples of every binade, subnormals and zeros
// included, each result must be the tightest enclosure of the exact image (each bound rounded once,
// outward), hence a point when the exact result is a floating-point number. Then the domains
// (lever::outside_domain outside, lever::undecidable across the edge), the infinite bounds after an
// overflow, and dependency, which is not tracked.
#include <lever/certified>
#include <lever/rational>

#include "../support/check.hpp"
#include "check.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

using lever::certified;
using lever::max;
using lever::min;
using lever::rational;
using lever::tribool;
using lever::test::enclosure;
using lever::test::same_bounds;
using lever::test::tightest;

template <class E, class Function>
bool throws(Function f) {
    try {
        static_cast<void>(f());
    } catch (E const&) {
        return true;
    }
    return false;
}

rational least(rational const& a, rational const& b) { return b < a ? b : a; }
rational greatest(rational const& a, rational const& b) { return a < b ? b : a; }

// The verdict that exact bounds give to x < y and x == y.
tribool less(rational const& a, rational const& b, rational const& c, rational const& d) {
    if (b < c) return true;
    if (d <= a) return false;
    return lever::undecided;
}

tribool equal(rational const& a, rational const& b, rational const& c, rational const& d) {
    if (b < c || d < a) return false;
    if (a == b && c == d) return true; // then a = c
    return lever::undecided;
}

// The largest F whose square is at most q ≥ 0 (and the least whose square is at least q).
template <class F>
bool square_root_below(F r, rational const& q) {
    rational const s(r);
    return s * s <= q && (r == std::numeric_limits<F>::max() || q < rational(lever::floating_point_arithmetic::successor(r)) * rational(lever::floating_point_arithmetic::successor(r)));
}

template <class F>
bool square_root_above(F r, rational const& q) {
    if (r == std::numeric_limits<F>::infinity()) {
        return rational(std::numeric_limits<F>::max()) * rational(std::numeric_limits<F>::max()) < q;
    }
    rational const s(r);
    rational const p(lever::floating_point_arithmetic::predecessor(r));
    return q <= s * s && (r == 0 || p * p < q);
}

template <class F>
int check_samples(int count, std::uint64_t stream) {
    int failures = 0;
    auto const fail = [&](char const* what, certified<F> const& x, certified<F> const& y) {
        if (++failures <= 10) {
            std::fprintf(stderr, "%s: x = [%a, %a], y = [%a, %a]\n", what, static_cast<double>(x.lower()),
                         static_cast<double>(x.upper()), static_cast<double>(y.lower()),
                         static_cast<double>(y.upper()));
        }
    };
    for (int i = 0; i < count; ++i) {
        auto const x = lever::test::drawn_enclosure<F>(lever::mix(stream, static_cast<std::uint64_t>(2 * i)));
        auto const y = lever::test::drawn_enclosure<F>(lever::mix(stream, static_cast<std::uint64_t>(2 * i + 1)));
        rational const a(x.lower()), b(x.upper()), c(y.lower()), d(y.upper());

        if (!tightest(x + y, a + c, b + d) || !lever::test::clean(x + y)) fail("x + y", x, y);
        if (!tightest(x - y, a - d, b - c) || !lever::test::clean(x - y)) fail("x - y", x, y);
        if (!tightest(-x, -b, -a)) fail("-x", x, y);
        rational const p[4] = {a * c, a * d, b * c, b * d};
        if (!tightest(x * y, least(least(p[0], p[1]), least(p[2], p[3])),
                      greatest(greatest(p[0], p[1]), greatest(p[2], p[3]))) ||
            !lever::test::clean(x * y)) {
            fail("x * y", x, y);
        }
        if (sign(c) > 0 || sign(d) < 0) {
            rational const q[4] = {a / c, a / d, b / c, b / d};
            if (!tightest(x / y, least(least(q[0], q[1]), least(q[2], q[3])),
                          greatest(greatest(q[0], q[1]), greatest(q[2], q[3]))) ||
                !lever::test::clean(x / y)) {
                fail("x / y", x, y);
            }
        } else if (c.is_zero() && d.is_zero()) {
            if (!throws<lever::outside_domain>([&] { return x / y; })) fail("x / 0", x, y);
        } else if (!throws<lever::undecidable>([&] { return x / y; })) {
            fail("x / y across 0", x, y);
        }
        if (sign(a) >= 0) {
            auto const r = sqrt(x);
            if (!square_root_below(r.lower(), a) || !square_root_above(r.upper(), b)) fail("sqrt(x)", x, y);
        } else if (sign(b) < 0) {
            if (!throws<lever::outside_domain>([&] { return sqrt(x); })) fail("sqrt(x < 0)", x, y);
        } else if (!throws<lever::undecidable>([&] { return sqrt(x); })) {
            fail("sqrt(x across 0)", x, y);
        }
        rational const abs_low = sign(a) >= 0 ? a : sign(b) <= 0 ? -b : rational(0);
        rational const abs_high = greatest(abs(a), abs(b));
        if (!tightest(abs(x), abs_low, abs_high)) fail("abs(x)", x, y);
        if (!tightest(min(x, y), least(a, c), least(b, d)) || !tightest(max(x, y), greatest(a, c), greatest(b, d))) {
            fail("min, max", x, y);
        }

        // Comparisons: decided exactly when the exact bounds decide.
        if ((x < y) != less(a, b, c, d) || (x > y) != less(c, d, a, b) || (x == y) != equal(a, b, c, d) ||
            (x <= y) != !less(c, d, a, b) || (x >= y) != !less(a, b, c, d) || (x != y) != !equal(a, b, c, d)) {
            fail("comparisons", x, y);
        }
        // Against an exact value, compared exactly: the midpoint of y's bounds, a rational.
        rational const m = (c + d) / 2;
        if ((x < m) != less(a, b, m, m) || (m < x) != less(m, m, a, b) || (x == m) != equal(a, b, m, m) ||
            (m == x) != equal(a, b, m, m) || (x >= m) != !less(a, b, m, m) || (m != x) != !equal(a, b, m, m)) {
            fail("comparisons with a rational", x, y);
        }

        // The correct rounding: decided when both bounds round alike (rounding is monotone).
        F const low_rounded = static_cast<F>(a);
        F const high_rounded = static_cast<F>(b);
        bool const decided = low_rounded == high_rounded;
        bool const thrown = throws<lever::undecidable>([&] { return static_cast<F>(x); });
        if (decided == thrown || (decided && static_cast<F>(x) != low_rounded)) fail("static_cast<F>(x)", x, y);
        float const narrow_low = static_cast<float>(a);
        float const narrow_high = static_cast<float>(b);
        bool const narrow_thrown = throws<lever::undecidable>([&] { return static_cast<float>(x); });
        if ((narrow_low == narrow_high) == narrow_thrown ||
            (narrow_low == narrow_high && static_cast<float>(x) != narrow_low)) {
            fail("static_cast<float>(x)", x, y);
        }

        // Approximate values: inside; the width an upper bound, the tightest.
        F const middle = x.midpoint();
        if (middle < x.lower() || x.upper() < middle) fail("midpoint", x, y);
        if (x.width() != lever::test::round_up<F>(b - a)) fail("width", x, y);
    }
    return failures;
}

using lever::test::clean;

// Exact results are points: the tightest enclosure of a floating-point number is itself.
constexpr bool points() {
    using C = certified<double>;
    return same_bounds(C(1) + C(2), 3.0, 3.0) && same_bounds(C(6) / C(3), 2.0, 2.0) &&
           same_bounds(sqrt(C(4)), 2.0, 2.0) && same_bounds(C(0.1) * C(10), 0x1.0000000000000p0, 0x1.0000000000001p0) &&
           same_bounds(C(3) - C(3), 0.0, 0.0) && same_bounds(C(-2) * C(-3), 6.0, 6.0) &&
           same_bounds(certified<float>(0.5) / certified<float>(4), 0.125f, 0.125f) &&
           same_bounds(abs(C(-2)), 2.0, 2.0) && same_bounds(max(C(-1), 0), 0.0, 0.0);
}
static_assert(points());

// Not a point: 1/3 lies strictly between two neighbours.
static_assert(same_bounds(certified<double>(1) / certified<double>(3), 0x1.5555555555555p-2, 0x1.5555555555556p-2));

// Dependency is not tracked: x − x and x · x of an enclosure of width 1.
static_assert(same_bounds(enclosure(1.0, 2.0) - enclosure(1.0, 2.0), -1.0, 1.0));
static_assert(same_bounds(enclosure(-1.0, 1.0) * enclosure(-1.0, 1.0), -1.0, 1.0));
static_assert(same_bounds(abs(enclosure(-1.0, 1.0)) * abs(enclosure(-1.0, 1.0)), 0.0, 1.0));

static_assert(clean(-certified<double>(0)) && clean(certified<double>(-0.0)) && clean(enclosure(-0.0, -0.0)));

// Comparisons of certified numbers, three-valued.
static_assert((enclosure(1.0, 2.0) < enclosure(3.0, 4.0)).is_true() && (enclosure(1.0, 3.0) < enclosure(2.0, 4.0)).is_undecided());
static_assert((enclosure(3.0, 4.0) <= enclosure(1.0, 3.0)).is_undecided() && (enclosure(3.0, 4.0) <= enclosure(1.0, 2.0)).is_false());
static_assert((certified<double>(2) == certified<double>(2)).is_true() && (enclosure(1.0, 2.0) == enclosure(1.0, 2.0)).is_undecided());
static_assert((enclosure(1.0, 2.0) != enclosure(3.0, 4.0)).is_true());

} // namespace

int main() {
    LEVER_TEST_CHECK(check_samples<double>(3000, 0x4345'5254'4946'4945) == 0);
    LEVER_TEST_CHECK(check_samples<float>(3000, 0x4345'5254'4946'3332) == 0);

    using C = certified<double>;
    // After an overflow, a bound is infinite (the number is finite, unbounded on that side); 0 · ∞ = 0
    // for bounds; no ∞ − ∞ nor ∞ / ∞ arises. At run time: GCC refuses an overflow in constant
    // evaluation.
    double const inf = std::numeric_limits<double>::infinity();
    double const largest = std::numeric_limits<double>::max();
    C const beyond = C(largest) + C(largest);
    LEVER_TEST_CHECK(same_bounds(beyond, largest, inf) && same_bounds(-beyond, -inf, -largest));
    LEVER_TEST_CHECK(same_bounds(beyond * C(0), 0.0, 0.0) && same_bounds(beyond - beyond, -inf, inf));
    LEVER_TEST_CHECK(same_bounds(enclosure(1.0, 2.0) / beyond, 0.0, lever::floating_point_arithmetic::successor(0x1p-1023)));
    LEVER_TEST_CHECK(same_bounds(beyond / beyond, 0.0, inf));
    LEVER_TEST_CHECK(same_bounds(enclosure(-2.0, 1.0) * beyond, -inf, inf) && same_bounds(beyond * beyond, largest, inf));
    LEVER_TEST_CHECK(same_bounds(sqrt(beyond), 0x1.fffffffffffffp511, inf) && beyond.width() == inf);
    LEVER_TEST_CHECK(beyond.midpoint() == largest && (beyond - beyond).midpoint() == 0 && (-beyond).midpoint() == -largest);
    LEVER_TEST_CHECK((beyond > 1).is_true() && (beyond == C(largest)).is_undecided() && (beyond > C(largest)).is_undecided());
    LEVER_TEST_CHECK(static_cast<float>(beyond) == std::numeric_limits<float>::infinity()); // decided: overflow in float

    // Domains: entirely outside, lever::outside_domain; across the edge, lever::undecidable.
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return C(1) / C(0); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return C(1) / enclosure(-1.0, 1.0); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return C(1) / enclosure(0.0, 1.0); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return sqrt(enclosure(-2.0, -1.0)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return sqrt(enclosure(-1.0, 4.0)); }));
    LEVER_TEST_CHECK(same_bounds(sqrt(max(enclosure(-0x1p-60, 4.0), 0)), 0.0, 2.0)); // the hypothesis, written

    // Compound assignment, aliasing included.
    C x = enclosure(1.0, 2.0);
    x += x;
    LEVER_TEST_CHECK(same_bounds(x, 2.0, 4.0));
    x *= x;
    LEVER_TEST_CHECK(same_bounds(x, 4.0, 16.0));
    x -= x;
    LEVER_TEST_CHECK(same_bounds(x, -12.0, 12.0));
    x /= C(4);
    LEVER_TEST_CHECK(same_bounds(x, -3.0, 3.0));
    return LEVER_TEST_RESULT();
}
