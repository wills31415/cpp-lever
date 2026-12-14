// Loader's saddle-point decomposition (C. Loader, "Fast and accurate computation of binomial
// probabilities", 2000): the masses of Poisson and binomial laws, the densities of the gamma and
// beta laws and the prefixes of the incomplete gamma and beta functions are written with two small,
// well-conditioned terms,
//
//   δ(y)      = lgamma(y) − [(y − 1/2) log y − y + log(2π)/2]    (Stirling's error)
//   bd0(x, M) = x log(x/M) + M − x ≥ 0                            (the deviance)
//
// for instance P(N = k) = e^(−δ(k) − bd0(k, μ)) / √(2πk) for a Poisson N. The direct computation,
// exp(k log μ − μ − lgamma(k + 1)), subtracts terms that may be thousands of times the result: the
// relative error of the result is the absolute error of the exponent. Here δ and bd0 are computed in
// double-double, within 2^−60 relatively or better. No public guarantee of their own
// (design/decisions.md S18).
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/special_functions/detail/extended.hpp>
#include <lever/notions/special_functions/detail/gamma_tables.hpp>
#include <lever/notions/special_functions/detail/incomplete_gamma_tables.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail::extended {

constexpr double_double stirling_error(double s_hi, double s_lo) noexcept;

// δ(y), y > 0:
// - y ≥ 16: Stirling's series Σ B_2k / (2k (2k − 1) y^(2k−1)), the leading term 1/(12 y) in
//   double-double, the rest (less than 2^−20 of it) in double;
// - otherwise by the recurrence up to s = y + n in [16, 17), lgamma(y) = lgamma(s) − log P,
//   P = y (y + 1) … (y + n − 1) with its exponent apart (exact within 2^−100, whatever y):
//       δ(y) = δ(s) + (s − 1/2) log s − (y − 1/2) log y − log P − n.
constexpr double_double stirling_error(double y) noexcept {
    if (y > 0x1p900) { // δ(y) ≈ 1/(12 y) < 2^−903, negligible in every use (sums of logarithms); the
                       // exact product below would need y < 2^995
        return {sd::one_twelfth_hi / y, 0.0};
    }
    if (y >= 16.0) {
        double const z = 1.0 / y;
        auto const [p, p_error] = sd::two_product(z, y);
        double const z_lo = ((1.0 - p) - p_error) / y; // 1/y = z + z_lo
        double const z2 = z * z;
        constexpr int terms = static_cast<int>(sizeof(sd::stirling) / sizeof(sd::stirling[0]));
        double rest = sd::stirling[terms - 1];
        for (int n = terms - 2; n >= 1; --n) {
            rest = sd::stirling[n] + z2 * rest;
        }
        auto const [m, m_error] = sd::two_product(z, sd::one_twelfth_hi);
        double const tail = (m_error + (z * sd::one_twelfth_lo + z_lo * sd::one_twelfth_hi)) + z * z2 * rest;
        return sd::fast_two_sum(m, tail);
    }
    int const n = 16 - static_cast<int>(y);
    auto const [s_hi, s_lo] = sd::two_sum(y, static_cast<double>(n));
    scaled factors = normalized(y, 0.0);
    for (int i = 1; i < n; ++i) {
        auto const [f_hi, f_lo] = sd::two_sum(y, static_cast<double>(i));
        factors = multiply(factors, normalized(f_hi, f_lo));
    }
    double_double result = stirling_error(s_hi, s_lo);
    auto const [sh_hi, sh_lo] = sd::two_sum(s_hi, -0.5);
    result = sum(result, mul({sh_hi, sh_lo + s_lo}, log(normalized(s_hi, s_lo))));
    auto const [yh_hi, yh_lo] = sd::two_sum(y, -0.5);
    result = sum(result, negated(mul({yh_hi, yh_lo}, log_precise(y))));
    result = sum(result, negated(log(factors)));
    return sum(result, {-static_cast<double>(n), 0.0});
}

// δ(s_hi + s_lo), s_hi ≥ 16: δ(s_hi) + δ'(s_hi) s_lo, δ'(s) ≈ −1/(12 s²) (the next term, 1/(120 s⁴),
// and the second order are negligible).
constexpr double_double stirling_error(double s_hi, double s_lo) noexcept {
    auto const [hi, lo] = stirling_error(s_hi);
    if (s_lo == 0 || s_hi > 0x1p500) { // the correction below 2^−1000 (and s_hi² would overflow)
        return {hi, lo};
    }
    return sd::fast_two_sum(hi, lo - s_lo / (12.0 * (s_hi * s_hi)));
}

// bd0(x, M) = x log(x/M) + M − x, x ≥ 0, M = m_hi + m_lo > 0, in double-double. Homogeneous of
// degree 1: scaled when needed.
// - |x − M| < (x + M)/10: v = (x − M)/(x + M), bd0 = (x − M) v + 2x Σ v^(2j+1)/(2j + 1) (no
//   cancellation; everything in double-double);
// - otherwise x log(x/M), the logarithm of the ratio in double-double (|log| > 0.2: accurate
//   relatively), then M − x; the cancellation costs a factor 10 at most.
constexpr double_double deviance(double x, double m_hi, double m_lo) noexcept {
    if (x == 0) {
        return {m_hi, m_lo};
    }
    int shift = 0;
    double const largest = x > m_hi ? x : m_hi;
    if (largest > 0x1p900) {
        shift = -200;
    } else if (largest < 0x1p-900) {
        shift = 200;
    }
    if (shift != 0) {
        x = scale(x, shift);
        m_hi = scale(m_hi, shift);
        m_lo = scale(m_lo, shift);
    }
    double hi = 0, lo = 0;
    if (magnitude(x - m_hi) < (x + m_hi) * 0.1) {
        auto const [d1, e1] = sd::two_sum(x, -m_hi);
        auto const [d_hi, d_lo] = sd::fast_two_sum(d1, e1 - m_lo); // x − M
        if (d_hi == 0) {
            return {0.0, 0.0};
        }
        auto const [s1, f1] = sd::two_sum(x, m_hi);
        auto const [s_hi, s_lo] = sd::fast_two_sum(s1, f1 + m_lo); // x + M
        double const v = d_hi / s_hi; // v = (x − M)/(x + M) in double-double
        auto const [q, q_error] = sd::two_product(v, s_hi);
        double const v_lo = ((((d_hi - q) - q_error) + d_lo) - v * s_lo) / s_hi;
        double_double const vv{v, v_lo};
        double_double const head = mul({d_hi, d_lo}, vv); // (x − M) v
        if (magnitude(v) < 0x1p-400) { // the series below 2^−800 of the head
            hi = head.hi;
            lo = head.lo;
        } else {
            // 2x v w S(w), w = v², S(w) = Σ_{j≥1} w^(j−1)/(2j + 1), in double-double: the series
            // weighs up to 1/15 of bd0, which may be hundreds.
            double_double const w = mul(vv, vv);
            double_double series = reciprocal(29.0);
            for (int j = 13; j >= 1; --j) { // w^14 < 2^−93
                series = sum(reciprocal(static_cast<double>(2 * j + 1)), mul(w, series));
            }
            double_double const tail = mul(mul({2.0 * x, 0.0}, vv), mul(w, series));
            auto const [h, l] = sum(head, tail);
            hi = h;
            lo = l;
        }
    } else {
        scaled const x_over_m = quotient(normalized(x, 0.0), normalized(m_hi, m_lo));
        auto const [l_hi, l_lo] = log(x_over_m);
        double xl_hi = 0, xl_lo = 0;
        double const approx = magnitude(x * l_hi);
        if (approx >= 0x1p-900) {
            auto const [p, p_error] = balanced_product(x, l_hi);
            xl_hi = p;
            xl_lo = p_error + x * l_lo;
        } else {
            xl_hi = x * l_hi; // negligible beside M
        }
        auto const [s1, e1] = sd::two_sum(xl_hi, m_hi);
        auto const [s2, e2] = sd::two_sum(s1, -x);
        auto const [h, l] = sd::fast_two_sum(s2, (e1 + e2) + (xl_lo + m_lo));
        hi = h;
        lo = l;
    }
    if (shift != 0) {
        hi = scale(hi, -shift);
        lo = scale(lo, -shift);
    }
    return {hi, lo};
}

// lgamma(y) = (y − 1/2) log y − y + log(2π)/2 + δ(y), in double-double, y > 0.
constexpr double_double log_gamma(double y) noexcept {
    auto const [h_hi, h_lo] = sd::two_sum(y, -0.5);
    double_double result = mul({h_hi, h_lo}, log_precise(y));
    result = sum(result, {-y, 0.0});
    result = sum(result, {sd::half_log_two_pi_hi, sd::half_log_two_pi_lo});
    return sum(result, stirling_error(y));
}

// ψ(s), s > 0, within 2^−30 relatively: to correct lgamma of a double-double argument to the first
// order (the recurrence up to s ≥ 6, then the asymptotic expansion).
constexpr double digamma_approximate(double s) noexcept {
    double shift = 0;
    while (s < 6) {
        shift -= 1 / s;
        s += 1;
    }
    double const z = 1 / (s * s);
    return shift + ((sd::log_of(s) - 0.5 / s) - z * (1.0 / 12 - z * (1.0 / 120 - z * (1.0 / 252))));
}

// lgamma(s_hi + s_lo) = lgamma(s_hi) + ψ(s_hi) s_lo to the first order.
constexpr double_double log_gamma(double s_hi, double s_lo) noexcept {
    auto const [g_hi, g_lo] = log_gamma(s_hi);
    if (s_lo == 0) {
        return {g_hi, g_lo};
    }
    return sd::fast_two_sum(g_hi, g_lo + digamma_approximate(s_hi) * s_lo);
}

// log B(a, b) = lgamma(a) + lgamma(b) − lgamma(a + b), in double-double, a, b > 0. When the larger
// q exceeds 16, lgamma(q) − lgamma(p + q) cancels: it is written δ(q) − δ(p + q) − (q − 1/2)
// log1p(p/q) − p log(p + q) + p.
constexpr double_double log_beta(double a, double b) noexcept {
    double const p = a < b ? a : b, q = a < b ? b : a;
    if (p > 0x1p800) {
        // Both huge (p + q may overflow): log B = −p log1p(q/p) − q log1p(p/q) + ½ log(2π (p + q)/(pq))
        // + δ(p) + δ(q) − δ(p + q); the last terms, below 400 for a first one above 2^799, are below
        // an ulp of it. The first, homogeneous of degree 1, on p and q scaled by 2^−200 (exactly: the
        // products below stay within the exact range of product, 2^900).
        double const ps = p * 0x1p-200, qs = q * 0x1p-200;
        double_double const r = divide({qs, 0.0}, {ps, 0.0});
        double_double const l1 = log1p_positive(r.hi, r.lo);
        double_double const r2 = divide({ps, 0.0}, {qs, 0.0});
        double_double const l2 = log1p_positive(r2.hi, r2.lo);
        double_double const t = sum(mul({ps, 0.0}, l1), mul({qs, 0.0}, l2));
        if (t.hi >= 0x1p824) { // beyond the doubles once scaled back
            return {-sd::infinity, 0.0};
        }
        return {-scale(t.hi, 200), -scale(t.lo, 200)};
    }
    auto const [s_hi, s_lo] = sd::two_sum(p, q);
    double_double result = log_gamma(p);
    if (q < 16) {
        result = sum(result, log_gamma(q));
        return sum(result, negated(log_gamma(s_hi, s_lo)));
    }
    scaled const p_over_q = normalized(p, 0.0) / q;
    auto const [r_hi, r_lo] = unscaled(p_over_q);
    auto const l1 = log1p_positive(r_hi, r_lo);
    auto const ls = log(normalized(s_hi, s_lo));
    auto const [h_hi, h_lo] = sd::two_sum(q, -0.5);
    result = sum(result, stirling_error(q));
    result = sum(result, negated(stirling_error(s_hi, s_lo)));
    result = sum(result, negated(mul({h_hi, h_lo}, l1)));
    result = sum(result, negated(mul({p, 0.0}, ls)));
    return sum(result, {p, 0.0});
}

} // namespace lever::special_functions::detail::extended

LEVER_FPA_PROTECTED_END
