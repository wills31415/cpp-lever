// The gamma function and its logarithmic derivative (DLMF chapter 5), approximate with a published
// bound (design/decisions.md S15):
//
//   lever::tgamma(x)    Γ(x)
//   lever::lgamma(x)    log |Γ(x)|
//   lever::digamma(x)   ψ(x) = Γ'(x)/Γ(x)
//
// Guarantee (charter §2.1): a forward error bound, in ulps of the exact value v (Goldberg's ulp of a
// real number):
//   double  |result − v| < 0.51 ulp(v): a measured bound, tested against mpmath on the reference
//           vectors (tests/special_functions), not proven; for lgamma and digamma of x < 0, |result − v| <
//           0.51 ulp(v) or |result − v| < 2^−58: near their zeros (one in each interval (−n − 1, −n)
//           for ψ, two for lgamma down to −19 or so), the reflection formula subtracts two nearly
//           equal terms, and the result is accurate in absolute value only (it may then be wrong in
//           most of its bits);
//   float   |result − v| < (1/2 + 2^−28) ulp(v), the double result rounded once to float, which the
//           double bound implies; for lgamma and digamma of x < 0, the double bound plus the
//           rounding: |result − v| < (1/2 + 2^−28) ulp(v) + 2^−58.
// Same bits for the same build (charter R1); from one compiler, platform or option set to another,
// the same result up to the bound (R3). Constexpr.
// Exceptional values (Annex F of the C standard for lgamma and tgamma), and a NaN argument gives a NaN:
//   tgamma(±0) = ±∞, tgamma(n) = NaN for a negative integer n, tgamma(−∞) = NaN, tgamma(+∞) = +∞,
//   overflow gives +∞ (x > 171.62…), and |Γ(x)| below the subnormals gives ±0 with the sign of Γ(x);
//   lgamma(1) = lgamma(2) = +0, lgamma of ±0, of a negative integer and of ±∞ = +∞;
//   digamma(+0) = −∞, digamma(−0) = +∞, digamma(n) = NaN for a negative integer n (poles),
//   digamma(+∞) = +∞, digamma(−∞) = NaN.
// Every double below −2^52 is an integer: a pole (lgamma +∞; tgamma and digamma NaN).
// Cost (measured with Apple Clang 21, -O2, x86-64 without FMA): 40 to 55 ns for x > 0, 110 to 125 ns
// for x < 0 (the reflection). Wide contracts, noexcept; like the elementary functions, they refuse to
// run in an environment that flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point
// exception flags are not part of the guarantee. Only float and double: another argument type is
// refused (no overload).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/special_functions/detail/gamma_tables.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>

#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail {

// lgamma(y_hi + y_lo) for y in [0.4375, 10.0625): the table, Taylor of degree 26 around c = k/8
// (rest < 2^−66, checked by the generator). t = y_hi − c is exact (Sterbenz); a_0 + a_1 t + a_2 t²
// are formed exactly.
constexpr double_double lgamma_piece(double y_hi, double y_lo) noexcept {
    constexpr double shift = 0x1.8p52;
    double const u = y_hi * 8.0 + shift; // an exact product
    auto k = static_cast<int>(bits(u) - bits(shift)); // round(8 y)
    // Near the zeros 1 and 2, the piece centred on the zero also covers its neighbours (|t| ≤ 3/16):
    // a_0 = 0, no cancellation between a_0 and a_1 t.
    if (k == 7 || k == 9) {
        k = 8;
    } else if (k == 15 || k == 17) {
        k = 16;
    }
    double const t = y_hi - static_cast<double>(k) * 0.125; // exact
    // a_0 + a_1 t + a_2 t² exact (a_k in double-double, exact products): near the zeros, a_2 t²
    // weighs up to 10 % of the result. The rest, t³ (…), less than 0.3 %.
    auto const& a = lgamma_table[k - lgamma_first];
    constexpr int last = 6 + lgamma_degree - 3; // a_26
    double h = a[last];
    for (int n = last - 1; n >= 6; --n) { // a_3 + a_4 t + … + a_26 t^23
        h = a[n] + t * h;
    }
    auto const [q1, q1_error] = two_product(a[2], t);
    auto const [tt, tt_error] = two_product(t, t);
    auto const [q2, q2_error] = two_product(a[4], tt);
    auto const [s1, e1] = two_sum(a[0], q1);
    auto const [s2, e2] = two_sum(s1, q2);
    // y_lo enters through the derivative at the point, lgamma'(c + t) = a_1 + 2 a_2 t + 3 a_3 t² + …
    // (up to 8 a_8 t⁷: rest < 2^−14 relatively, so < 2^−67 once multiplied by y_lo); the derivative
    // at the centre, a_1 alone, left 2 a_2 t y_lo, up to 2^−55.
    double slope = 8.0 * a[11];
    for (int n = 7; n >= 3; --n) {
        slope = static_cast<double>(n) * a[n + 3] + t * slope;
    }
    slope = a[2] + t * (2.0 * a[4] + t * slope);
    double const tail = ((e1 + e2) + (a[1] + (q1_error + q2_error))) + ((a[3] * t + (a[4] * tt_error + a[5] * tt)) + slope * y_lo) +
                        t * tt * h;
    return fast_two_sum(s2, tail);
}

// Stirling's series in double-double, y in [10.0625, 2^900):
//     lgamma(y) = y log y − y − (log y)/2 + log(2π)/2 + Σ B_2k / (2k (2k − 1) y^(2k−1)),
// y log y exact (an exact product on log y in double-double), the leading terms summed exactly.
constexpr double_double lgamma_stirling(double y) noexcept {
    auto const [l_hi, l_lo] = log_double_double(y);
    auto const [p, p_error] = two_product(y, l_hi);
    auto const [s1, e1] = two_sum(p, -y);
    auto const [s2, e2] = two_sum(s1, unfused_mul(-0.5, l_hi)); // −(log y)/2: exact
    auto const [s3, e3] = two_sum(s2, half_log_two_pi_hi);
    double const z = 1.0 / y;
    double const z2 = z * z;
    constexpr int terms = static_cast<int>(sizeof(stirling) / sizeof(stirling[0]));
    double series = stirling[terms - 1];
    for (int n = terms - 2; n >= 0; --n) {
        series = stirling[n] + z2 * series;
    }
    double const tail = ((e1 + e2) + (e3 + p_error)) + ((y * l_lo - 0.5 * l_lo) + half_log_two_pi_lo) + z * series;
    return fast_two_sum(s3, tail);
}

// lgamma(y) in double-double, y > 0, 2^−54 ≤ y ≤ the overflow threshold.
constexpr double_double lgamma_positive(double y) noexcept {
    if (y < 0.5625) { // lgamma(1 + y) − log y
        auto const [u, u_lo] = two_sum(1.0, y);
        auto const [g_hi, g_lo] = lgamma_piece(u, u_lo);
        auto const [l_hi, l_lo] = log_double_double(y);
        auto const [s, s_error] = two_sum(g_hi, -l_hi);
        return fast_two_sum(s, (s_error + g_lo) - l_lo);
    }
    if (y < 10.0625) {
        return lgamma_piece(y, 0.0);
    }
    if (y < 0x1p900) {
        return lgamma_stirling(y);
    }
    // y huge: lgamma(y) = y (log y − 1) within an ulp, the other terms (a few hundred) far below.
    // Scaled by 2^−100: the exact product does not admit a factor beyond 2^995.
    auto const [l_hi, l_lo] = log_double_double(y);
    auto const [m, m_error] = two_sum(l_hi, -1.0);
    double const ys = y * 0x1p-100; // exact
    auto const [p, p_error] = two_product(ys, m);
    double const tail = p_error + ys * (m_error + l_lo);
    return {p * 0x1p100, tail * 0x1p100};
}

// |sin(π r)| or cos(π r) in double-double, |r| ≤ 1/2, r ≠ 0 for the sine: the kernels of sin and
// cos at π a, a = |r|, if a ≤ 1/4, and at π (1/2 − a) otherwise, 1/2 − a exact (Sterbenz); π times
// either in double-double.
constexpr double_double sin_or_cos_pi(double r, bool cosine) noexcept {
    double const a = r < 0 ? -r : r;
    bool const near_half = a > 0.25;
    double const w = near_half ? 0.5 - a : a;
    auto const [p, p_error] = two_product(w, pi_hi);
    double const p_lo = p_error + w * pi_lo;
    auto const point = sincos_prepare(p, p_lo);
    return near_half != cosine ? cos_of(point) : sin_of(point);
}

constexpr double_double sin_pi_abs(double r) noexcept {
    return sin_or_cos_pi(r, false);
}

constexpr double_double cos_pi(double r) noexcept {
    return sin_or_cos_pi(r, true);
}

// The reflection, x < 0 not an integer (−2^52 < x < −2^−54):
//     log |Γ(x)| = log π − log |sin(π x)| − lgamma(1 − x),
// all in double-double. 1 − x = y_hi + y_lo (two_sum); lgamma(y_hi + y_lo) ≈ lgamma(y_hi) + ψ(y_hi)
// y_lo, ψ(y) ≈ log y − 1/(2y) sufficing for this correction of the order of 2^−53.
struct reflection {
    double_double log_abs;
    bool negative; // the sign of Γ(x)
};

constexpr reflection lgamma_reflection(double x) noexcept {
    // x = n + r, n an integer, |r| ≤ 1/2: truncation (exact below 2^52), then the remainder folded.
    // (The shift trick would round to an integer below 2^51 only: beyond, a double may be a half
    // integer.)
    double n = static_cast<double>(static_cast<std::int64_t>(x));
    double r = x - n; // exact, in (−1, 0)
    if (r < -0.5) {
        r += 1.0; // exact (Sterbenz)
        n -= 1.0;
    }
    auto const [s_hi, s_lo] = sin_pi_abs(r);
    auto const [ls_hi, ls_lo0] = log_double_double(s_hi);
    double const ls_lo = ls_lo0 + s_lo / s_hi;

    auto const [y_hi, y_lo] = two_sum(1.0, -x);
    auto const [g_hi, g_lo0] = lgamma_positive(y_hi);
    double const psi = log_of(y_hi) - 0.5 / y_hi;
    double const g_lo = g_lo0 + psi * y_lo;

    auto const [a, a_error] = two_sum(log_pi_hi, -ls_hi);
    auto const [b, b_error] = two_sum(a, -g_hi);
    auto const value = fast_two_sum(b, ((a_error + b_error) + log_pi_lo) - (ls_lo + g_lo));

    // Γ(x) < 0 exactly when floor(x) is odd (r ≠ 0).
    auto const floor_x = static_cast<std::int64_t>(r > 0 ? n : n - 1);
    return {value, (floor_x & 1) != 0};
}

// ---- digamma ---------------------------------------------------------------------------------------

// ψ(y), y ≥ 10, in double-double: log y − 1/(2y) − Σ B_2k / (2k y^(2k)), the series (less than
// 1/1200 of the whole) in double.
constexpr double_double digamma_asymptotic_double_double(double y) noexcept {
    auto const [l_hi, l_lo] = log_double_double(y);
    double const h = 0.5 / y;
    double h_lo = 0; // 1/(2y) = h + h_lo
    if (y < 0x1p900) { // beyond, negligible (and the exact product admits no factor > 2^995)
        auto const [p, p_error] = two_product(h, y);
        h_lo = ((0.5 - p) - p_error) / y;
    }
    // 1/y² (0 beyond 2^500, where y² would overflow: an overflow is no constant expression for GCC).
    double const z = y < 0x1p500 ? 1.0 / (y * y) : 0.0;
    constexpr int terms = static_cast<int>(sizeof(digamma_asymptotic) / sizeof(digamma_asymptotic[0]));
    double series = digamma_asymptotic[terms - 1];
    for (int k = terms - 2; k >= 0; --k) {
        series = digamma_asymptotic[k] + z * series;
    }
    series = z * series;
    auto const [s, s_error] = two_sum(l_hi, -h);
    return fast_two_sum(s, s_error + ((l_lo - h_lo) - series));
}

// ψ(x), 2^−990 ≤ x < 2^1023, in double-double, accurate in absolute value (within 2^−63 relatively
// to ψ(x + n)): x ≥ 10 asymptotic; otherwise
//     ψ(x) = ψ(s) − Σ_{i<n} 1/(x + i),   s = x + n in [10, 11),
// s in double-double (ψ(s_hi + s_lo) ≈ ψ(s_hi) + ψ'(s_hi) s_lo), the sum exact within 2^−100. Near
// the zero x₀ the compensation costs the relative accuracy: digamma then takes the expansion around
// x₀.
constexpr double_double digamma_positive_double_double(double x) noexcept {
    if (x >= digamma_asymptotic_from) {
        return digamma_asymptotic_double_double(x);
    }
    int const n = 10 - static_cast<int>(x);
    auto const [s_hi, s_lo] = two_sum(x, static_cast<double>(n));
    double_double result = digamma_asymptotic_double_double(s_hi);
    double const w = 1.0 / s_hi; // ψ'(s) ≈ 1/s + 1/(2s²) + 1/(6s³)
    result = add(result, {s_lo * (w + w * w * (0.5 + w * 0x1.5555555555555p-3)), 0.0});
    for (int i = n - 1; i >= 0; --i) { // the smallest terms first
        auto const [f_hi, f_lo] = two_sum(x, static_cast<double>(i));
        auto const [r_hi, r_lo] = reciprocal(f_hi, f_lo);
        result = add(result, {-r_hi, -r_lo});
    }
    return result;
}

// ψ(x₀ + t), |t| ≤ 1/8: (c_1 + q t) t, q = c_2 + t (c_3 + …), c_1 and c_2 in double-double, t = x − x₀
// within 2^−160.
constexpr double digamma_near_root(double x) noexcept {
    auto const [t_hi, t_lo0] = two_sum(x - digamma_root_hi, -digamma_root_lo); // x − x₀_hi: exact
    double const t_lo = t_lo0 - digamma_root_lo2;
    constexpr auto const& c = digamma_root_taylor;
    constexpr int last = digamma_root_degree + 1; // the index of c_24
    double h = c[last];
    for (int k = last - 1; k >= 4; --k) { // c_3 + c_4 t + …
        h = c[k] + t_hi * h;
    }
    auto const [q_hi, q_lo0] = two_sum(c[2], unfused_mul(t_hi, h));
    double const q_lo = q_lo0 + c[3];
    auto const [m, m_error] = two_product(q_hi, t_hi);
    auto const [u_hi, u_lo0] = two_sum(c[0], m);
    double const u_lo = u_lo0 + ((c[1] + m_error) + (q_lo * t_hi + q_hi * t_lo));
    auto const [v, v_error] = two_product(u_hi, t_hi);
    return v + (v_error + (u_lo * t_hi + u_hi * t_lo));
}

// ψ(x), x < 0 not an integer, −2^52 < x ≤ −2^−54, in double-double:
//     ψ(x) = ψ(y) + 1/y + π cot(π y),   y = −x
// (the reflection ψ(1 − x) − π cot(π x), with ψ(1 + y) = ψ(y) + 1/y). y = n + r, |r| ≤ 1/2 exact;
// cot(π r) = cos(π r)/sin(π r), both in double-double.
constexpr double_double digamma_reflection_double_double(double x) noexcept {
    double const y = -x;
    double const n = static_cast<double>(static_cast<std::int64_t>(y));
    double r = y - n; // exact, in [0, 1)
    if (r > 0.5) {
        r -= 1.0; // exact
    }
    auto const [s_hi, s_lo] = sin_pi_abs(r); // |sin(π r)|
    auto const [c_hi, c_lo] = cos_pi(r);     // cos(π r) ≥ 0
    auto const [m, m_error] = two_product(pi_hi, c_hi);
    double const m_lo = m_error + (pi_hi * c_lo + pi_lo * c_hi);
    double const q = m / s_hi;
    auto const [p, p_error] = two_product(q, s_hi);
    double const q_lo = (((m - p) - p_error) + (m_lo - q * s_lo)) / s_hi;
    double_double const cot = r < 0 ? double_double{-q, -q_lo} : double_double{q, q_lo};
    double_double result = digamma_positive_double_double(y);
    result = add(result, reciprocal(y, 0.0));
    return add(result, cot);
}

// ---- The functions -------------------------------------------------------------------------------

constexpr double lgamma(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x == infinity || x == -infinity || x == 0) {
        return infinity;
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0x1p-54) { // −log|x| − γx, γx below half an ulp
        return -log_of(ax);
    }
    if (x > 0) {
        if (x > 0x1.754d9278b51a7p+1014) { // lgamma(x) > the largest double
            return infinity;
        }
        if (x == 1.0 || x == 2.0) {
            return 0.0;
        }
        auto const [hi, lo] = lgamma_positive(x);
        return hi + lo;
    }
    if (x <= -0x1p52 || is_integer(x)) { // a negative integer: a pole
        return infinity;
    }
    auto const [value, negative] = lgamma_reflection(x);
    return value.hi + value.lo;
}

// Γ(x) = ±exp(lgamma(x)) in double-double, with 1/x − γ in double-double for the tiniest x.
constexpr double tgamma(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x == infinity) {
        return x;
    }
    if (x == -infinity) {
        return quiet_nan;
    }
    if (x == 0) {
        return sign_bit(x) ? -infinity : infinity;
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0x1p-54) { // Γ(x) = 1/x − γ + O(x)
        if (ax <= 0x1p-1024) { // 1/x overflows (written out: an overflow is no constant expression)
            return x < 0 ? -infinity : infinity;
        }
        if (ax < 0x1p-60) { // γ below 0.003 ulp of 1/x
            return 1.0 / x;
        }
        double const q = 1.0 / x; // 1/x in double-double
        auto const [p, p_error] = two_product(q, x);
        double const q_lo = ((1.0 - p) - p_error) / x;
        return q + (q_lo - euler_gamma_hi);
    }
    if (x > 0) {
        if (x > 0x1.573fae561f647p+7) { // Γ(x) > the largest double
            return infinity;
        }
        auto const [hi, lo] = lgamma_positive(x);
        return exp_double_double(hi, lo);
    }
    if (x <= -0x1p52 || is_integer(x)) { // a negative integer
        return quiet_nan;
    }
    auto const [value, negative] = lgamma_reflection(x);
    double const modulus = value.hi < -800.0 ? 0.0 : exp_double_double(value.hi, value.lo); // |Γ(x)| < 2^−1150: 0
    return negative ? -modulus : modulus;
}

// ψ(x): the expansion around the positive zero x₀ near it, the recurrence or the asymptotic series
// elsewhere for x > 0, the reflection for x < 0.
constexpr double digamma(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x == infinity) {
        return x;
    }
    if (x == 0) {
        return sign_bit(x) ? infinity : -infinity;
    }
    if (x > 0) {
        if (x <= 0x1p-1024) { // −1/x overflows (written out: an overflow is no constant expression)
            return -infinity;
        }
        if (x < 0x1p-990) { // −1/x − γ, γ x below 2^−990
            return -1.0 / x;
        }
        double const t = x - digamma_root_hi;
        if (t > -digamma_root_half_width && t < digamma_root_half_width) {
            return digamma_near_root(x);
        }
        auto const [hi, lo] = digamma_positive_double_double(x);
        return hi + lo;
    }
    if (x <= -0x1p52 || x == -infinity || is_integer(x)) { // poles (−∞: NaN)
        return quiet_nan;
    }
    if (x > -0x1p-54) { // −1/x − γ + O(x)
        if (x >= -0x1p-1024) {
            return infinity;
        }
        if (x > -0x1p-990) {
            return -1.0 / x;
        }
        auto const [r_hi, r_lo] = reciprocal(x, 0.0);
        auto const [s, s_error] = two_sum(-r_hi, -euler_gamma_hi);
        return s + (s_error - (r_lo + euler_gamma_lo));
    }
    auto const [hi, lo] = digamma_reflection_double_double(x);
    return hi + lo;
}

} // namespace lever::special_functions::detail

namespace lever {

// Γ(x) (the bound and the exceptional values: the top of this file).
constexpr double tgamma(double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::tgamma(x);
}
constexpr float tgamma(float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::tgamma(static_cast<double>(x)));
}

// log |Γ(x)|.
constexpr double lgamma(double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::lgamma(x);
}
constexpr float lgamma(float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::lgamma(static_cast<double>(x)));
}

// ψ(x) = Γ'(x)/Γ(x).
constexpr double digamma(double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::digamma(x);
}
constexpr float digamma(float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::digamma(static_cast<double>(x)));
}

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class... T, class tgamma_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void tgamma(T...) = delete;
template <class... T, class lgamma_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void lgamma(T...) = delete;
template <class... T, class digamma_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void digamma(T...) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
