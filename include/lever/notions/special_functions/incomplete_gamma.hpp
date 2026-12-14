// The regularized incomplete gamma functions and their inverses (DLMF chapter 8), approximate with a
// published bound (design/decisions.md S18):
//
//   lever::gamma_p(a, x)       P(a, x) = γ(a, x)/Γ(a) = (1/Γ(a)) ∫₀ˣ t^(a−1) e^(−t) dt
//   lever::gamma_q(a, x)       Q(a, x) = Γ(a, x)/Γ(a) = 1 − P(a, x)
//   lever::gamma_p_inv(a, p)   the x with P(a, x) = p
//   lever::gamma_q_inv(a, q)   the x with Q(a, x) = q
//
// Each is accurate relatively, even where it is tiny: the smaller of P and Q is computed, the other
// is 1 minus it.
//
// Guarantee (charter §2.1): a forward error bound, in ulps of the exact value v (Goldberg's ulp of a
// real number):
//   double  |result − v| < 0.51 ulp(v): a measured bound, tested against mpmath on the reference
//           vectors (tests/special_functions), not proven, and claimed where it was measured: a from 2^−60 to
//           2^20, x from 2^−60 a to 128 a (and up to 8 for a below 1/4); the inverses for a from 2^−30
//           to 2^12 and probabilities down to 2^−1000. The kernels compute in double-double, about
//           2^−60 relatively before the final rounding; beyond these ranges, the results of the same
//           algorithms are not measured (P and Q were checked to stay in [0, 1], complementary and
//           monotonic in x, up to a = 10^300);
//   float   |result − v| < (1/2 + 2^−28) ulp(v): the double result rounded once to float, which the
//           double bound implies.
// Same bits for the same build (charter R1); from one compiler, platform or option set to another,
// the same result up to the bound (R3). Constexpr, but some arguments take many constant-evaluation
// steps: up to 300 000 of Clang's steps for P and Q, a million for an inverse (Clang's default limit,
// -fconstexpr-steps, is 2^20; MSVC's, /constexpr:steps, may be exceeded).
// Exceptional values, and a NaN argument gives a NaN:
//   NaN outside the domain a > 0, x ≥ 0 (p, q in [0, 1] for the inverses) and for a = x = +∞;
//   P(a, 0) = 0, Q(a, 0) = 1; P(a, +∞) = 1, Q(a, +∞) = 0; P(+∞, x) = 0, Q(+∞, x) = 1 (x finite);
//   gamma_p_inv(a, 0) = 0, gamma_p_inv(a, 1) = +∞; gamma_q_inv(a, 1) = 0, gamma_q_inv(a, 0) = +∞;
//   the inverses are NaN for a = +∞.
// Regimes (all in double-double, one final rounding):
// - a ≥ 50 and |η| ≤ 1 (x/a in [0.30, 2.36]): Temme's uniform expansion (DLMF 8.12), Q = erfc(w)/2 +
//   R, w = ±√bd0(a, x), the factor e^(−bd0) kept apart (no underflow), coefficients generated
//   exactly;
// - otherwise, x < a + 1: the series P = D Σ xⁿ/((a + 1)…(a + n)), D = xᵃ e^(−x)/Γ(a + 1) by Loader's
//   decomposition (detail/loader.hpp); for a < 1/4 also Q = −expm1(a log x − lgamma(1 + a)) − (xᵃ/Γ(a
//   + 1)) a Σ (−x)ⁿ/(n! (a + n)), lgamma(1 + a) by its series (Q tends to 0 with a: 1 − P would not
//   do);
// - otherwise: Legendre's continued fraction for Q (Lentz's algorithm).
// The inverses: Newton's method on log P or log Q (the smaller side), bracketed, in the variable
// log x, from Wilson and Hilferty's approximation or the tails, the last step in double-double.
// Cost (measured with Apple Clang 21, -O2, x86-64 without FMA): 2 to 4 µs for P and Q, 10 to 13 µs
// for the inverses (a from 2.5 to 100); more for a large a outside the uniform region, where the
// series and the fraction take more terms.
// Wide contracts, noexcept; like the elementary functions, they refuse to run in an environment that
// flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point exception flags are not
// part of the guarantee. Only float and double, both arguments of one type.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/special_functions/detail/extended.hpp>
#include <lever/notions/special_functions/detail/incomplete_gamma_tables.hpp>
#include <lever/notions/special_functions/detail/loader.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>
#include <lever/notions/special_functions/error_function.hpp>
#include <lever/notions/special_functions/gamma.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail {

namespace xd = extended;

// P or Q, the smaller one (a zero value: hi = 0).
struct incomplete_gamma_result {
    xd::scaled value;
    bool upper; // value is Q (otherwise P)
};

// D = xᵃ e^(−x)/Γ(a + 1) = e^(−δ(a) − bd0(a, x)) / √(2πa), with its exponent apart.
constexpr xd::scaled gamma_prefix(double a, double x) noexcept {
    auto const [d_hi, d_lo] = xd::stirling_error(a);
    auto const [b_hi, b_lo] = xd::deviance(a, x, 0.0);
    auto const [e, e_error] = two_sum(-d_hi, -b_hi);
    if (!(e > -1500)) { // below 2^−1080 even divided by √(2πa)
        return xd::scaled_zero;
    }
    auto const [hi, lo] = fast_two_sum(e, e_error - (d_lo + b_lo));
    return xd::quotient(xd::multiply(xd::exp_scaled(hi, lo), xd::normalized(inv_sqrt_two_pi_hi, inv_sqrt_two_pi_lo)),
                        xd::sqrt(xd::normalized(a, 0.0)));
}

// P = D Σ_{n≥0} tₙ, t₀ = 1, tₙ = tₙ₋₁ x/(a + n).
constexpr xd::scaled gamma_p_series(double a, double x) noexcept {
    xd::scaled const prefix = gamma_prefix(a, x);
    if (prefix.hi == 0) {
        return prefix;
    }
    double_double term{1.0, 0.0}, total{1.0, 0.0};
    for (int n = 1; n < 1000000; ++n) {
        auto const [s_hi, s_lo] = two_sum(a, static_cast<double>(n));
        term = xd::mul(term, xd::divide({x, 0.0}, {s_hi, s_lo}));
        total = xd::sum(total, term);
        if (term.hi < total.hi * 0x1p-80) {
            break;
        }
    }
    return xd::multiply(prefix, xd::normalized(total.hi, total.lo));
}

// Q = a D / f, f = b₀ + a₁/(b₁ + a₂/(b₂ + …)), b_n = x + 2n + 1 − a, a_n = −n (n − a) (Legendre), by
// Lentz's algorithm.
constexpr xd::scaled gamma_q_fraction(double a, double x) noexcept {
    xd::scaled const prefix = gamma_prefix(a, x);
    if (prefix.hi == 0) {
        return prefix;
    }
    auto const [xa_hi, xa_lo] = two_sum(x, -a);
    double_double const x_minus_a{xa_hi, xa_lo};
    double_double f = xd::sum(x_minus_a, {1.0, 0.0});
    double_double c = f, d{0.0, 0.0};
    for (int n = 1; n < 1000000; ++n) {
        auto const [na_hi, na_lo] = two_sum(static_cast<double>(n), -a);
        double_double const an = xd::mul({-static_cast<double>(n), 0.0}, {na_hi, na_lo});
        double_double const bn = xd::sum(x_minus_a, {static_cast<double>(2 * n + 1), 0.0});
        d = xd::sum(bn, xd::mul(an, d));
        c = xd::sum(bn, xd::divide(an, c));
        d = xd::divide({1.0, 0.0}, d);
        double_double const delta = xd::mul(c, d);
        f = xd::mul(f, delta);
        double const change = (delta.hi - 1.0) + delta.lo;
        if (xd::magnitude(change) < 0x1p-80) {
            break;
        }
    }
    return xd::quotient(xd::multiply(prefix, xd::normalized(a, 0.0)), xd::normalized(f.hi, f.lo));
}

// lgamma(1 + a), 0 < a ≤ 1/4, in double-double (the series in a).
constexpr double_double lgamma1p_small(double a) noexcept {
    constexpr int terms = static_cast<int>(sizeof(lgamma1p_series) / sizeof(lgamma1p_series[0]));
    double_double s{lgamma1p_series[terms - 1][0], lgamma1p_series[terms - 1][1]};
    for (int k = terms - 2; k >= 0; --k) {
        s = xd::sum({lgamma1p_series[k][0], lgamma1p_series[k][1]}, xd::mul(s, {a, 0.0}));
    }
    return xd::mul(s, {a, 0.0});
}

// S₁ = Σ_{n≥1} (−x)ⁿ / (n! (a + n)), in double-double.
constexpr double_double gamma_small_a_series(double a, double x) noexcept {
    double_double power{1.0, 0.0}, total{0.0, 0.0};
    for (int n = 1; n < 200; ++n) {
        power = xd::mul(power, xd::divide({-x, 0.0}, {static_cast<double>(n), 0.0})); // (−x)ⁿ/n!
        auto const [s_hi, s_lo] = two_sum(a, static_cast<double>(n));
        double_double const term = xd::divide(power, {s_hi, s_lo});
        total = xd::sum(total, term);
        if (xd::magnitude(term.hi) < xd::magnitude(total.hi) * 0x1p-80) {
            break;
        }
    }
    return total;
}

// Q for a < 1/4, 0 < x < a + 1:
//     Q = −expm1(L) − u a S₁,  L = a log x − lgamma(1 + a),  u = e^L.
constexpr xd::scaled gamma_q_small_a(double a, double x) noexcept {
    if (a < 0x1p-900) { // Q = a E₁(x) + O(a²): linear in a far below an ulp, computed for a 2^200
        xd::scaled q = gamma_q_small_a(a * 0x1p200, x); // (exact), its exponent then lowered by 200: the
        q.e -= 200;                                     // products of a stay normal, one rounding
        return q;
    }
    double_double const lg = lgamma1p_small(a);
    double_double const l = xd::sum(xd::mul({a, 0.0}, xd::log_precise(x)), xd::negated(lg));
    double_double first{1.0, 0.0}, u{0.0, 0.0};
    if (l.hi < -40) { // e^L < 2^−57: 1 − e^L
        u = xd::unscaled(xd::exp_scaled(l.hi, l.lo));
        first = xd::sum({1.0, 0.0}, xd::negated(u));
    } else {
        auto const [m_hi, m_lo] = xd::expm1_double_double(l.hi, l.lo);
        first = {-m_hi, -m_lo};
        u = xd::sum({m_hi, m_lo}, {1.0, 0.0});
    }
    double_double const second = xd::mul(xd::mul(u, {a, 0.0}), gamma_small_a_series(a, x));
    return xd::to_scaled(xd::sum(first, xd::negated(second)));
}

// F(w) = e^(w²) erfc(w), w = w_hi + w_lo ≥ 1/4, in double-double: F(w_hi) + F'(w_hi) w_lo, F' = 2wF −
// 2/√π; beyond 28, the asymptotic expansion (1/(√π w)) Σ (−1)ⁿ (2n − 1)!! / (2w²)ⁿ.
constexpr double_double erfc_factor_double_double(double w_hi, double w_lo) noexcept {
    double_double f{};
    if (w_hi < 28.0) {
        f = erfc_factor(w_hi);
    } else {
        double const z = 1.0 / (2.0 * (w_hi * w_hi));
        double series = 0;
        for (int n = 9; n >= 1; --n) { // −z + 3z² − 15z³ …
            series = (-static_cast<double>(2 * n - 1)) * (z * (1.0 + series));
        }
        double_double const lead = xd::divide({inv_sqrt_pi_hi, inv_sqrt_pi_lo}, {w_hi, 0.0});
        f = xd::mul(lead, {1.0, series});
    }
    if (w_lo == 0) {
        return f;
    }
    double const slope = 2.0 * w_hi * f.hi - two_over_sqrt_pi_hi;
    return xd::sum(f, {slope * w_lo, 0.0});
}

// Temme's expansion: a ≥ 50, bd0(a, x) = b ≤ a/2.
constexpr incomplete_gamma_result gamma_temme(double a, double x, double_double b) noexcept {
    bool const above = x > a;
    double_double w{0.0, 0.0}, eta{0.0, 0.0};
    if (b.hi > 0) {
        xd::scaled const bs = xd::normalized(b.hi, b.lo);
        w = xd::unscaled(xd::sqrt(bs));
        eta = xd::unscaled(xd::sqrt(xd::multiply(bs, xd::normalized(2.0, 0.0)) / a));
        if (!above) {
            w = xd::negated(w);
            eta = xd::negated(eta);
        }
    }
    // T = Σ_k c_k(η) a^(−k): c₀ in double-double, the rest in double.
    double_double c0{temme_c0[temme_degree[0]][0], temme_c0[temme_degree[0]][1]};
    for (int n = temme_degree[0] - 1; n >= 0; --n) {
        c0 = xd::sum({temme_c0[n][0], temme_c0[n][1]}, xd::mul(c0, eta));
    }
    double const z = 1.0 / a;
    double rest = 0;
    for (int k = temme_terms - 1; k >= 1; --k) {
        auto const& row = temme_c[k - 1];
        double ck = row[temme_degree[k]];
        for (int n = temme_degree[k] - 1; n >= 0; --n) {
            ck = row[n] + eta.hi * ck;
        }
        rest = z * (ck + rest);
    }
    double_double const t = xd::sum(c0, {rest, 0.0});
    double_double const factor = xd::unscaled(
        xd::quotient(xd::normalized(inv_sqrt_two_pi_hi, inv_sqrt_two_pi_lo), xd::sqrt(xd::normalized(a, 0.0))));
    double_double const r = xd::mul(t, factor); // R = e^(−b) r
    if (xd::magnitude(w.hi) < 0.25) { // Q = 1/2 − erf(w)/2 + R, near 1/2
        double_double e{0.0, 0.0};
        if (xd::magnitude(w.hi) >= 0x1p-900) {
            auto const [e_hi, e_lo] = erf_small(w.hi);
            double const slope = two_over_sqrt_pi_hi * (1.0 - w.hi * w.hi);
            e = {e_hi, e_lo + slope * w.lo};
        }
        double_double const ex = xd::unscaled(xd::exp_scaled(-b.hi, -b.lo));
        double_double q = xd::sum({0.5, 0.0}, {e.hi * -0.5, e.lo * -0.5});
        q = xd::sum(q, xd::mul(ex, r));
        return {xd::to_scaled(q), true};
    }
    if (b.hi > 1500) { // e^(−bd0) F/2 < 2^−2000: zero (and outside the domain of exp_scaled)
        return {xd::scaled_zero, above};
    }
    double_double const aw = above ? w : xd::negated(w);
    double_double const f = erfc_factor_double_double(aw.hi, aw.lo);
    double_double const bracket = xd::sum({f.hi * 0.5, f.lo * 0.5}, above ? r : xd::negated(r));
    return {xd::multiply(xd::exp_scaled(-b.hi, -b.lo), xd::normalized(bracket.hi, bracket.lo)), above};
}

// a > 0, x > 0 finite.
constexpr incomplete_gamma_result incomplete_gamma(double a, double x) noexcept {
    if (a >= temme_from) {
        auto const [b_hi, b_lo] = xd::deviance(a, x, 0.0);
        if (b_hi <= a * 0.5) {
            return gamma_temme(a, x, {b_hi, b_lo});
        }
    }
    if (x < a + 1) {
        xd::scaled const p = gamma_p_series(a, x);
        if (a < 0.25) {
            xd::scaled const q = gamma_q_small_a(a, x);
            bool const q_smaller = q.e < p.e || (q.e == p.e && q.hi < p.hi);
            return q_smaller ? incomplete_gamma_result{q, true} : incomplete_gamma_result{p, false};
        }
        return {p, false};
    }
    return {gamma_q_fraction(a, x), true};
}

// 1 − v, v in [0, 1], rounded once.
constexpr double one_minus(xd::scaled const& v) noexcept {
    if (v.hi == 0) {
        return 1.0;
    }
    auto const [hi, lo] = xd::unscaled(v);
    auto const [s, s_error] = two_sum(1.0, -hi);
    return s + (s_error - lo);
}

constexpr xd::scaled one_minus_scaled(xd::scaled const& v) noexcept {
    if (v.hi == 0) {
        return xd::normalized(1.0, 0.0);
    }
    auto const [hi, lo] = xd::unscaled(v);
    return xd::to_scaled(xd::sum({1.0, 0.0}, {-hi, -lo}));
}

// A NaN argument: the NaN itself in constant evaluation (an operation producing a NaN is no constant
// expression for Clang), a + b at run time.
constexpr double propagate(double a, double b) noexcept {
    return propagate(is_nan(a) ? a : b);
}

// NaN, the domain, the edges: true when result is set.
constexpr bool incomplete_gamma_special(double a, double x, bool upper, double& result) noexcept {
    if (is_nan(a) || is_nan(x)) {
        result = propagate(a, x);
    } else if (!(a > 0) || !(x >= 0) || (a == infinity && x == infinity)) {
        result = quiet_nan;
    } else if (x == 0 || a == infinity) {
        result = upper ? 1.0 : 0.0;
    } else if (x == infinity) {
        result = upper ? 0.0 : 1.0;
    } else {
        return false;
    }
    return true;
}

// ---- Inverses ------------------------------------------------------------------------------------
//
// The x with P(a, x) = p (or Q(a, x) = q), solved on the smaller side (P if the target t ≤ 1/2,
// otherwise Q with t = 1 − p, exact), in logarithms: y = log x, L(y) = log F(e^y), slope dL/dy =
// x f(x)/F(x) (f the density, x f = a D). Newton's method, bracketed (a bisection in y when the step
// leaves the bracket), from Wilson and Hilferty's approximation (a ≥ 1) or the approximations of the
// tails. The residual L − log t is exact within 2^−64 absolutely; the error on x is its quotient by
// the slope, within 2^−62 except for a small a in the lower tail (slope a): there, log P is computed
// as a log x − lgamma(1 + a) + log1p(a S₁), with an absolute error a 2^−64. The last step, x (1 − Δ),
// in double-double, rounded once.

// log P(a, x), a < 1/4, 0 < x < a + 1: a log x − lgamma(1 + a) + log1p(a S₁); its absolute error is
// proportional to a.
constexpr double_double log_p_small_a(double a, double x) noexcept {
    double_double const u = xd::mul({a, 0.0}, gamma_small_a_series(a, x)); // a S₁, in (−1, 0)
    auto const [l1_hi, l1_lo] = xd::log1p_negative(u.hi);
    double_double const l1{l1_hi, l1_lo + u.lo / (1.0 + u.hi)};
    double_double result = xd::mul({a, 0.0}, xd::log_precise(x));
    result = xd::sum(result, xd::negated(lgamma1p_small(a)));
    return xd::sum(result, l1);
}

struct side_log {
    double_double log_value; // log F(x), F = P or Q
    double slope;            // x f(x) / F(x) > 0
};

constexpr side_log gamma_side(double a, double x, bool upper) noexcept {
    xd::scaled const density = xd::multiply(xd::normalized(a, 0.0), gamma_prefix(a, x)); // x f(x) = a D
    if (!upper && a < 0.25 && x < a + 1) {
        double_double const l = log_p_small_a(a, x);
        xd::scaled const value = xd::exp_scaled(l.hi, l.lo);
        return {l, xd::rounded(xd::quotient(density, value))};
    }
    auto const [v, v_upper] = incomplete_gamma(a, x);
    xd::scaled const value = v_upper == upper ? v : one_minus_scaled(v);
    if (value.hi == 0) {
        return {{-infinity, 0.0}, infinity};
    }
    return {xd::log(value), density.hi == 0 ? 0.0 : xd::rounded(xd::quotient(density, value))};
}

// The starting point (a double).
constexpr double gamma_inverse_start(double a, double t, bool upper) noexcept {
    double const z = sqrt_two_hi * erfc_inv(2.0 * t); // Φ⁻¹ of the probability on the side of P, up to the sign
    double const zp = upper ? z : -z;
    if (a >= 1) { // Wilson and Hilferty
        double const c = 1.0 / (9.0 * a);
        double const w = (1.0 - c) + zp * sqrt_of(c);
        if (w > 0) {
            double const w3 = w * w * w;
            if (w3 >= 0x1p1023 / a) { // beyond the doubles (a·w³ would overflow): the largest (a ≥ 1)
                return 0x1.fffffffffffffp+1023;
            }
            double const x = a * w3;
            if (x > 0) {
                return x;
            }
        }
    }
    if (!upper) { // P ≈ xᵃ/Γ(a + 1)
        double const l = (log_of(t) + lgamma(a + 1.0)) / a;
        return l < -744 ? 0x1p-1074 : l > 709 ? 0x1p1023 : exp_of(l);
    }
    double x = a > 1 ? a : 1.0; // Q ≈ x^(a−1) e^(−x)/Γ(a)
    for (int i = 0; i < 6; ++i) {
        double const next = (-log_of(t) - lgamma(a)) + (a - 1.0) * log_of(x);
        x = next > 0x1p-1074 ? next : 0x1p-1074;
    }
    return x;
}

// In double-double (the last step).
constexpr double_double gamma_inverse_double_double(double a, double t, bool upper) noexcept {
    auto const [lt_hi, lt_lo] = xd::log_precise(t);
    if (upper && a < 1) { // Q(a, x) ≤ Q(a, 2^−1074) < t: the solution is below the least double
        auto const [l, slope] = gamma_side(a, 0x1p-1074, true);
        if ((l.hi - lt_hi) + (l.lo - lt_lo) < 0) {
            return {0.0, 0.0};
        }
    }
    double x = gamma_inverse_start(a, t, upper);
    double low = 0, high = infinity; // the bracket of x
    for (int iteration = 0; iteration < 200; ++iteration) {
        auto const [l, slope] = gamma_side(a, x, upper);
        double const g = l.hi == -infinity ? -infinity : (l.hi - lt_hi) + (l.lo - lt_lo); // L − log t
        double const s = upper ? -slope : slope;                                          // dL/d(log x)
        if (g == 0) {
            return {x, 0.0};
        }
        bool const too_far = upper ? g < 0 : g > 0; // x too large (P increases with x, Q decreases)
        if (too_far) {
            high = x;
        } else {
            low = x;
        }
        double const delta = s != 0 && xd::is_finite(s) && xd::is_finite(g) ? g / s : (too_far ? 4.0 : -4.0);
        // The step is taken on x (log x has too little resolution): x e^(−Δ).
        double next = xd::magnitude(delta) < 0x1p-20 ? x - x * delta : x * exp_of(-delta);
        if (xd::magnitude(delta) < 0x1p-56 || next == x) { // the last step, in double-double
            // x Δ exactly, x scaled first when huge (the exact product needs factors below 2^995).
            double const down = x > 0x1p900 ? 0x1p-100 : 1.0, up = x > 0x1p900 ? 0x1p100 : 1.0;
            auto const [m, m_error] = two_product(x * down, delta);
            auto const [r, r_error] = two_sum(x, -(m * up));
            return fast_two_sum(r, r_error - m_error * up);
        }
        if (!(next > low && next < high)) { // a bisection, in logarithms
            if (low > 0 && high < infinity) {
                next = exp_of((log_of(low) + log_of(high)) * 0.5);
            } else {
                next = x * (too_far ? 0x1.2c1599b2a5cb3p-6 : 0x1.b4c902e273a58p+5); // e^∓4
            }
        }
        if (!(next > 0)) { // below the least subnormal
            if (high <= 0x1p-1074) {
                return {0.0, 0.0};
            }
            next = 0x1p-1074;
        }
        if (!(next < infinity)) {
            if (low >= 0x1.fffffffffffffp+1023) {
                return {infinity, 0.0};
            }
            next = 0x1.fffffffffffffp+1023;
        }
        x = next;
    }
    return {x, 0.0};
}

constexpr double gamma_inverse(double a, double t, bool upper) noexcept {
    auto const [hi, lo] = gamma_inverse_double_double(a, t, upper);
    return hi + lo;
}

constexpr bool gamma_inverse_special(double a, double p, double& result) noexcept {
    if (is_nan(a) || is_nan(p)) {
        result = propagate(a, p);
    } else if (!(a > 0) || a == infinity || !(p >= 0 && p <= 1)) {
        result = quiet_nan;
    } else {
        return false;
    }
    return true;
}

// ---- The functions -------------------------------------------------------------------------------

constexpr double gamma_p(double a, double x) noexcept {
    double edge = 0;
    if (incomplete_gamma_special(a, x, false, edge)) {
        return edge;
    }
    auto const [value, upper] = incomplete_gamma(a, x);
    return upper ? one_minus(value) : xd::rounded(value);
}

constexpr double gamma_q(double a, double x) noexcept {
    double edge = 0;
    if (incomplete_gamma_special(a, x, true, edge)) {
        return edge;
    }
    auto const [value, upper] = incomplete_gamma(a, x);
    return upper ? xd::rounded(value) : one_minus(value);
}

constexpr double gamma_p_inv(double a, double p) noexcept {
    double edge = 0;
    if (gamma_inverse_special(a, p, edge)) {
        return edge;
    }
    if (p == 0) {
        return 0.0;
    }
    if (p == 1) {
        return infinity;
    }
    return p <= 0.5 ? gamma_inverse(a, p, false) : gamma_inverse(a, 1.0 - p, true);
}

constexpr double gamma_q_inv(double a, double q) noexcept {
    double edge = 0;
    if (gamma_inverse_special(a, q, edge)) {
        return edge;
    }
    if (q == 1) {
        return 0.0;
    }
    if (q == 0) {
        return infinity;
    }
    return q <= 0.5 ? gamma_inverse(a, q, true) : gamma_inverse(a, 1.0 - q, false);
}

} // namespace lever::special_functions::detail

namespace lever {

// P(a, x) (the bound and the exceptional values: the top of this file).
constexpr double gamma_p(double a, double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::gamma_p(a, x);
}
constexpr float gamma_p(float a, float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::gamma_p(static_cast<double>(a), static_cast<double>(x)));
}

// Q(a, x) = 1 − P(a, x).
constexpr double gamma_q(double a, double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::gamma_q(a, x);
}
constexpr float gamma_q(float a, float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::gamma_q(static_cast<double>(a), static_cast<double>(x)));
}

// The x with P(a, x) = p.
constexpr double gamma_p_inv(double a, double p, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::gamma_p_inv(a, p);
}
constexpr float gamma_p_inv(float a, float p, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::gamma_p_inv(static_cast<double>(a), static_cast<double>(p)));
}

// The x with Q(a, x) = q.
constexpr double gamma_q_inv(double a, double q, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::gamma_q_inv(a, q);
}
constexpr float gamma_q_inv(float a, float q, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::gamma_q_inv(static_cast<double>(a), static_cast<double>(q)));
}

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class... T, class gamma_p_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void gamma_p(T...) = delete;
template <class... T, class gamma_q_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void gamma_q(T...) = delete;
template <class... T, class gamma_p_inv_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void gamma_p_inv(T...) = delete;
template <class... T, class gamma_q_inv_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void gamma_q_inv(T...) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
