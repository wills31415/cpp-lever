// Extended arithmetic of the incomplete gamma and beta functions and of the Bessel function I_ν:
// double-double values with a separate exponent (no overflow, no subnormal in the intermediate
// results, one rounding at the end, subnormal results included), double-double products and sums,
// exp and expm1 of a double-double argument, log and log1p in double-double. No public guarantee of
// its own (design/decisions.md S18).
//
// Writing rule (as in the elementary functions): contraction into a fused multiply-add is forbidden
// in the protected region (charter §4.1); where the code generator may still fuse
// (-ffp-contract=fast), the error bounds hold with or without the fusion (no product here is a
// rounding trick: the exact products are those of two_product, whose own products are unfused), and
// every product is scaled so that the exact product is exact (factors below 2^995, products far
// from the subnormals).
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail::extended {
namespace fpa = floating_point_arithmetic;

namespace sd = lever::special_functions::detail;
using sd::double_double;

constexpr double magnitude(double x) noexcept {
    return x < 0 ? -x : x;
}

// Finite? (On the bits: x − x would produce a NaN, which is no constant expression for Clang.)
constexpr bool is_finite(double x) noexcept {
    return fpa::detail::is_finite(x);
}

// The exponent e of x ≠ 0 finite, 2^e ≤ |x| < 2^(e+1) (subnormals included).
constexpr int exponent_of(double x) noexcept {
    return fpa::detail::exponent_of(x);
}

// x · 2^n, n any integer, in several steps when n leaves [−1022, 1023]: the steps up are exact until
// an overflow (then ±∞), the steps down stay normal while the result is not tiny, so that only the
// last one rounds, if the result is subnormal.
constexpr double scale(double x, int n) noexcept {
    while (n > 1023) {
        x = fpa::detail::unfused_mul(x, sd::power_of_two(1023));
        n -= 1023;
    }
    while (n < -1022) {
        x = fpa::detail::unfused_mul(x, sd::power_of_two(-1022));
        n += 1022;
    }
    return fpa::detail::unfused_mul(x, sd::power_of_two(n));
}

// log(1 + r) − r for |r| < 2^−10: Taylor up to r⁷ (the rest below 2^−80 relatively to r).
constexpr double log1p_minus_identity(double r) noexcept {
    double const rr = r * r;
    double const p01 = -0x1p-1 + r * 0x1.5555555555555p-2;
    double const p23 = -0x1p-2 + r * 0x1.999999999999ap-3;
    double const p45 = -0x1.5555555555555p-3 + r * 0x1.2492492492492p-3;
    return rr * ((p01 + rr * p23) + rr * rr * p45);
}

// a · b exactly (product and error), |a · b| in [2^−900, 2^900]: the factors are rebalanced (exactly)
// so that Dekker's product is exact.
constexpr double_double balanced_product(double a, double b) noexcept {
    int const shift = (exponent_of(magnitude(a)) - exponent_of(magnitude(b))) / 2;
    return sd::two_product(scale(a, -shift), scale(b, shift));
}

// a · b in double-double, a, b > 0 finite: exact when |a b| is in [2^−900, 2^900]; rounded otherwise
// (a tiny or huge product, without its error).
constexpr double_double product(double a, double b) noexcept {
    double const approx = magnitude(a * b);
    if (approx >= 0x1p-900 && approx <= 0x1p900) {
        return balanced_product(a, b);
    }
    return {a * b, 0.0};
}

// Product and sum in double-double (the leading product exact within [2^−900, 2^900]).
constexpr double_double mul(double_double a, double_double b) noexcept {
    bool const negative = (a.hi < 0) != (b.hi < 0);
    auto const [p, p_error] = product(magnitude(a.hi), magnitude(b.hi));
    double const ph = negative ? -p : p, pe = negative ? -p_error : p_error;
    return sd::fast_two_sum(ph, pe + (a.hi * b.lo + a.lo * b.hi));
}

constexpr double_double sum(double_double a, double_double b) noexcept {
    auto const [s, s_error] = sd::two_sum(a.hi, b.hi);
    return sd::fast_two_sum(s, s_error + (a.lo + b.lo));
}

constexpr double_double negated(double_double a) noexcept {
    return {-a.hi, -a.lo};
}

// 1/n in double-double, n > 0 an exact integer.
constexpr double_double reciprocal(double n) noexcept {
    double const q = 1.0 / n;
    auto const [p, p_error] = sd::two_product(q, n);
    return {q, ((1.0 - p) - p_error) / n};
}

// a/b in double-double, b ≠ 0.
constexpr double_double divide(double_double a, double_double b) noexcept {
    double const q = a.hi / b.hi;
    auto const [p, p_error] = sd::two_product(q, b.hi);
    return sd::fast_two_sum(q, ((((a.hi - p) - p_error) + a.lo) - q * b.lo) / b.hi);
}

// ⌊x⌋, 0 ≤ x < 2^63.
constexpr double floor_nonnegative(double x) noexcept {
    return static_cast<double>(static_cast<std::uint64_t>(x));
}

// log x in double-double, x > 0 finite (subnormals included), within 2^−72 relatively near 1.
constexpr double_double log_precise(double x) noexcept {
    return sd::log_double_double(x);
}

// ---- Double-double with a separate exponent ----------------------------------------------------------
//
// (hi + lo) · 2^e, hi in [1, 2) (or hi = 0 for zero): neither overflow nor subnormal in the
// intermediate results; one rounding at the end (rounded), subnormal results included.

struct scaled {
    double hi, lo;
    int e;
};

inline constexpr scaled scaled_zero{0.0, 0.0, 0};

// hi > 0, or hi = 0 for zero (a sum or a product that underflowed: scaled_zero).
constexpr scaled normalized(double hi, double lo, int e = 0) noexcept {
    if (hi == 0) {
        return scaled_zero;
    }
    int const eh = exponent_of(hi);
    return {scale(hi, -eh), scale(lo, -eh), e + eh};
}

constexpr scaled multiply(scaled const& a, scaled const& b) noexcept {
    auto const [p, p_error] = sd::two_product(a.hi, b.hi); // in [1, 4): exact
    auto const [hi, lo] = sd::fast_two_sum(p, p_error + (a.hi * b.lo + a.lo * b.hi));
    return normalized(hi, lo, a.e + b.e);
}

// a / d, d > 0 finite.
constexpr scaled operator/(scaled const& a, double d) noexcept {
    int const ed = exponent_of(d);
    double const m = scale(d, -ed); // in [1, 2)
    double const q = a.hi / m;
    auto const [p, p_error] = sd::two_product(q, m);
    auto const [hi, lo] = sd::fast_two_sum(q, (((a.hi - p) - p_error) + a.lo) / m);
    return normalized(hi, lo, a.e - ed);
}

// a / b.
constexpr scaled quotient(scaled const& a, scaled const& b) noexcept {
    double const q = a.hi / b.hi; // in (1/2, 2)
    auto const [p, p_error] = sd::two_product(q, b.hi);
    auto const [hi, lo] = sd::fast_two_sum(q, ((((a.hi - p) - p_error) + a.lo) - q * b.lo) / b.hi);
    return normalized(hi, lo, a.e - b.e);
}

constexpr scaled operator*(scaled const& a, scaled const& b) noexcept {
    return multiply(a, b);
}

constexpr scaled operator/(scaled const& a, scaled const& b) noexcept {
    return quotient(a, b);
}

// √a, a > 0.
constexpr scaled sqrt(scaled a) noexcept {
    if (a.e % 2 != 0) { // an even exponent
        a.hi = a.hi * 2.0;
        a.lo = a.lo * 2.0;
        --a.e;
    }
    double const s = sd::sqrt_of(a.hi);
    auto const [p, p_error] = sd::two_product(s, s);
    auto const [hi, lo] = sd::fast_two_sum(s, (((a.hi - p) - p_error) + a.lo) / (s + s));
    return normalized(hi, lo, a.e / 2);
}

// log a in double-double, a > 0.
constexpr double_double log(scaled const& a) noexcept {
    auto const [l_hi, l_lo] = log_precise(a.hi);
    double const ed = static_cast<double>(a.e);
    auto const [m, m_error] = sd::two_product(ed, elementary_functions::detail::ln2_hi);
    auto const [s, s_error] = sd::two_sum(m, l_hi);
    return sd::fast_two_sum(s, (s_error + m_error) + ((l_lo + a.lo / a.hi) + ed * elementary_functions::detail::ln2_lo));
}

// To nearest: one rounding, subnormal results included.
constexpr double rounded(scaled const& a) noexcept {
    if (a.hi == 0) {
        return 0.0;
    }
    if (a.e > 1023) {
        return sd::infinity;
    }
    if (a.e < -1076) { // below 2^−1075: to 0
        return 0.0;
    }
    return sd::scale_exp(a.hi, a.lo, a.e);
}

// As an ordinary double-double (exact while the value is normal).
constexpr double_double unscaled(scaled const& a) noexcept {
    return {scale(a.hi, a.e), scale(a.lo, a.e)};
}

// A double-double v ≥ 0 with its exponent apart (zero: scaled_zero).
constexpr scaled to_scaled(double_double v) noexcept {
    return v.hi > 0 ? normalized(v.hi, v.lo) : scaled_zero;
}

// ---- Functions of a double-double argument --------------------------------------------------------

// e^x, x = x_hi + x_lo in [−1500, 1400], within 2^−70 relatively, with its exponent apart. Below
// −1400 (outside Cody and Waite's reduction), e^x = 2^−1024 e^(x + 1024 ln 2). The reduction of exp
// (x = k ln2/128 + r), then e^r = 1 + r_hi + q, q = t + r t + r²/2 + … + r⁷/5040 (t = r_lo + x_lo,
// rest below 2^−80), and T (1 + r_hi + q) with T r_hi exact: the kernel of exp_double_double (2^−60)
// would not stay below 0.501 ulp after the products that follow.
constexpr scaled exp_scaled(double x_hi, double x_lo) noexcept {
    int extra = 0;
    if (x_hi < -1400) {
        auto const [s, s_error] = sd::two_sum(x_hi, elementary_functions::detail::ln2_hi * 1024.0);
        auto const [hi, lo] = sd::fast_two_sum(s, (s_error + x_lo) + elementary_functions::detail::ln2_lo * 1024.0);
        x_hi = hi;
        x_lo = lo;
        extra = -1024;
    }
    auto const [k, r, r_lo] = sd::reduce_exp(x_hi);
    double const t = r_lo + x_lo;
    double const r2 = r * r;
    double const q = (t + r * t) + r2 * (0.5 + r * (0x1.5555555555555p-3 + r * (0x1.5555555555555p-5 + r * (0x1.1111111111111p-7 + r * (0x1.6c16c16c16c17p-10 + r * 0x1.a01a01a01a01ap-13)))));
    int const j = sd::exp_index(k);
    double const t_hi = sd::exp_table[j][0], t_lo = sd::exp_table[j][1];
    auto const [m, m_error] = sd::two_product(t_hi, r);
    auto const [s, s_error] = sd::fast_two_sum(t_hi, m); // |T| > |T r|
    double const tail = s_error + (m_error + ((t_lo + t_hi * q) + t_lo * r));
    auto const [hi, lo] = sd::fast_two_sum(s, tail); // tail ≈ T r²/2: renormalized
    return normalized(hi, lo, sd::exp_exponent(k) + extra);
}

// e^x − 1, x = x_hi + x_lo in [−40, 1], in double-double: the method of expm1, the reduced argument
// kept in double-double.
constexpr double_double expm1_double_double(double x_hi, double x_lo) noexcept {
    if (magnitude(x_hi) < 0x1p-54) { // e^x − 1 = x + x²/2 + …
        if (magnitude(x_hi) < 0x1p-500) { // x² below 2^−1000: no effect
            return sd::fast_two_sum(x_hi, x_lo);
        }
        return sd::fast_two_sum(x_hi, x_lo + x_hi * x_hi * 0.5);
    }
    auto const [k, a_hi, a_lo] = sd::reduce_exp(x_hi);
    auto const [r_hi, r_lo] = sd::two_sum(a_hi, a_lo + x_lo);
    int const j = sd::exp_index(k);
    int const e = sd::exp_exponent(k);
    double const t_hi = sd::exp_table[j][0];
    double const t_lo = sd::exp_table[j][1];
    double const r = r_hi;
    double const rr = r * r;
    double const a = 0x1p-1 + r * 0x1.5555555555555p-3;
    double const b = 0x1.5555555555555p-5 + r * 0x1.1111111111111p-7;
    double const c = 0x1.6c16c16c16c17p-10 + r * 0x1.a01a01a01a01ap-13;
    double const p_lo = r_lo + rr * ((a + rr * b) + rr * rr * c);
    double const factor = sd::power_of_two(e);
    auto const [s, s_error] = sd::two_sum(factor * t_hi, -1.0);
    auto const [m, m_error] = sd::two_product(t_hi, r_hi);
    auto const [s2, s2_error] = sd::two_sum(s, factor * m);
    double const rest = factor * ((m_error + t_hi * p_lo) + t_lo * (1.0 + (r_hi + p_lo)));
    return sd::fast_two_sum(s2, (s2_error + s_error) + rest);
}

// log(1 + r) in double-double, r = r_hi + r_lo ≥ 0, within 2^−69 relatively.
constexpr double_double log1p_positive(double r_hi, double r_lo) noexcept {
    if (r_hi == 0) {
        return {0.0, 0.0};
    }
    if (r_hi < 0x1p-10) {
        return sd::fast_two_sum(r_hi, log1p_minus_identity(r_hi) + r_lo / (1.0 + r_hi));
    }
    auto const [u, u_error] = sd::two_sum(1.0, r_hi);
    auto const [hi, lo] = log_precise(u);
    return sd::fast_two_sum(hi, lo + (u_error + r_lo) / u);
}

// log(1 + x) in double-double, x in (−1, 0], within 2^−69 relatively.
constexpr double_double log1p_negative(double x) noexcept {
    if (x == 0) {
        return {0.0, 0.0};
    }
    if (x > -0x1p-10) {
        return sd::fast_two_sum(x, log1p_minus_identity(x));
    }
    auto const [u, u_error] = sd::two_sum(1.0, x);
    auto const [hi, lo] = log_precise(u);
    return sd::fast_two_sum(hi, lo + u_error / u);
}

} // namespace lever::special_functions::detail::extended

LEVER_FPA_PROTECTED_END
