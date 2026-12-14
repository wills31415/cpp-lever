// Powers of complex numbers over double (design/decisions.md S55): z^n correctly rounded, z^w and z^x
// approximate.
//
//     lever::complex<double> const z{2.0, 3.0};
//     lever::pow(z, 2);                    // −5 + 12i exactly
//     lever::pow(lever::complex<double>{0.0, 1.0}, 2);   // i² = −1 + 0i
//     lever::pow(z, -3);                   // each part the correct rounding of the part of z⁻³
//     lever::pow(z, lever::complex<double>{0.5, 1.0}, lever::approximate);   // e^(w log z)
//     lever::pow(lever::complex<double>{-4.0, 0.0}, 0.5, lever::approximate); // 0 + 2i exactly
//
// z^n for a machine integer n: each part is the exact part of z^n rounded to nearest, ties to even
// (subnormals and overflow included) — the reference, so the call needs no lever::approximate. The
// same bits on every compiler, platform and option set, in constant evaluation too (charter R3).
//
// Method (Ziv): z^|n| by repeated squaring in double-double complex arithmetic, each product within
// 2^−99 of the modulus, the parts rounded when the bound decides them; otherwise the same powering on
// z = (X + iY) 2^e with X, Y integers of P bits (big_integers), truncated, P doubling until decided — exact
// as long as no truncation drops a bit, so exact values and midpoints are decided too. A negative n:
// 1/z^|n| = conj(z^|n|)/|z^|n||², the quotient by integer division. A part is never zero unless z lies
// on an axis or a diagonal (z^n real makes z/z̄ a root of unity of ℚ(i)): those are the power of a
// real, placed, whose zero part takes the sign of its limit from the side the zero names (the first
// order term: (a ± 0i)^n = a^n ± i n a^(n−1) 0); on a diagonal, +0.
//
// Exceptional values (the limits where they exist, S55): z^0 = 1 + 0i for every z; 0^n = +0 + 0i for
// n > 0 and +∞ + 0i (the complex infinity) for n < 0; an infinite part on an axis or a diagonal, as the
// finite ones ((∞ + 0i)² = ∞ + 0i); one infinite part and the other finite, the limit by the first-order
// term ((∞ + 1i)³ = ∞ + ∞i); a NaN part, NaN + NaN i.
//
// z^w = e^(w log z) for a complex w, and z^x for a double x, asked for with lever::approximate (the
// principal value: log z cut along the negative real axis, the side named by the sign of a zero
// imaginary part, as log): each part within 3 ulps of its exact value plus 2^−64 (1 + |w log z|) |z^w|
// — the error of the angle w arg z, which matters only for a part far below the modulus (measured: 1.4
// ulps, and 2^−68.8 (1 + |w log z|) |z^w| beyond 3 ulps near a zero of a part). An integer exponent
// (x, or w real with an integer value) gives the correctly rounded power of pow(z, n); on an axis with
// a real exponent, the angle is an exact multiple of π/2 (cos πt, sin πt): (−4 + 0i)^0.5 = 0 + 2i. 0^w
// = 0 for Re w > 0, +∞ + 0i (the complex infinity) for Re w < 0, NaN for Re w = 0 (no limit); infinite
// and NaN parts follow e^(w log z) in IEEE arithmetic. The untagged calls are refused (S27).
//
// For every type of the protocol of complex numbers over double (<lever/notions/core/complex_number.hpp>:
// lever::complex<double> declares it), without including it: part of <lever/elementary_functions>.
#pragma once

#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/complex_number.hpp>
#include <lever/notions/elementary_functions/detail/primitives.hpp>
#include <lever/notions/elementary_functions/exponential.hpp>
#include <lever/notions/elementary_functions/trigonometric.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

namespace detail::complex_powers {
namespace bigint = big_integers;
namespace fpa = floating_point_arithmetic;

using bigint::natural;
using elementary_functions::detail::double_double;
using elementary_functions::detail::fast_two_sum;
using elementary_functions::detail::two_product;
using elementary_functions::detail::two_sum;

inline constexpr double infinity = std::numeric_limits<double>::infinity();

constexpr double absolute(double x) noexcept { return fpa::detail::sign_bit(x) ? -x : x; }

// Saturated at ±2^60: beyond, every value is far outside the range of double.
constexpr std::int64_t saturated(std::int64_t e) noexcept {
    constexpr std::int64_t limit = std::int64_t{1} << 60;
    return e > limit ? limit : e < -limit ? -limit : e;
}

// x · 2^k, exact: the result is representable (callers check the range).
constexpr double scaled(double x, std::int64_t k) noexcept {
    while (k > 1000) {
        x = fpa::detail::unfused_mul(x, 0x1p1000);
        k -= 1000;
    }
    while (k < -1000) {
        x = fpa::detail::unfused_mul(x, 0x1p-1000);
        k += 1000;
    }
    return fpa::detail::unfused_mul(x, fpa::detail::two_to<double>(static_cast<int>(k)));
}

// A binary format: binary64 (double) or binary32 (float), whose values are all doubles.
struct format {
    int precision, min_exponent, max_exponent;
};
inline constexpr format binary64{53, -1022, 1023};
inline constexpr format binary32{24, -126, 127};

// ±m · 2^e rounded to nearest, ties to even, in the format f (as a double): subnormals, ±0 below half
// the least one, ±∞ from the overflow threshold on.
constexpr double round_dyadic(bool negative, natural const& m, std::int64_t e, format f = binary64) {
    double const sign = negative ? -1.0 : 1.0;
    if (m.is_zero()) {
        return sign * 0.0;
    }
    auto const length = static_cast<std::int64_t>(m.bit_length());
    std::int64_t const top = length - 1 + e; // m 2^e in [2^top, 2^(top + 1))
    if (top > f.max_exponent) {
        return sign * infinity;
    }
    // The significant bits of the result: p, fewer in the subnormals.
    std::int64_t const kept = top >= f.min_exponent ? f.precision : top - f.min_exponent + f.precision;
    if (kept < 0) {
        return sign * 0.0; // below half the least subnormal
    }
    std::int64_t const shift = length - kept;
    if (shift <= 0) {
        return sign * scaled(static_cast<double>(m.words()[0]), e); // exact: at most p bits
    }
    natural const high = m >> static_cast<std::size_t>(shift);
    std::uint64_t q = high.is_zero() ? 0 : high.words()[0];
    bool const half = m.bit(static_cast<std::size_t>(shift - 1));
    bool const sticky = shift >= 2 && m.trailing_zeros() < static_cast<std::size_t>(shift - 1);
    if (half && (sticky || (q & 1u) != 0)) {
        ++q;
    }
    if (q == 0) {
        return sign * 0.0;
    }
    std::int64_t const k = shift + e;
    if (static_cast<std::int64_t>(std::bit_width(q)) - 1 + k > f.max_exponent) {
        return sign * infinity; // the rounding carried to 2^(emax + 1)
    }
    return sign * scaled(static_cast<double>(q), k);
}

// ---- Signed integers on naturals ------------------------------------------------------------------

struct signed_natural {
    bool negative = false;
    natural m;
};

constexpr signed_natural sum(signed_natural const& a, signed_natural const& b) {
    if (a.negative == b.negative) {
        natural t = a.m + b.m;
        return {a.negative && !t.is_zero(), static_cast<natural&&>(t)};
    }
    if (a.m >= b.m) {
        natural d = a.m - b.m;
        return {a.negative && !d.is_zero(), static_cast<natural&&>(d)};
    }
    return {b.negative, b.m - a.m};
}

constexpr signed_natural product(signed_natural const& a, signed_natural const& b) {
    natural p = a.m * b.m;
    return {a.negative != b.negative && !p.is_zero(), static_cast<natural&&>(p)};
}

constexpr signed_natural negated(signed_natural a) {
    a.negative = !a.negative && !a.m.is_zero();
    return a;
}

// ---- The multiprecision power ----------------------------------------------------------------------
//
// (X + iY) 2^e with a relative bound on the error of the modulus: |computed − exact| ≤ error |exact|
// (0 and exact = true while no truncation has dropped a bit).

struct big_value {
    signed_natural x, y;
    std::int64_t e = 0;
    double error = 0;
    bool exact = true;
};

// A double as m 2^e (m natural), e for the least significant bit kept.
constexpr void decompose(double v, natural& m, std::int64_t& e) {
    std::uint64_t const b = std::bit_cast<std::uint64_t>(v);
    int const biased = static_cast<int>((b >> 52) & 0x7ff);
    std::uint64_t significand = b & ((std::uint64_t{1} << 52) - 1);
    if (biased != 0) {
        significand |= std::uint64_t{1} << 52;
    }
    e = biased == 0 ? -1074 : biased - 1075;
    m = natural(significand);
}

constexpr big_value from_parts(double a, double b) {
    natural ma, mb;
    std::int64_t ea = 0, eb = 0;
    decompose(a, ma, ea);
    decompose(b, mb, eb);
    std::int64_t const e = ma.is_zero() ? eb : mb.is_zero() ? ea : (ea < eb ? ea : eb);
    big_value v;
    v.x = {fpa::detail::sign_bit(a) && !ma.is_zero(), ma.is_zero() ? ma : ma << static_cast<std::size_t>(ea - e)};
    v.y = {fpa::detail::sign_bit(b) && !mb.is_zero(), mb.is_zero() ? mb : mb << static_cast<std::size_t>(eb - e)};
    v.e = e;
    return v;
}

constexpr std::size_t width(big_value const& v) noexcept {
    std::size_t const a = v.x.m.bit_length(), b = v.y.m.bit_length();
    return a > b ? a : b;
}

// A sound upper bound of a + b + ab (relative errors composed), rounded up.
constexpr double compose(double a, double b) noexcept { return (a + b + a * b) * (1 + 0x1p-50); }

// Down to `precision` bits (truncation toward zero, one unit at most per part: 2^(2 − P) of the
// modulus, whose larger part has P bits); exact values first lose their common trailing zeros.
constexpr void truncate(big_value& v, std::size_t precision) {
    if (v.exact && !(v.x.m.is_zero() && v.y.m.is_zero())) {
        std::size_t const tx = v.x.m.is_zero() ? ~std::size_t{0} : v.x.m.trailing_zeros();
        std::size_t const ty = v.y.m.is_zero() ? ~std::size_t{0} : v.y.m.trailing_zeros();
        std::size_t const t = tx < ty ? tx : ty;
        if (t > 0) {
            v.x.m >>= t;
            v.y.m >>= t;
            v.e = saturated(v.e + static_cast<std::int64_t>(t));
        }
    }
    std::size_t const w = width(v);
    if (w <= precision) {
        return;
    }
    std::size_t const s = w - precision;
    bool const dropped = (!v.x.m.is_zero() && v.x.m.trailing_zeros() < s) || (!v.y.m.is_zero() && v.y.m.trailing_zeros() < s);
    v.x.m >>= s;
    v.y.m >>= s;
    v.x.negative = v.x.negative && !v.x.m.is_zero();
    v.y.negative = v.y.negative && !v.y.m.is_zero();
    v.e = saturated(v.e + static_cast<std::int64_t>(s));
    if (dropped) {
        v.exact = false;
        v.error = compose(v.error, fpa::detail::two_to<double>(2 - static_cast<int>(precision)));
    }
}

constexpr big_value multiply(big_value const& u, big_value const& v, std::size_t precision) {
    big_value r;
    r.x = sum(product(u.x, v.x), negated(product(u.y, v.y)));
    r.y = sum(product(u.x, v.y), product(u.y, v.x));
    r.e = saturated(u.e + v.e);
    r.exact = u.exact && v.exact;
    r.error = r.exact ? 0.0 : compose(u.error, v.error);
    truncate(r, precision);
    return r;
}

// 1/u = (X − iY) / (X² + Y²) 2^−e, each quotient of P bits at least; exact when both divisions are.
constexpr big_value reciprocal(big_value const& u, std::size_t precision) {
    natural const d = u.x.m * u.x.m + u.y.m * u.y.m;
    std::size_t const k = precision + width(u) + 2;
    auto const qx = bigint::divide(u.x.m << k, d);
    auto const qy = bigint::divide(u.y.m << k, d);
    big_value r;
    r.x = {u.x.negative && !qx.quotient.is_zero(), qx.quotient};
    r.y = {!u.y.negative && !qy.quotient.is_zero(), qy.quotient};
    r.e = saturated(-u.e - static_cast<std::int64_t>(k));
    r.exact = u.exact && qx.remainder.is_zero() && qy.remainder.is_zero();
    // 1/ũ within ε/(1 − ε) of 1/u, then the truncations of the quotients.
    r.error = r.exact ? 0.0 : compose(u.error * (1 + 2 * u.error), fpa::detail::two_to<double>(2 - static_cast<int>(precision)));
    truncate(r, precision);
    return r;
}

constexpr big_value power(double a, double b, std::uint64_t m, bool inverse, std::size_t precision) {
    big_value result;
    result.x = {false, natural(1)};
    big_value base = from_parts(a, b);
    truncate(base, precision);
    for (std::uint64_t k = m; k != 0; k >>= 1) {
        if ((k & 1u) != 0) {
            result = multiply(result, base, precision);
        }
        if (k > 1) {
            base = multiply(base, base, precision);
        }
    }
    return inverse ? reciprocal(result, precision) : result;
}

// The rounding of one part of v · 2^extra, or false when the error bound leaves it undecided.
constexpr bool decide_part(big_value const& v, signed_natural const& part, std::int64_t extra, format f, double& out) {
    std::int64_t const e = saturated(v.e + extra);
    if (v.exact) {
        out = round_dyadic(part.negative, part.m, e, f);
        return true;
    }
    // The error of a part is at most error · |exact| ≤ error (|X| + |Y|)(1 + error) < 2^(width + 1 + r)
    // units, error ≤ 2^r.
    int r = fpa::detail::exponent_of(v.error) + 1;
    std::int64_t const units = static_cast<std::int64_t>(width(v)) + 2 + r;
    natural const epsilon = units <= 0 ? natural(1) : natural(1) << static_cast<std::size_t>(units);
    signed_natural const low = sum(part, signed_natural{true, epsilon});
    signed_natural const high = sum(part, signed_natural{false, epsilon});
    double const l = round_dyadic(low.negative, low.m, e, f), h = round_dyadic(high.negative, high.m, e, f);
    if (std::bit_cast<std::uint64_t>(l) != std::bit_cast<std::uint64_t>(h)) {
        return false;
    }
    out = l;
    return true;
}

// ---- The fast phase in double-double ---------------------------------------------------------------
//
// (x + iy) 2^e, the larger part in [1, 2) (scalings by powers of two, exact but for parts pushed into
// the subnormals: below 2^−1000 of the modulus), each product within 2^−99 of |u||v| (the dd products
// within 2^−104 of their terms, |x1 x2| + |y1 y2| ≤ |u||v|): the relative errors compose.

struct small_value {
    double xh, xl, yh, yl;
    std::int64_t e;
    double error;
};

constexpr void normalize(small_value& v) noexcept {
    double const m = absolute(v.xh) > absolute(v.yh) ? absolute(v.xh) : absolute(v.yh);
    int const k = fpa::detail::exponent_of(m);
    if (k == 0) {
        return;
    }
    double const s = fpa::detail::two_to<double>(-k);
    v.xh = fpa::detail::unfused_mul(v.xh, s);
    v.xl = fpa::detail::unfused_mul(v.xl, s);
    v.yh = fpa::detail::unfused_mul(v.yh, s);
    v.yl = fpa::detail::unfused_mul(v.yl, s);
    v.e = saturated(v.e + k);
    v.error = compose(v.error, 0x1p-1000);
}

constexpr double_double dd_product(double ah, double al, double bh, double bl) noexcept {
    auto const [p, p_error] = two_product(ah, bh);
    return fast_two_sum(p, p_error + (ah * bl + al * bh));
}

constexpr double_double dd_sum(double_double p, double_double q) noexcept {
    auto const [s, s_error] = two_sum(p.hi, q.hi);
    return fast_two_sum(s, s_error + (p.lo + q.lo));
}

constexpr small_value dd_multiply(small_value const& u, small_value const& v) noexcept {
    double_double const xx = dd_product(u.xh, u.xl, v.xh, v.xl), yy = dd_product(u.yh, u.yl, v.yh, v.yl);
    double_double const xy = dd_product(u.xh, u.xl, v.yh, v.yl), yx = dd_product(u.yh, u.yl, v.xh, v.xl);
    double_double const re = dd_sum(xx, {-yy.hi, -yy.lo}), im = dd_sum(xy, yx);
    small_value r{re.hi, re.lo, im.hi, im.lo, saturated(u.e + v.e), compose(compose(u.error, v.error), 0x1p-99)};
    normalize(r);
    return r;
}

// The fast phase: the parts of z^±m, or false when the bound or the range leaves one undecided (the
// parts known to be zero are not asked for).
constexpr bool fast_power(double a, double b, std::uint64_t m, bool inverse, std::int64_t extra, bool want_x,
                          bool want_y, format f, double& re, double& im) noexcept {
    small_value result{1.0, 0.0, 0.0, 0.0, 0, 0.0};
    small_value base{a, 0.0, b, 0.0, 0, 0.0};
    normalize(base);
    for (std::uint64_t k = m; k != 0; k >>= 1) {
        if ((k & 1u) != 0) {
            result = dd_multiply(result, base);
        }
        if (k > 1) {
            base = dd_multiply(base, base);
        }
    }
    if (inverse) { // conj(u)/|u|², |u|² ≥ 1 (the larger part in [1, 2))
        double_double const d = dd_sum(dd_product(result.xh, result.xl, result.xh, result.xl),
                                       dd_product(result.yh, result.yl, result.yh, result.yl));
        double_double const x = elementary_functions::detail::divide({result.xh, result.xl}, d);
        double_double const y = elementary_functions::detail::divide({-result.yh, -result.yl}, d);
        result = {x.hi, x.lo, y.hi, y.lo, saturated(-result.e), compose(result.error * (1 + 2 * result.error), 0x1p-99)};
        normalize(result);
    }
    std::int64_t const e = saturated(result.e + extra);
    double const epsilon = result.error * (absolute(result.xh) + absolute(result.yh)) * 1.01;
    auto const decide = [&](double h, double l, double& out) {
        if (h == 0) {
            return false;
        }
        std::int64_t const top = fpa::detail::exponent_of(h) + e;
        if (top < -1000 || top > 1000) {
            return false; // near the subnormals or the overflow: the exact phase
        }
        if (f.precision == 53) {
            if (!(h + (l - epsilon) == h && h + (l + epsilon) == h)) {
                return false;
            }
            out = scaled(h, e);
            return true;
        }
        // binary32, the value far inside its range: the bounds in double (a margin of one ulp of double
        // for their roundings), both rounding to the same float.
        if (top < -100 || top > 100) {
            return false;
        }
        double const margin = epsilon + absolute(h) * 0x1p-52;
        float const low = elementary_functions::detail::to_float(scaled(h + (l - margin), e));
        float const high = elementary_functions::detail::to_float(scaled(h + (l + margin), e));
        if (std::bit_cast<std::uint32_t>(low) != std::bit_cast<std::uint32_t>(high)) {
            return false;
        }
        out = static_cast<double>(low);
        return true;
    };
    return (!want_x || decide(result.xh, result.xl, re)) && (!want_y || decide(result.yh, result.yl, im));
}

// The parts of z^±m · 2^extra (those asked for), correctly rounded: the fast phase, then Ziv's loop.
constexpr void power_parts(double a, double b, std::uint64_t m, bool inverse, std::int64_t extra, bool want_x, bool want_y,
                           format f, double& re, double& im) {
    if (fast_power(a, b, m, inverse, extra, want_x, want_y, f, re, im)) {
        return;
    }
    // A part that is not exact is never a midpoint nor zero here (the axes and diagonals are placed by
    // the caller), so the loop ends; exact values are decided once P holds them.
    for (std::size_t precision = 160;; precision *= 2) {
        big_value const v = power(a, b, m, inverse, precision);
        if ((!want_x || decide_part(v, v.x, extra, f, re)) && (!want_y || decide_part(v, v.y, extra, f, im))) {
            return;
        }
    }
}

// |c|^±m · 2^extra, correctly rounded (c ≠ 0 finite).
constexpr double real_power(double c, std::uint64_t m, bool inverse, std::int64_t extra, format f) {
    double re = 0, im = 0;
    power_parts(absolute(c), 0.0, m, inverse, extra, true, false, f, re, im);
    return re;
}

// |c|^±m · 2^extra for c ≠ 0, ∞ included (∞ and 0).
constexpr double magnitude_power(double c, std::uint64_t m, bool inverse, std::int64_t extra, format f) {
    if (!fpa::detail::is_finite(c)) {
        return inverse ? 0.0 : infinity;
    }
    return real_power(c, m, inverse, extra, f);
}

// Two parts.
struct units {
    double re, im;
};

// −1 when odd(k) and negative, else 1: the sign of c^k.
constexpr double sign_of_power(bool negative, std::uint64_t k) noexcept { return negative && (k & 1u) != 0 ? -1.0 : 1.0; }

// i^k, k in [0, 3].
constexpr units unit_power(std::uint64_t k) noexcept {
    constexpr units table[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    return table[k & 3u];
}

// ---- z^w = e^(w log z), approximate ------------------------------------------------------------------
//
// log z = L + iΘ in double-double: L = ½ log(a² + b²) + k ln 2 (the parts scaled by 2^−k, the sum of
// squares exact to 2^−104, log_accurate: 2^−72 relatively plus 2^−80 absolutely), Θ = arg z (atan_kernel,
// 2^−66 relatively); u + iv = w log z (products in double-double); e^u (the fast phase of exp, its
// argument in double-double, the exponent kept apart) and cos v, sin v (the reduction of v_hi, v_lo
// added to the reduced argument). An absolute error δ on u and v makes a relative error δ on the
// modulus and an absolute error δ |z^w| on each part.

struct dd_complex {
    double_double re, im;
};

// x · 2^k rounded once (into the subnormals, or ±∞ beyond the overflow).
constexpr double scale_rounded(double x, std::int64_t k) noexcept {
    if (x == 0 || !fpa::detail::is_finite(x)) {
        return x;
    }
    std::int64_t const target = fpa::detail::exponent_of(x) + k;
    if (target >= 1024) {
        return fpa::detail::sign_bit(x) ? -infinity : infinity;
    }
    if (target < -1080) {
        return fpa::detail::sign_bit(x) ? -0.0 : 0.0;
    }
    if (target >= -1022) {
        return scaled(x, k);
    }
    int const to_least = -1022 - fpa::detail::exponent_of(x); // x 2^to_least: normal, exponent −1022
    return fpa::detail::unfused_mul(scaled(x, to_least), fpa::detail::two_to<double>(static_cast<int>(k - to_least)));
}

// log z in double-double, z finite and nonzero.
constexpr dd_complex logarithm(double a, double b) noexcept {
    using namespace elementary_functions::detail;
    double const ax = absolute(a), ay = absolute(b);
    double const m = ax > ay ? ax : ay;
    int const k = fpa::detail::exponent_of(m);
    double const as = scale_rounded(a, -k), bs = scale_rounded(b, -k); // the larger in [1, 2), exact
    double_double const s = dd_sum(dd_product(as, 0.0, as, 0.0), dd_product(bs, 0.0, bs, 0.0)); // in [1, 8)
    auto const [l, l_lo] = log_accurate(bits(s.hi));
    double_double const half = fast_two_sum(0.5 * l, 0.5 * (l_lo + s.lo / s.hi));
    auto const [kl, kl_error] = two_product(static_cast<double>(k), ln2_hi);
    double_double const re = dd_sum(half, fast_two_sum(kl, kl_error + static_cast<double>(k) * ln2_lo));
    // arg z: the ratio of the smaller part to the larger, atan_kernel, then the quadrant.
    bool const swap = ay > ax;
    double_double const q = divide({swap ? ax : ay, 0.0}, {swap ? ay : ax, 0.0});
    double_double angle = atan_kernel(q.hi, q.lo);
    if (swap) {
        angle = subtract_from(pio2_hi, pio2_lo, angle);
    }
    if (fpa::detail::sign_bit(a)) {
        angle = subtract_from(pi_hi, pi_lo, angle);
    }
    if (fpa::detail::sign_bit(b)) {
        angle = {-angle.hi, -angle.lo};
    }
    return {re, angle};
}

// (c + id)(L + iΘ) in double-double.
constexpr dd_complex times(double c, double d, dd_complex const& l) noexcept {
    auto const product = [](double x, double_double y) {
        auto const [p, p_error] = two_product(x, y.hi);
        return fast_two_sum(p, p_error + x * y.lo);
    };
    double_double const cl = product(c, l.re), dt = product(d, l.im), ct = product(c, l.im), dl = product(d, l.re);
    return {dd_sum(cl, {-dt.hi, -dt.lo}), dd_sum(ct, dl)};
}

// cos v and sin v, v in double-double (finite).
constexpr dd_complex cis(double_double v) noexcept {
    using namespace elementary_functions::detail;
    bool const negative = v.hi < 0;
    auto const [quadrant, r_hi, r_lo] = reduce(negative ? -v.hi : v.hi);
    auto const [rh, rl] = two_sum(r_hi, r_lo + (negative ? -v.lo : v.lo));
    sincos_point const point = sincos_prepare(rh, rl);
    double_double const s = sin_of(point), c = cos_of(point);
    double_double sine{}, cosine{};
    switch (quadrant & 3) {
    case 0:
        sine = s;
        cosine = c;
        break;
    case 1:
        sine = c;
        cosine = {-s.hi, -s.lo};
        break;
    case 2:
        sine = {-s.hi, -s.lo};
        cosine = {-c.hi, -c.lo};
        break;
    default:
        sine = {-c.hi, -c.lo};
        cosine = s;
        break;
    }
    if (negative) {
        sine = {-sine.hi, -sine.lo};
    }
    return {cosine, sine};
}

// e^u (cos v + i sin v), w = u + iv in double-double: e^u = (h + l) 2^e (the fast phase of exp on
// u − e ln 2, u_lo folded into the reduction), each part a double-double product scaled once.
constexpr units exponential(dd_complex const& w) noexcept {
    using namespace elementary_functions::detail;
    double_double const u = w.re;
    dd_complex const c = cis(w.im);
    if (u.hi > 1100.0 || u.hi < -1100.0) { // the modulus far beyond the range: ±∞ or ±0, the signs of cis
        double const m = u.hi > 0 ? infinity : 0.0;
        return {c.re.hi < 0 ? -m : m, c.im.hi < 0 ? -m : m};
    }
    auto const [k, r_hi, r_lo] = reduce_exp(u.hi);
    auto const [rh, rl] = two_sum(r_hi, r_lo + u.lo);
    int const e = exp_exponent(k);
    double h = 0, l = 0;
    exp_double_double(k - (static_cast<std::int64_t>(e) << exp_table_bits), rh, rl, h, l); // e^(u − e ln 2)
    auto const part = [&](double_double t) {
        double_double const p = dd_product(h, l, t.hi, t.lo);
        return scale_rounded(p.hi + p.lo, e);
    };
    return {part(c.re), part(c.im)};
}

// cos πf and sin πf, f exact (|f| < 2^52): exact at the multiples of 1/2, otherwise from |g| ≤ 1/4 by
// the symmetries, πg in double-double.
constexpr units cis_pi(double f) noexcept {
    using namespace elementary_functions::detail;
    f -= 2.0 * static_cast<double>(static_cast<std::int64_t>(f * 0.5)); // exact, in (−2, 2)
    if (f > 1.0) {
        f -= 2.0;
    } else if (f < -1.0) {
        f += 2.0;
    }
    double const sign = fpa::detail::sign_bit(f) ? -1.0 : 1.0;
    double g = absolute(f); // cos π(−g) = cos πg, sin π(−g) = −sin πg
    double cos_sign = 1.0;
    if (g > 0.5) { // cos π(1 − g) = −cos πg, sin π(1 − g) = sin πg
        g = 1.0 - g;
        cos_sign = -1.0;
    }
    if (g == 0) {
        return {cos_sign, sign * 0.0};
    }
    if (g == 0.5) {
        return {0.0, sign};
    }
    bool const swap = g > 0.25; // sin πg = cos π(1/2 − g)
    if (swap) {
        g = 0.5 - g;
    }
    auto const [p, p_error] = two_product(g, pi_hi);
    sincos_point const point = sincos_prepare(p, p_error + g * pi_lo);
    double_double const s = sin_of(point), c = cos_of(point);
    double const sv = swap ? c.hi + c.lo : s.hi + s.lo, cv = swap ? s.hi + s.lo : c.hi + c.lo;
    return {cos_sign * cv, sign * sv};
}

} // namespace detail::complex_powers

namespace detail::complex_powers {
namespace fpa = floating_point_arithmetic;

// z^±m for one infinite part and the other finite and nonzero (two infinite parts lie on a diagonal, a
// zero one on an axis): the limit, by the first-order term. For A infinite and B finite,
// (A + iB)^m = A^m + i m A^(m−1) B + …: ±∞ + i(±∞) (B for m = 1), the signs of A^m and of A^(m−1) B;
// for B infinite, z = i (B − iA) and z^m = i^m (B − iA)^m; a negative exponent, the inverse: zeros of the
// signs of conj(z^m).
constexpr units infinite_power(double a, double b, std::uint64_t m, bool inverse) noexcept {
    bool const rotated = fpa::detail::is_finite(a); // b infinite: z = i (b − ia)
    double const big = rotated ? b : a, small = rotated ? -a : b;
    double const big_sign = fpa::detail::sign_bit(big) ? -1.0 : 1.0, small_sign = fpa::detail::sign_bit(small) ? -1.0 : 1.0;
    units w{sign_of_power(big_sign < 0, m) * infinity,
            m == 1 ? small : sign_of_power(big_sign < 0, m - 1) * small_sign * infinity};
    if (inverse) { // conj(w)/|w|²: zeros, signed
        w = {(fpa::detail::sign_bit(w.re) ? -1.0 : 1.0) * 0.0, (fpa::detail::sign_bit(w.im) ? 1.0 : -1.0) * 0.0};
    }
    if (rotated) { // times i^n
        std::uint64_t const k = inverse ? (4 - m % 4) % 4 : m % 4;
        for (std::uint64_t i = 0; i < k; ++i) {
            w = {-w.im, w.re};
        }
    }
    return w;
}

// The parts of z^±m (m = 0: 1 + 0i), each correctly rounded.
constexpr units integer_power(double a, double b, bool inverse, std::uint64_t m, format f) {
    if (m == 0) {
        return {1.0, 0.0};
    }
    if (fpa::detail::is_nan(a) || fpa::detail::is_nan(b)) {
        constexpr double nan = std::numeric_limits<double>::quiet_NaN();
        return {nan, nan}; // no direction: NaN + NaN i
    }
    bool const zero_a = fpa::detail::is_zero(a), zero_b = fpa::detail::is_zero(b);
    if (zero_a && zero_b) {
        return inverse ? units{infinity, 0.0} : units{0.0, 0.0}; // 0 has no direction: +0 + 0i, the complex infinity
    }
    double const n_sign = inverse ? -1.0 : 1.0;
    std::uint64_t const m_minus_one_parity = inverse ? (m + 1) & 1u : (m - 1) & 1u; // the parity of n − 1
    if (zero_b) { // a^n ± i n a^(n−1) 0
        double const re = sign_of_power(a < 0, m) * magnitude_power(a, m, inverse, 0, f);
        double const im_sign = n_sign * (a < 0 && m_minus_one_parity != 0 ? -1.0 : 1.0) * (fpa::detail::sign_bit(b) ? -1.0 : 1.0);
        return {re, im_sign * 0.0};
    }
    if (zero_a) { // (ib)^n = b^n i^n, the zero part from n (ib)^(n−1) (±0)
        std::uint64_t const k = inverse ? (4 - m % 4) % 4 : m % 4;
        double const magnitude = sign_of_power(b < 0, m) * magnitude_power(b, m, inverse, 0, f);
        units const u = unit_power(k), previous = unit_power((k + 3) % 4);
        double const zero_sign = n_sign * (b < 0 && m_minus_one_parity != 0 ? -1.0 : 1.0) * (previous.re + previous.im) *
                                 (fpa::detail::sign_bit(a) ? -1.0 : 1.0);
        return u.re != 0 ? units{u.re * magnitude, zero_sign * 0.0} : units{zero_sign * 0.0, u.im * magnitude};
    }
    if (absolute(a) == absolute(b)) {
        // z = a (1 + s i): (1 + s i)^m = (2 s i)^q (1 + s i)^r, q = ⌊m/2⌋, r = m mod 2.
        double const s = (a < 0) == (b < 0) ? 1.0 : -1.0;
        std::uint64_t const q = m / 2;
        units u = unit_power(q % 4);
        double const sq = (q & 1u) != 0 ? s : 1.0;
        u = {u.re * sq, u.im * sq};
        if ((m & 1u) != 0) {
            u = {u.re - s * u.im, s * u.re + u.im};
        }
        bool const both = u.re != 0 && u.im != 0;
        std::int64_t const extra = inverse ? -static_cast<std::int64_t>(q) - (both ? 1 : 0) : static_cast<std::int64_t>(q);
        double const magnitude = sign_of_power(a < 0, m) * magnitude_power(a, m, inverse, extra, f);
        if (inverse) {
            u.im = -u.im; // conj
        }
        return {u.re != 0 ? u.re * magnitude : 0.0, u.im != 0 ? u.im * magnitude : 0.0}; // the zero parts +0
    }
    if (!fpa::detail::is_finite(a) || !fpa::detail::is_finite(b)) {
        return infinite_power(a, b, m, inverse);
    }
    double re = 0, im = 0;
    power_parts(a, b, m, inverse, 0, true, true, f, re, im);
    return {re, im};
}

// z^w = e^(w log z), w = c + id (the guarantee: the top of this file).
constexpr units approximate_power(double a, double b, double c, double d, format f) {
    using elementary_functions::detail::classify_integer;
    bool const real_exponent = fpa::detail::is_zero(d);
    if (real_exponent && fpa::detail::is_finite(c) && absolute(c) < 0x1p63 && classify_integer(c).integer) {
        auto const n = static_cast<std::int64_t>(c); // an integer exponent: the correctly rounded power
        bool const inverse = n < 0;
        return integer_power(a, b, inverse, inverse ? std::uint64_t{0} - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n), f);
    }
    bool const finite = fpa::detail::is_finite(a) && fpa::detail::is_finite(b) && fpa::detail::is_finite(c) &&
                        fpa::detail::is_finite(d);
    if (finite && fpa::detail::is_zero(a) && fpa::detail::is_zero(b)) {
        if (c > 0) {
            return {0.0, 0.0}; // the modulus tends to 0
        }
        if (c < 0) {
            return {infinity, 0.0}; // to ∞ whatever the direction: the complex infinity
        }
        return {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()}; // Re w = 0: no limit
    }
    if (!finite) { // the textbook formula in IEEE arithmetic
        double const l = lever::log(fpa::detail::is_finite(a) && fpa::detail::is_finite(b) ? absolute(a) + absolute(b) : infinity);
        double const t = lever::atan2(b, a);
        double const u = c * l - d * t, v = c * t + d * l, e = lever::exp(u);
        return {e * lever::cos(v), e * lever::sin(v)};
    }
    if (real_exponent && (fpa::detail::is_zero(a) || fpa::detail::is_zero(b))) {
        // On an axis: |z|^x (cos πtx + i sin πtx), t = arg z / π in {0, ±1/2, ±1}, exact.
        double const r = fpa::detail::is_zero(b) ? absolute(a) : absolute(b);
        double const magnitude = lever::pow(r, c);
        if (fpa::detail::is_zero(b) && !fpa::detail::sign_bit(a)) { // a^x ± i x a^(x−1) 0
            double const zero_sign = (c < 0 ? -1.0 : 1.0) * (fpa::detail::sign_bit(b) ? -1.0 : 1.0);
            return {magnitude, zero_sign * 0.0};
        }
        double const t = fpa::detail::is_zero(b) ? (fpa::detail::sign_bit(b) ? -1.0 : 1.0) : (b < 0 ? -0.5 : 0.5);
        units const unit = cis_pi(t * c);
        return {unit.re == 0 ? unit.re : unit.re * magnitude, unit.im == 0 ? unit.im : unit.im * magnitude};
    }
    return exponential(times(c, d, logarithm(a, b)));
}

} // namespace detail::complex_powers

// z^n, each part correctly rounded (the guarantee and the exceptional values: the top of this file), over
// double and over float (decided in binary32 itself, not rounded twice).
template <class Z, std::integral N>
    requires((complex_number_over<Z, double> || complex_number_over<Z, float>) && !std::same_as<N, bool>)
constexpr Z pow(Z const& z, N n) {
    using K = complex_parts_t<Z>;
    floating_point_arithmetic::detail::require_subnormals();
    bool inverse = false;
    if constexpr (std::is_signed_v<N>) {
        inverse = n < 0;
    }
    // |n| without overflow (n may be the least value of its type).
    std::uint64_t const m = inverse ? std::uint64_t{0} - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n);
    constexpr auto f = std::is_same_v<K, double> ? detail::complex_powers::binary64 : detail::complex_powers::binary32;
    auto const [re, im] = detail::complex_powers::integer_power(static_cast<double>(z.real()), static_cast<double>(z.imag()), inverse, m, f);
    if constexpr (std::is_same_v<K, float>) {
        return Z(elementary_functions::detail::to_float(re), elementary_functions::detail::to_float(im)); // exact (binary32 values)
    } else {
        return Z(re, im);
    }
}

// z^w and z^x for a real exponent, asked for with lever::approximate (the bound: the top of this file);
// an integer exponent gives the correctly rounded power, as pow(z, n).
template <complex_number_over<double> Z>
constexpr Z pow(Z const& z, Z const& w, approximate_t) {
    floating_point_arithmetic::detail::require_subnormals();
    auto const [re, im] = detail::complex_powers::approximate_power(z.real(), z.imag(), w.real(), w.imag(), detail::complex_powers::binary64);
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z pow(Z const& z, double x, approximate_t) {
    floating_point_arithmetic::detail::require_subnormals();
    auto const [re, im] = detail::complex_powers::approximate_power(z.real(), z.imag(), x, 0.0, detail::complex_powers::binary64);
    return {re, im};
}
// Over float: computed over double, each part rounded once (an integer exponent decided in binary32).
template <complex_number_over<float> Z>
constexpr Z pow(Z const& z, Z const& w, approximate_t) {
    floating_point_arithmetic::detail::require_subnormals();
    auto const [re, im] = detail::complex_powers::approximate_power(z.real(), z.imag(), w.real(), w.imag(), detail::complex_powers::binary32);
    return Z(elementary_functions::detail::to_float(re), elementary_functions::detail::to_float(im));
}
template <complex_number_over<float> Z>
constexpr Z pow(Z const& z, float x, approximate_t) {
    floating_point_arithmetic::detail::require_subnormals();
    auto const [re, im] = detail::complex_powers::approximate_power(z.real(), z.imag(), x, 0.0, detail::complex_powers::binary32);
    return Z(elementary_functions::detail::to_float(re), elementary_functions::detail::to_float(im));
}

// Without lever::approximate the reference is asked for: refused (design/decisions.md S27); the
// integer exponents have it, as pow(z, n).
template <class Z, class complex_powers_with_a_real_or_complex_exponent_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z pow(Z const&, Z const&) = delete;
template <class Z, class complex_powers_with_a_real_or_complex_exponent_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z pow(Z const&, complex_parts_t<Z>) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
