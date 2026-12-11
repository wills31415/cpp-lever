// Integer powers of complex numbers over double, correctly rounded (design/decisions.md S55):
//
//     lever::complex<double> const z{2.0, 3.0};
//     lever::pow(z, 2);                    // −5 + 12i exactly
//     lever::pow(lever::complex<double>{0.0, 1.0}, 2);   // i² = −1 + 0i
//     lever::pow(z, -3);                   // each part the correct rounding of the part of z⁻³
//
// z^n for a machine integer n: each part is the exact part of z^n rounded to nearest, ties to even
// (subnormals and overflow included) — the reference, so the call needs no lever::approximate. The
// same bits on every compiler, platform and option set, in constant evaluation too (charter R3).
//
// Method (Ziv): z^|n| by repeated squaring in double-double complex arithmetic, each product within
// 2^−99 of the modulus, the parts rounded when the bound decides them; otherwise the same powering on
// z = (X + iY) 2^e with X, Y integers of P bits (bigint), truncated, P doubling until decided — exact
// as long as no truncation drops a bit, so exact values and midpoints are decided too. A negative n:
// 1/z^|n| = conj(z^|n|)/|z^|n||², the quotient by integer division. A part is never zero unless z lies
// on an axis or a diagonal (z^n real makes z/z̄ a root of unity of ℚ(i)): those are the power of a
// real, placed, whose zero part takes the sign of its limit from the side the zero names (the first
// order term: (a ± 0i)^n = a^n ± i n a^(n−1) 0); on a diagonal, +0.
//
// Exceptional values: z^0 = 1 + 0i for every z; 0^n = 0 for n > 0 and +∞ + 0i (the complex
// infinity) for n < 0; an infinite part on an axis or a diagonal, as the finite ones (|∞|^n = ∞ for
// n > 0, 0 for n < 0: (∞ + 0i)² = ∞ + 0i); elsewhere, and for a NaN part, the textbook products of
// IEEE arithmetic.
//
// For every type of the protocol of complex numbers over double (<lever/core/complex_number.hpp>:
// lever::complex<double> declares it), without including it: part of <lever/elementary.hpp>.
#pragma once

#include <lever/bigint/natural.hpp>
#include <lever/core/complex_number.hpp>
#include <lever/elementary/detail/primitives.hpp>
#include <lever/fpa/environment.hpp>
#include <lever/fpa/representation.hpp>

#include <bit>
#include <concepts>
#include <cstdint>
#include <limits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

namespace detail::complex_powers {

using bigint::natural;
using elementary::detail::double_double;
using elementary::detail::fast_two_sum;
using elementary::detail::two_product;
using elementary::detail::two_sum;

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

// ±m · 2^e rounded to nearest, ties to even, in double: subnormals, ±0 below half the least one,
// ±∞ from the overflow threshold on.
constexpr double round_dyadic(bool negative, natural const& m, std::int64_t e) {
    double const sign = negative ? -1.0 : 1.0;
    if (m.is_zero()) {
        return sign * 0.0;
    }
    auto const length = static_cast<std::int64_t>(m.bit_length());
    std::int64_t const top = length - 1 + e; // m 2^e in [2^top, 2^(top + 1))
    if (top >= 1024) {
        return sign * infinity;
    }
    std::int64_t const kept = top >= -1022 ? 53 : top + 1075; // the significant bits of the result
    if (kept < 0) {
        return sign * 0.0; // below 2^−1075
    }
    std::int64_t const shift = length - kept;
    if (shift <= 0) {
        return sign * scaled(static_cast<double>(m.words()[0]), e); // exact: at most 53 bits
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
    if (static_cast<std::int64_t>(std::bit_width(q)) - 1 + k >= 1024) {
        return sign * infinity; // the rounding carried to 2^1024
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
constexpr bool decide_part(big_value const& v, signed_natural const& part, std::int64_t extra, double& out) {
    std::int64_t const e = saturated(v.e + extra);
    if (v.exact) {
        out = round_dyadic(part.negative, part.m, e);
        return true;
    }
    // The error of a part is at most error · |exact| ≤ error (|X| + |Y|)(1 + error) < 2^(width + 1 + r)
    // units, error ≤ 2^r.
    int r = fpa::detail::exponent_of(v.error) + 1;
    std::int64_t const units = static_cast<std::int64_t>(width(v)) + 2 + r;
    natural const epsilon = units <= 0 ? natural(1) : natural(1) << static_cast<std::size_t>(units);
    signed_natural const low = sum(part, signed_natural{true, epsilon});
    signed_natural const high = sum(part, signed_natural{false, epsilon});
    double const l = round_dyadic(low.negative, low.m, e), h = round_dyadic(high.negative, high.m, e);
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
                          bool want_y, double& re, double& im) noexcept {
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
        double_double const x = elementary::detail::divide({result.xh, result.xl}, d);
        double_double const y = elementary::detail::divide({-result.yh, -result.yl}, d);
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
        if (!(h + (l - epsilon) == h && h + (l + epsilon) == h)) {
            return false;
        }
        out = scaled(h, e);
        return true;
    };
    return (!want_x || decide(result.xh, result.xl, re)) && (!want_y || decide(result.yh, result.yl, im));
}

// The parts of z^±m · 2^extra (those asked for), correctly rounded: the fast phase, then Ziv's loop.
constexpr void power_parts(double a, double b, std::uint64_t m, bool inverse, std::int64_t extra, bool want_x, bool want_y,
                           double& re, double& im) {
    if (fast_power(a, b, m, inverse, extra, want_x, want_y, re, im)) {
        return;
    }
    // A part that is not exact is never a midpoint nor zero here (the axes and diagonals are placed by
    // the caller), so the loop ends; exact values are decided once P holds them.
    for (std::size_t precision = 160;; precision *= 2) {
        big_value const v = power(a, b, m, inverse, precision);
        if ((!want_x || decide_part(v, v.x, extra, re)) && (!want_y || decide_part(v, v.y, extra, im))) {
            return;
        }
    }
}

// |c|^±m · 2^extra, correctly rounded (c ≠ 0 finite).
constexpr double real_power(double c, std::uint64_t m, bool inverse, std::int64_t extra) {
    double re = 0, im = 0;
    power_parts(absolute(c), 0.0, m, inverse, extra, true, false, re, im);
    return re;
}

// |c|^±m · 2^extra for c ≠ 0, ∞ included (∞ and 0).
constexpr double magnitude_power(double c, std::uint64_t m, bool inverse, std::int64_t extra) {
    if (!fpa::detail::is_finite(c)) {
        return inverse ? 0.0 : infinity;
    }
    return real_power(c, m, inverse, extra);
}

// The textbook powering of IEEE arithmetic: NaN parts, and infinite parts off the axes and diagonals.
struct textbook_parts {
    double re, im;
};

constexpr textbook_parts textbook(double a, double b, std::uint64_t m, bool inverse) noexcept {
    double xr = 1.0, xi = 0.0, br = a, bi = b;
    for (std::uint64_t k = m; k != 0; k >>= 1) {
        if ((k & 1u) != 0) {
            double const t = xr * br - xi * bi;
            xi = xr * bi + xi * br;
            xr = t;
        }
        if (k > 1) {
            double const t = br * br - bi * bi;
            bi = 2 * br * bi;
            br = t;
        }
    }
    if (inverse) {
        double const d = xr * xr + xi * xi;
        return {xr / d, -xi / d};
    }
    return {xr, xi};
}

// −1 when odd(k) and negative, else 1: the sign of c^k.
constexpr double sign_of_power(bool negative, std::uint64_t k) noexcept { return negative && (k & 1u) != 0 ? -1.0 : 1.0; }

struct units {
    double re, im;
};

// i^k, k in [0, 3].
constexpr units unit_power(std::uint64_t k) noexcept {
    constexpr units table[] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    return table[k & 3u];
}

} // namespace detail::complex_powers

// z^n, each part correctly rounded (the guarantee and the exceptional values: the top of this file).
template <complex_number_over<double> Z, std::integral N>
    requires(!std::same_as<N, bool>)
constexpr Z pow(Z const& z, N n) {
    using namespace detail::complex_powers;
    fpa::detail::require_subnormals();
    double const a = z.real(), b = z.imag();
    if (n == 0) {
        return {1.0, 0.0};
    }
    bool inverse = false;
    if constexpr (std::is_signed_v<N>) {
        inverse = n < 0;
    }
    // |n| without overflow (n may be the least value of its type).
    std::uint64_t const m = inverse ? std::uint64_t{0} - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n);
    if (fpa::detail::is_nan(a) || fpa::detail::is_nan(b)) {
        auto const [re, im] = textbook(a, b, m, inverse);
        return {re, im};
    }
    bool const zero_a = fpa::detail::is_zero(a), zero_b = fpa::detail::is_zero(b);
    if (zero_a && zero_b) {
        if (inverse) {
            return {infinity, 0.0};
        }
        auto const [re, im] = textbook(a, b, m, false);
        return {re, im};
    }
    double const n_sign = inverse ? -1.0 : 1.0;
    std::uint64_t const m_minus_one_parity = inverse ? (m + 1) & 1u : (m - 1) & 1u; // the parity of n − 1
    if (zero_b) { // a^n ± i n a^(n−1) 0
        double const re = sign_of_power(a < 0, m) * magnitude_power(a, m, inverse, 0);
        double const im_sign = n_sign * (a < 0 && m_minus_one_parity != 0 ? -1.0 : 1.0) * (fpa::detail::sign_bit(b) ? -1.0 : 1.0);
        return {re, im_sign * 0.0};
    }
    if (zero_a) { // (ib)^n = b^n i^n, the zero part from n (ib)^(n−1) (±0)
        std::uint64_t const k = inverse ? (4 - m % 4) % 4 : m % 4;
        double const magnitude = sign_of_power(b < 0, m) * magnitude_power(b, m, inverse, 0);
        units const u = unit_power(k), previous = unit_power((k + 3) % 4);
        double const zero_sign = n_sign * (b < 0 && m_minus_one_parity != 0 ? -1.0 : 1.0) * (previous.re + previous.im) *
                                 (fpa::detail::sign_bit(a) ? -1.0 : 1.0);
        return u.re != 0 ? Z{u.re * magnitude, zero_sign * 0.0} : Z{zero_sign * 0.0, u.im * magnitude};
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
        double const magnitude = sign_of_power(a < 0, m) * magnitude_power(a, m, inverse, extra);
        if (inverse) {
            u.im = -u.im; // conj
        }
        return {u.re * magnitude + 0.0, u.im * magnitude + 0.0}; // the zero parts +0
    }
    if (!fpa::detail::is_finite(a) || !fpa::detail::is_finite(b)) {
        auto const [re, im] = textbook(a, b, m, inverse);
        return {re, im};
    }
    double re = 0, im = 0;
    power_parts(a, b, m, inverse, 0, true, true, re, im);
    return {re, im};
}

} // namespace lever

LEVER_FPA_PROTECTED_END
