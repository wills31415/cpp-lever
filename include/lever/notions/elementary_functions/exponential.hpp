// Exponentials, logarithms and powers, correctly rounded (design/decisions.md S13):
//
//   lever::exp(x)    e^x               lever::log(x)     ln x
//   lever::exp2(x)   2^x               lever::log2(x)    log₂ x
//   lever::expm1(x)  e^x − 1           lever::log10(x)   log₁₀ x
//   lever::pow(x, y) x^y               lever::log1p(x)   ln(1 + x)
//
// For float and double (binary32 and binary64), each returns f(x) rounded to nearest, ties to even:
// the correct rounding of IEEE 754-2019 §9.2, unique, hence the same bits on every compiler,
// platform and option set (charter R3), in constant evaluation too. Other argument types are refused
// (no overload: an integer is ambiguous, long double has no correctly rounded version here).
// Exceptional values follow IEEE 754 §9.2.1 and Annex F of the C standard, and a NaN argument gives
// a NaN (never a number):
//   exp(+∞) = +∞, exp(−∞) = +0, exp(±0) = 1; overflow gives +∞, underflow rounds through the
//   subnormals to +0; exp2 likewise; expm1(±0) = ±0, expm1(−∞) = −1;
//   log(±0) = −∞, log(x < 0) = NaN (−∞ included), log(1) = +0, log(+∞) = +∞; log2 and log10
//   likewise; log1p(±0) = ±0, log1p(−1) = −∞, log1p(x < −1) = NaN;
//   pow: the cases of Annex F (pow(x, ±0) = 1 and pow(+1, y) = 1 even for a NaN, signed zeros and
//   infinities by the parity of y; a negative base gives NaN for a non-integer y).
// Exact cases are exact: exp2(n) = 2^n, log2(2^n) = n, log10(10^n) = n (n ≤ 22 in double), and every
// pow(x, y) that is a floating-point number, or a midpoint of two (ties to even).
// Cost: a fast phase in double-double (tens of nanoseconds), decided by Ziv's rounding test except
// about once in a thousand calls, when the accurate phase in fixed point decides (microseconds).
// Wide contracts, noexcept; like every exact function, they refuse to run in an environment that
// flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point exception flags are not
// part of the guarantee.
#pragma once

#include <lever/notions/elementary_functions/detail/accurate.hpp>
#include <lever/notions/elementary_functions/detail/exponential_tables.hpp>
#include <lever/notions/elementary_functions/detail/primitives.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>

#include <bit>
#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary_functions::detail {
namespace fpa = floating_point_arithmetic;

// ---- Kernels of the exponential --------------------------------------------------------------------
//
// x = k ln2/N + r, |r| ≤ ln2/(2N), N = 128, k = N e + j: exp(x) = 2^e · 2^(j/N) · exp(r). 2^(j/N)
// comes from a table in double-double (T_hi + T_lo). Cody and Waite's reduction: k ln2/N is exact
// (ln2/N on 35 bits, |k| < 2^18), and so is x − k ln2_hi (Sterbenz's lemma); r is returned in
// double-double (r_hi + r_lo).

struct exp_reduction {
    std::int64_t k;
    double r_hi, r_lo;
};

constexpr exp_reduction reduce_exp(double x) noexcept {
    double const z = x * exp_inv_ln2_n; // k within one unit: no effect
    auto const k = static_cast<std::int64_t>(z < 0 ? z - 0.5 : z + 0.5);
    double const kd = static_cast<double>(k);
    double const a = x - kd * exp_ln2_n_hi;                       // exact, fused or not
    double const b = fpa::detail::unfused_mul(kd, exp_ln2_n_lo); // the pair (r_hi, r_lo) below needs it
    double const r_hi = a - b;
    return {k, r_hi, (a - r_hi) - b}; // fast two-sum: |a| ≥ |b|
}

constexpr int exp_index(std::int64_t k) noexcept {
    return static_cast<int>(k & ((std::int64_t{1} << exp_table_bits) - 1));
}

constexpr int exp_exponent(std::int64_t k) noexcept {
    return static_cast<int>(k >> exp_table_bits); // floor division
}

// The fast phase of Ziv's method: the value in double-double (h, l), within a relative error
// ε ≤ 2^−64 (the bounds below, with a margin of 4); when h + (l ± ε|h|) both round to h, that is the
// correct rounding (about one call in a thousand fails). Otherwise, and for subnormal results, the
// accurate phase decides.
inline constexpr double fast_path_error = 0x1p-64;

// 2^e 2^(j/N) exp(r_hi + r_lo), k = N e + j, |r| ≤ ln2/(2N) ≈ 2^−8.5, in double-double: true, and
// (h, l) up to the factor 2^e, when e is in [−1021, 1024] (a normal result). Relative errors: Taylor
// of degree 6 (rest r⁷/5040 < 2^−71), Horner and r² (< 2^−68), the cross term r_hi r_lo omitted
// (< 2^−70), low sums (< 2^−67), table (2^−106), reduction (< 2^−78): below 2^−66 in all.
// two_product(T_hi, r_hi): exact except for a tiny r (|r| < 2^−970), where its error is negligible
// beside the result (≈ 1).
constexpr bool exp_double_double(std::int64_t k, double r_hi, double r_lo, double& h, double& l) noexcept {
    int const e = exp_exponent(k);
    if (e < -1021 || e > 1024) {
        return false;
    }
    double const r = r_hi;
    double const r2 = r * r;
    double const c = 0x1p-1 + r * (0x1.5555555555555p-3 + r * (0x1.5555555555555p-5 + r * (0x1.1111111111111p-7 + r * 0x1.6c16c16c16c17p-10)));
    double const s = r_lo + r2 * c; // exp(r) − 1 = r_hi + s
    int const j = exp_index(k);
    double const t_hi = exp_table[j][0], t_lo = exp_table[j][1];
    auto const [m, m_error] = two_product(t_hi, r_hi);
    auto const [h1, e1] = two_sum(t_hi, m);
    double const lo = ((t_lo + t_hi * s) + (e1 + m_error)) + t_lo * (r_hi + s);
    auto const [hh, ll] = fast_two_sum(h1, lo);
    h = hh;
    l = ll;
    return true;
}

// h 2^e, e in [−1021, 1024]: exact (h in [0.99, 2)).
constexpr double scale_normal(double h, int e) noexcept {
    return e > 1023 ? h * power_of_two(1023) * 2.0 : h * power_of_two(e);
}

// s ← c + y s in double-double (c = c_hi + c_lo), |y s| < |c|: error ≈ 2^−104 |s|.
constexpr void horner_step(double y, double c_hi, double c_lo, double& s_hi, double& s_lo) noexcept {
    auto const [p, p_error] = two_product(y, s_hi);
    double const p_lo = p_error + y * s_lo;
    auto const [u, u_error] = fast_two_sum(c_hi, p);
    auto const [v, v_lo] = fast_two_sum(u, u_error + (c_lo + p_lo));
    s_hi = v;
    s_lo = v_lo;
}

// 1/n! in double-double (hi + lo within 2^−106 relatively), n = 0 … 15: the coefficients of the series
// of expm1, sinh and cosh.
inline constexpr double factorial_inverses[16][2] = {
    {0x1.0000000000000p+0, 0.0},
    {0x1.0000000000000p+0, 0.0},
    {0x1.0000000000000p-1, 0.0},
    {0x1.5555555555555p-3, 0x1.5555555555555p-57},
    {0x1.5555555555555p-5, 0x1.5555555555555p-59},
    {0x1.1111111111111p-7, 0x1.1111111111111p-63},
    {0x1.6c16c16c16c17p-10, -0x1.f49f49f49f49fp-65},
    {0x1.a01a01a01a01ap-13, 0x1.a01a01a01a01ap-73},
    {0x1.a01a01a01a01ap-16, 0x1.a01a01a01a01ap-76},
    {0x1.71de3a556c734p-19, -0x1.c154f8ddc6c00p-73},
    {0x1.27e4fb7789f5cp-22, 0x1.cbbc05b4fa99ap-76},
    {0x1.ae64567f544e4p-26, -0x1.c062e06d1f209p-80},
    {0x1.1eed8eff8d898p-29, -0x1.2aec959e14c06p-83},
    {0x1.6124613a86d09p-33, 0x1.f28e0cc748ebep-87},
    {0x1.93974a8c07c9dp-37, 0x1.05d6f8a2efd1fp-92},
    {0x1.ae7f3e733b81fp-41, 0x1.1d8656b0ee8cbp-97}};

// ---- exp, exp2, expm1 ----------------------------------------------------------------------------

constexpr double exp(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x > 0x1.62e42fefa39efp+9) { // > ln(DBL_MAX): +∞
        return infinity;
    }
    if (x < -746.0) { // exp(x) < 2^−1076: +0
        return 0.0;
    }
    auto const [k, r_hi, r_lo] = reduce_exp(x);
    double h = 0, l = 0;
    if (exp_double_double(k, r_hi, r_lo, h, l) && rounding_decided(h, l, fast_path_error)) {
        return scale_normal(h, exp_exponent(k));
    }
    return from_bits(accurate::exp<double>(x));
}

// 2^x: x = k/N + f exactly, r = f ln 2 in double-double (f ln2_lo: error < 2^−110).
constexpr double exp2(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x >= 1024.0) {
        return infinity;
    }
    if (x < -1080.0) {
        return 0.0;
    }
    constexpr double shift = 0x1.8p52;
    double const t = x * 128.0 + shift; // an exact product
    auto const k = static_cast<std::int64_t>(bits(t) - bits(shift)); // round(128 x)
    double const f = x - (t - shift) * 0x1p-7; // exact (Sterbenz)
    auto const [r_hi, r_error] = two_product(f, ln2_hi);
    auto const [rh, rl] = fast_two_sum(r_hi, r_error + f * ln2_lo);
    double h = 0, l = 0;
    if (exp_double_double(k, rh, rl, h, l) && rounding_decided(h, l, fast_path_error)) {
        return scale_normal(h, exp_exponent(k));
    }
    return from_bits(accurate::exp2<double>(x));
}

// e^x − 1. |x| < 2^−54: x (correctly rounded). |x| < 1/16: Taylor's series, the coefficients
// 1/(n+1)! in double-double (no division), the terms of relative weight below 2^−28 in double:
// ε ≤ 2^−79, 2^−76 used. Otherwise exp(x) − 1 from exp in double-double: the relative error is
// multiplied by e^x/|e^x − 1| ≤ 16.5, so ε ≤ 2^−61.9.
constexpr double expm1(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x > 0x1.62e42fefa39efp+9) {
        return infinity;
    }
    if (x < -38.0) {
        return -1.0; // −1 + e^x, e^x < 2^−54: rounds to −1
    }
    double const a = x < 0 ? -x : x;
    if (a < 0x1p-54) {
        return x; // ±0 included
    }
    double h = 0, l = 0;
    double epsilon = 0x1p-76;
    if (a < 0x1p-4) {
        // e^x − 1 = x g(x), g = Σ x^n/(n+1)!: the terms of relative weight above 2^−28 in double-
        // double (Horner), the others in double (error < 2^−80). |x| < 2^−8: n ≤ 2 in double-double,
        // 3 ≤ n ≤ 9 in double (rest < 2^−105); otherwise n ≤ 4, then 5 ≤ n ≤ 13 (rest < 2^−96).
        // Double-double steps < 2^−100: ε ≤ 2^−79, 2^−76 used.
        auto const& c = factorial_inverses; // the coefficient of x^n is c[n + 1]
        int const head = a < 0x1p-8 ? 3 : 5, last = a < 0x1p-8 ? 9 : 13;
        double t = c[last + 1][0];
        for (int n = last - 1; n >= head; --n) {
            t = c[n + 1][0] + x * t;
        }
        double s_hi = t, s_lo = 0.0;
        for (int n = head - 1; n >= 0; --n) {
            horner_step(x, c[n + 1][0], c[n + 1][1], s_hi, s_lo);
        }
        auto const [p, p_error] = two_product(x, s_hi); // |x| ≥ 2^−54: exact
        auto const [hh, ll] = fast_two_sum(p, p_error + x * s_lo);
        h = hh;
        l = ll;
    } else {
        auto const [k, r_hi, r_lo] = reduce_exp(x);
        double eh = 0, el = 0;
        int const e = exp_exponent(k);
        if (!exp_double_double(k, r_hi, r_lo, eh, el) || e > 1023) {
            return from_bits(accurate::expm1<double>(x));
        }
        double const scale = power_of_two(e);
        eh = eh * scale; // exact: a normal result
        el = el * scale;
        auto const [s, s_error] = two_sum(eh, -1.0);
        auto const [hh, ll] = fast_two_sum(s, s_error + el);
        h = hh;
        l = ll;
        epsilon = 0x1p-61;
    }
    if (rounding_decided(h, l, epsilon)) {
        return h;
    }
    return from_bits(accurate::expm1<double>(x));
}

// ---- Logarithms ----------------------------------------------------------------------------------
//
// x = 2^e z, z in [√2/2, √2), then z = c (1 + r), c = j/512: log(x) = e ln2 + log(c) + log1p(r),
// |r| < 2^−9.5.
// - A branchless reduction in integer arithmetic on the bits of x: z keeps the significand of x, e
//   is the exponent shifted so that z falls in [√2/2, √2). Near 1, e = 0: no cancellation between
//   e ln2 and log(z).
// - j = round(512 z) by the shift trick (2^52 · 1.5), without a conversion.
// - z − c is exact (Sterbenz). r is obtained in double-double without a division: r_hi = (z − c)
//   · (1/c), 1/c tabulated, then the residual z − c − r_hi·c, exact by Veltkamp's splitting (c has
//   only 10 bits), gives r_lo.
// - log(c) is tabulated in two parts, hi a multiple of 2^−42 like e ln2_hi: w = e ln2_hi + log(c)_hi
//   is exact. Then |w| ≥ |r| (or w = 0 when c = 1), hence an exact sum w + r_hi in three operations.
// - log1p(r) = r − r²/2 + r³ (…): −r²/2 exact (an exact product), the cross term −r_hi r_lo, the rest
//   by Taylor up to r⁸ (rest < 2^−88), and exact sums: about 2^−80 absolutely, 2^−72 relatively near 1.

// The exceptional cases: true, with the result, when x is not a finite real > 0; otherwise the bits
// of x in ix, scaled when x is subnormal. One test for every case: x ≤ 0 (the sign bit makes the
// bits very large), subnormal, +∞ or NaN.
constexpr bool log_special_case(double x, std::uint64_t& ix, double& result) noexcept {
    ix = bits(x);
    if (ix - 0x0010'0000'0000'0000u >= 0x7fe0'0000'0000'0000u) [[unlikely]] {
        if (is_nan(x)) {
            result = propagate(x);
        } else if (x == 0) {
            result = -infinity;
        } else if (x < 0) {
            result = quiet_nan;
        } else if (x == infinity) {
            result = x;
        } else {
            ix = bits(x * 0x1p52) - (std::uint64_t{52} << 52); // subnormal: x · 2^52
            return false;
        }
        return true;
    }
    return false;
}

constexpr double_double log_accurate(std::uint64_t ix) noexcept {
    constexpr std::uint64_t half_sqrt2 = 0x3fe6'a09e'667f'3bcdu; // the bits of √2/2
    std::uint64_t const offset = ix - half_sqrt2;
    auto const e = static_cast<int>(static_cast<std::int64_t>(offset) >> 52);
    double const z = from_bits(ix - (offset & (std::uint64_t{0xfff} << 52))); // in [√2/2, √2)

    constexpr double shift = 0x1.8p52; // ulp 1: t − shift = round(512 z)
    constexpr double scale = static_cast<double>(1 << log_table_bits);
    double const t = z * scale + shift; // an exact product
    auto const j = static_cast<int>(bits(t) - bits(shift)); // in [362, 724]
    double const c = (t - shift) * (1.0 / scale);           // exact
    double const d = z - c;                                 // exact

    auto const& entry = log_table[j - log_table_first];
    double const inverse_c = entry[2];
    double const r_hi = fpa::detail::unfused_mul(d, inverse_c); // split, then corrected below
    auto const [r1, r2] = fpa::detail::split(r_hi);
    double const r_lo = ((d - r1 * c) - r2 * c) * inverse_c;

    // log1p(r) = r − r²/2 + r³ [1/3 − r/4 + r²/5 − r³/6 + r⁴/7 − r⁵/8]
    double const r = r_hi;
    auto const [rr, rr_error] = two_product(r, r);
    double const r2v = r * r;
    double const c01 = 0x1.5555555555555p-2 + r * -0x1p-2;
    double const c23 = 0x1.999999999999ap-3 + r * -0x1.5555555555555p-3;
    double const c45 = 0x1.2492492492492p-3 + r * -0x1p-3;
    double const cubic = r * r2v * ((c01 + r2v * c23) + r2v * r2v * c45);

    double const ed = static_cast<double>(e);
    double const w = ed * log_ln2_hi + entry[0]; // exact
    double const s1 = w + r_hi;
    double const e1 = (w - s1) + r_hi; // exact: |w| ≥ |r_hi| or w = 0
    auto const [s2, e2] = two_sum(s1, -0.5 * rr); // −r²/2: exact
    double const small = (ed * log_ln2_lo + entry[1]) + (r_lo - 0.5 * rr_error);
    double const lo = ((e1 + e2) + small) + (cubic - r * r_lo);
    double const hi = s2 + lo;
    return {hi, (s2 - hi) + lo}; // fast two-sum
}

// The fast phase of the logarithms: log_accurate, about 2^−80 absolutely and 2^−72 relatively near 1
// by its analysis; the bound used is 16 times larger: 2^−66 relatively plus 2^−76 absolutely (near
// 1, the absolute term fails the test: the accurate phase decides).
constexpr bool log_decided(double h, double l, double absolute) noexcept {
    double const d = (h < 0 ? -h : h) * 0x1p-66 + absolute;
    return h + (l - d) == h && h + (l + d) == h;
}

// (h, l) · (c_hi + c_lo) in double-double.
constexpr double_double times(double h, double l, double c_hi, double c_lo) noexcept {
    auto const [p, p_error] = two_product(h, c_hi);
    return fast_two_sum(p, p_error + (h * c_lo + l * c_hi));
}

constexpr double log(double x) noexcept {
    std::uint64_t ix = 0;
    double special = 0;
    if (log_special_case(x, ix, special)) {
        return special;
    }
    if (x == 1.0) {
        return 0.0;
    }
    auto const [h, l] = log_accurate(ix);
    if (log_decided(h, l, 0x1p-76)) {
        return h;
    }
    return from_bits(accurate::log<double>(x));
}

constexpr double log2(double x) noexcept {
    std::uint64_t ix = 0;
    double special = 0;
    if (log_special_case(x, ix, special)) {
        return special;
    }
    if (x == 1.0) {
        return 0.0;
    }
    auto const [h0, l0] = log_accurate(ix);
    auto const [h, l] = times(h0, l0, inv_ln2_hi, inv_ln2_lo);
    if (log_decided(h, l, 0x1p-75)) {
        return h;
    }
    return from_bits(accurate::log2<double>(x));
}

constexpr double log10(double x) noexcept {
    std::uint64_t ix = 0;
    double special = 0;
    if (log_special_case(x, ix, special)) {
        return special;
    }
    if (x == 1.0) {
        return 0.0;
    }
    auto const [h0, l0] = log_accurate(ix);
    auto const [h, l] = times(h0, l0, inv_ln10_hi, inv_ln10_lo);
    if (log_decided(h, l, 0x1p-76)) {
        return h;
    }
    return from_bits(accurate::log10<double>(x));
}

// log(1 + x). Below 2^−8: Taylor's series, the coefficients 1/(k+1) in double-double, the orders ≥ 4
// in double (ε ≤ 2^−84, 2^−78 used). Beyond, 1 + x = u + u_error exactly (two_sum), then log(1 + x)
// = log(u) + log1p(u_error/u) ≈ log(u) + u_error/u, the term neglected below 2^−106 relatively.
constexpr double log1p(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x == 0) {
        return x; // keeps the sign of −0
    }
    if (x < -1.0) {
        return quiet_nan;
    }
    if (x == -1.0) {
        return -infinity;
    }
    if (x == infinity) {
        return x;
    }
    double const a = x < 0 ? -x : x;
    if (a < 0x1p-54) {
        return x; // x − x²/2 rounds to x
    }
    if (a < 0x1p-8) {
        // log(1 + x) = x Σ y^k/(k+1), y = −x: k ≤ 3 in double-double (Horner), 4 ≤ k ≤ 11 in double
        // (they weigh less than 2^−34: error < 2^−85; rest < 2^−100); ε ≤ 2^−84, 2^−78 used. Beyond
        // 2^−8, the general way decides (its absolute term 2^−76 weighs at most 2^−68 there).
        constexpr double c[][2] = {{0x1.0000000000000p+0, 0.0},
                                   {0x1.0000000000000p-1, 0.0},
                                   {0x1.5555555555555p-2, 0x1.5555555555555p-56},
                                   {0x1.0000000000000p-2, 0.0},
                                   {0x1.999999999999ap-3, -0x1.999999999999ap-57},
                                   {0x1.5555555555555p-3, 0x1.5555555555555p-57},
                                   {0x1.2492492492492p-3, 0x1.2492492492492p-57},
                                   {0x1.0000000000000p-3, 0.0},
                                   {0x1.c71c71c71c71cp-4, 0x1.c71c71c71c71cp-58},
                                   {0x1.999999999999ap-4, -0x1.999999999999ap-58},
                                   {0x1.745d1745d1746p-4, -0x1.745d1745d1746p-59},
                                   {0x1.5555555555555p-4, 0x1.5555555555555p-58}};
        double const y = -x;
        double t = c[11][0];
        for (int k = 10; k >= 4; --k) {
            t = c[k][0] + y * t;
        }
        double s_hi = t, s_lo = 0.0;
        for (int k = 3; k >= 0; --k) {
            horner_step(y, c[k][0], c[k][1], s_hi, s_lo);
        }
        auto const [p, p_error] = two_product(x, s_hi); // |x| ≥ 2^−54: exact
        auto const [h, l] = fast_two_sum(p, p_error + x * s_lo);
        if (rounding_decided(h, l, 0x1p-78)) {
            return h;
        }
        return from_bits(accurate::log1p<double>(x));
    }
    auto const [u, u_error] = two_sum(1.0, x); // u ≥ 0.5: normal
    auto const [h0, l0] = log_accurate(bits(u));
    auto const [h, l] = fast_two_sum(h0, l0 + u_error / u);
    if (log_decided(h, l, 0x1p-76)) {
        return h;
    }
    return from_bits(accurate::log1p<double>(x));
}

// ---- pow -----------------------------------------------------------------------------------------
//
// x^y = exp(y log x). A relative error ε on log x becomes an absolute error |y log x| ε, up to 709 ε,
// in the exponent: log x is computed in double-double within 2^−72 (log_accurate), y log x in
// double-double (an exact product), and exp takes a double-double argument.

// Is y an integer? Odd? (y finite.)
struct integer_class {
    bool integer, odd;
};

constexpr integer_class classify_integer(double y) noexcept {
    double const a = y < 0 ? -y : y;
    if (a >= 0x1p53) {
        return {true, false}; // all even
    }
    if (a >= 0x1p52) {
        return {true, (static_cast<std::int64_t>(a) & 1) != 0};
    }
    double const rounded = (a + 0x1p52) - 0x1p52; // the nearest integer
    bool const integer = rounded == a;
    return {integer, integer && (static_cast<std::int64_t>(a) & 1) != 0};
}

// The exceptional cases of pow (returned in result); otherwise |x| > 0 finite ≠ 1, y finite,
// 2^−64 ≤ |y| ≤ 2^64, and the sign of the result.
constexpr bool pow_special(double x, double y, double& result, bool& negative_result) noexcept {
    if (y == 0 || x == 1) {
        result = 1.0;
        return true;
    }
    if (is_nan(x) || is_nan(y)) {
        result = propagate(is_nan(x) ? x : y);
        return true;
    }
    bool const x_negative = (bits(x) >> 63) != 0;
    double const ax = x_negative ? -x : x;
    if (is_infinite(y)) {
        if (ax == 1) {
            result = 1.0; // pow(−1, ±∞)
        } else {
            result = (ax < 1) == (y > 0) ? 0.0 : infinity;
        }
        return true;
    }
    auto const [y_integer, y_odd] = classify_integer(y);
    negative_result = x_negative && y_odd;
    double const sign = negative_result ? -1.0 : 1.0;
    if (x == 0) {
        result = sign * (y < 0 ? infinity : 0.0);
        return true;
    }
    if (ax == infinity) {
        result = sign * (y < 0 ? 0.0 : infinity);
        return true;
    }
    if (x_negative && !y_integer) {
        result = quiet_nan;
        return true;
    }
    // Now |x| > 0 finite, y finite and nonzero.
    if (ax == 1) {
        result = sign; // pow(−1, an integer y)
        return true;
    }
    double const ay = y < 0 ? -y : y;
    if (ay < 0x1p-64) { // |y log x| < 2^−54: 1 + ε rounds to 1 (x > 0 here: y is no integer)
        result = 1.0;
        return true;
    }
    if (ay > 0x1p64) { // |y log x| > 2^11: 0 or ∞
        result = sign * ((ax > 1) == (y > 0) ? infinity : 0.0);
        return true;
    }
    return false;
}

// y log |x| in double-double (a_hi, a_lo), |x| > 0 finite.
constexpr double_double pow_exponent(double ax, double y) noexcept {
    std::uint64_t ix = bits(ax);
    if (ax < 0x1p-1022) {
        ix = bits(ax * 0x1p52) - (std::uint64_t{52} << 52); // subnormal
    }
    auto const [l_hi, l_lo] = log_accurate(ix);
    auto const [a_hi0, a_error] = two_product(y, l_hi); // |y| ≤ 2^64, |log x| ≤ 745: exact
    double const a_lo0 = a_error + y * l_lo;
    double const a_hi = a_hi0 + a_lo0;
    return {a_hi, (a_hi0 - a_hi) + a_lo0}; // fast two-sum
}

// The fast phase: a = y log x in double-double. The error of log_accurate: about 2^−72 |log x| +
// 2^−80 by its analysis, and at most 2^−72.1 relatively and 2^−80.7 absolutely as measured (300 000
// points: table boundaries, near 1, subnormals, with and without fma); the bound used is 8 times
// larger, 2^−69 |log x| + 2^−77, so 2^−69 |a| + 2^−77 |y| on a (the roundings of the product,
// < 2^−104 |a|, included); exp(a) in double-double (2^−64, the fast phase of exp), a_lo folded into the
// reduction: ε = 2^−64 + 2^−68 |a| + 2^−76 |y| (a margin of 2 more). When the rounding test fails:
// an exact midpoint (accurate::pow_midpoint, ties to even), otherwise the accurate phase.
constexpr double pow(double x, double y) noexcept {
    double special = 0;
    bool negative_result = false;
    if (pow_special(x, y, special, negative_result)) {
        return special;
    }
    double const sign = negative_result ? -1.0 : 1.0;
    double const ax = x < 0 ? -x : x;
    auto const [a_hi, a_lo] = pow_exponent(ax, y);
    if (a_hi > 710.0) {
        return sign * infinity;
    }
    if (a_hi < -746.0) {
        return sign * 0.0;
    }
    double const epsilon = (0x1p-64 + (a_hi < 0 ? -a_hi : a_hi) * 0x1p-68) + (y < 0 ? -y : y) * 0x1p-76;
    if (epsilon < 0x1p-54) {
        auto const [k, r_hi, r_lo] = reduce_exp(a_hi);
        auto const [rh, rl] = two_sum(r_hi, r_lo + a_lo);
        double h = 0, l = 0;
        if (exp_double_double(k, rh, rl, h, l) && rounding_decided(h, l, epsilon)) {
            return sign * scale_normal(h, exp_exponent(k));
        }
    }
    if (auto const d = accurate::pow_midpoint<double>(ax, y); d.decided) {
        return sign * from_bits(d.bits);
    }
    return sign * from_bits(accurate::pow<double>(ax, y));
}

// binary32: the correct rounding in binary64, then to binary32; when that binary64 is a midpoint of
// two binary32 numbers, it is the exact value (an exact midpoint: the conversion rounds it to even)
// or a rounded one: the accurate phase in binary32.
constexpr float pow(float x, float y) noexcept {
    double const d = pow(static_cast<double>(x), static_cast<double>(y));
    if (!float_midpoint(d)) {
        return to_float(d);
    }
    double const ax = x < 0 ? -static_cast<double>(x) : static_cast<double>(x);
    if (accurate::pow_midpoint<float>(ax, y).decided) {
        return to_float(d);
    }
    float const v = std::bit_cast<float>(accurate::pow<float>(ax, y));
    return d < 0 ? -v : v;
}

} // namespace lever::elementary_functions::detail

namespace lever {

// e^x, correctly rounded (the guarantee and the exceptional values: the top of this file).
constexpr double exp(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::exp(x);
}
constexpr float exp(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::exp(v); },
        [](double v) { return elementary_functions::detail::accurate::exp<float>(v); });
}

// 2^x, correctly rounded; exact for an integer x.
constexpr double exp2(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::exp2(x);
}
constexpr float exp2(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::exp2(v); },
        [](double v) { return elementary_functions::detail::accurate::exp2<float>(v); });
}

// e^x − 1, correctly rounded, accurate near 0 too.
constexpr double expm1(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::expm1(x);
}
constexpr float expm1(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::expm1(v); },
        [](double v) { return elementary_functions::detail::accurate::expm1<float>(v); });
}

// The natural logarithm ln x, correctly rounded; domain x ≥ 0 (NaN below).
constexpr double log(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::log(x);
}
constexpr float log(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::log(v); },
        [](double v) { return elementary_functions::detail::accurate::log<float>(v); });
}

// log₂ x, correctly rounded; exact for a power of two.
constexpr double log2(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::log2(x);
}
constexpr float log2(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::log2(v); },
        [](double v) { return elementary_functions::detail::accurate::log2<float>(v); });
}

// log₁₀ x, correctly rounded; exact for a power of ten.
constexpr double log10(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::log10(x);
}
constexpr float log10(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::log10(v); },
        [](double v) { return elementary_functions::detail::accurate::log10<float>(v); });
}

// ln(1 + x), correctly rounded, accurate near 0 too; domain x ≥ −1 (NaN below).
constexpr double log1p(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::log1p(x);
}
constexpr float log1p(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::log1p(v); },
        [](double v) { return elementary_functions::detail::accurate::log1p<float>(v); });
}

// x^y, correctly rounded, for x and y of the same format (Annex F of C for the exceptional cases; a
// negative x needs an integer y, NaN otherwise).
constexpr double pow(double x, double y) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::pow(x, y);
}
constexpr float pow(float x, float y) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::pow(x, y);
}

} // namespace lever

LEVER_FPA_PROTECTED_END
