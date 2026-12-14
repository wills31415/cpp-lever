// The Gaussian means of the normal law: the reduced form (x − μ)/σ in double-double, erfc(w)/2 of a
// double-double argument rounded once, Φ⁻¹ in double-double, μ + σ x rounded once. No public
// guarantee of their own (design/decisions.md S23); the bounds are those the normal law publishes.
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/special_functions/detail/error_function_tables.hpp>
#include <lever/notions/special_functions/error_function.hpp>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::detail {
namespace fpa = floating_point_arithmetic;

inline constexpr double inv_sqrt2_hi = 0x1.6a09e667f3bcdp-1, inv_sqrt2_lo = -0x1.bdd3413b26456p-55; // 1/√2
inline constexpr double sqrt2_hi = 0x1.6a09e667f3bcdp+0, sqrt2_lo = -0x1.bdd3413b26456p-54;         // √2
inline constexpr double normal_entropy_hi = 0x1.6b3f8e4325f5ap+0, normal_entropy_lo = 0x1.4d252f2400510p-54; // (1 + log 2π)/2

// z = (x − μ)/σ in double-double, σ > 0: ±∞ when |z| > 2^600, 0 when |z| < 2^−600 (without effect
// on any function of the law).
constexpr double_double standardize(double x, double mu, double sigma) noexcept {
    namespace fp = fpa::detail;
    if (!is_finite(x)) {
        return {x, 0.0}; // ±∞, NaN
    }
    auto [n, n_error] = sd::two_sum(x, -mu);
    int doubled = 0;
    if (!is_finite(n)) { // on the halves
        auto const [h, h_error] = sd::two_sum(fp::unfused_mul(x, 0.5), -fp::unfused_mul(mu, 0.5));
        n = h;
        n_error = h_error;
        doubled = 1;
    }
    if (n == 0) {
        return {0.0, 0.0};
    }
    bool const negative = n < 0;
    double const a = negative ? -n : n;
    double const a_error = negative ? -n_error : n_error;
    int const e = xd::exponent_of(a) + doubled - xd::exponent_of(sigma);
    if (e > 600) {
        return {negative ? -infinity : infinity, 0.0};
    }
    if (e < -600) {
        return {0.0, 0.0};
    }
    scaled q = xd::normalized(a, a_error) / sigma;
    q.e += doubled;
    auto const [hi, lo] = xd::unscaled(q);
    return negative ? double_double{-hi, -lo} : double_double{hi, lo};
}

// erfc(w)/2, w = w_hi + w_lo, rounded once. erfc(w_hi + w_lo) = erfc(w_hi) (1 − w_lo (2/√π) / F(w_hi))
// to the first order, F(x) = e^(x²) erfc(x) (the second order is below 2^−90 relatively).
constexpr double half_erfc(double w_hi, double w_lo) noexcept {
    namespace fp = fpa::detail;
    if (is_nan(w_hi)) {
        return w_hi;
    }
    if (w_hi >= 28.0) { // erfc(28) < 2^−1100
        return 0.0;
    }
    if (w_hi <= -6.0) { // 1 − erfc(6)/2 rounds to 1
        return 1.0;
    }
    double const aw = magnitude(w_hi);
    if (aw < 0.25) {
        if (aw < 0x1p-900) {
            return 0.5;
        }
        auto const [e_hi, e_lo] = sd::erf_small(w_hi);
        double const derivative = fp::unfused_mul(fp::unfused_mul(w_lo, sd::two_over_sqrt_pi_hi), 1.0 - fp::unfused_mul(w_hi, w_hi));
        auto const [s, s_error] = sd::two_sum(0.5, -fp::unfused_mul(e_hi, 0.5));
        return s + (s_error - fp::unfused_mul(e_lo + derivative, 0.5));
    }
    double const shift = w_hi > 0 ? w_lo : -w_lo; // erfc(aw + shift)
    auto const [hi, lo, e] = sd::erfc_scaled(aw);
    auto const [f_hi, f_lo] = sd::erfc_factor(aw);
    double const correction = fp::unfused_mul(shift, sd::two_over_sqrt_pi_hi) / f_hi;
    scaled const half{hi, lo - fp::unfused_mul(hi + lo, correction), e - 1}; // hi + lo: the pair is not normalized
    if (w_hi > 0) {
        return xd::rounded(half);
    }
    auto const [c_hi, c_lo] = xd::unscaled(half); // ≥ 2^−57: normal
    auto const [s, s_error] = sd::two_sum(1.0, -c_hi);
    return s + (s_error - c_lo);
}

// Φ⁻¹(p), p in (0, 1), in double-double: w = erfc⁻¹(2q), q = min(p, 1 − p) (1 − p exact for p ≥ 1/2),
// corrected by a Newton step on erfc(w)/2 = q with an accurate residual, then Φ⁻¹(q) = −√2 w.
constexpr double_double standard_quantile(double p) noexcept {
    namespace fp = fpa::detail;
    bool const upper = p > 0.5;
    double const q = upper ? 1.0 - p : p;
    if (q == 0.5) {
        return {0.0, 0.0};
    }
    double const w = sd::erfc_inv(2.0 * q); // > 0
    double delta = 0;
    if (w < 0.25) { // q > 0.36: the residual (1/2 − q) − erf(w)/2
        auto const [e_hi, e_lo] = sd::erf_small(w);
        double const r = ((0.5 - q) - fp::unfused_mul(e_hi, 0.5)) - fp::unfused_mul(e_lo, 0.5); // the first difference is exact
        delta = fp::unfused_mul(fp::unfused_mul(r, 2.0 * sd::half_sqrt_pi_hi), sd::exp_of(fp::unfused_mul(w, w)));
    } else { // ρ = erfc(w)/(2q) − 1, δ = (√π/2) F ρ/(1 + ρ)
        auto const [hi, lo, e] = sd::erfc_scaled(w);
        auto const [u_hi, u_lo] = xd::unscaled(scaled{hi, lo, e - 1} / q);
        auto const [s, s_error] = sd::two_sum(u_hi, -1.0);
        double const rho = s + (s_error + u_lo);
        auto const [f_hi, f_lo] = sd::erfc_factor(w);
        delta = fp::unfused_mul(fp::unfused_mul(sd::half_sqrt_pi_hi, f_hi), rho) / (1.0 + rho);
    }
    auto const [w_hi, w_lo] = sd::fast_two_sum(w, delta);
    auto const [m, m_error] = sd::two_product(w_hi, sqrt2_hi);
    auto const [x_hi, x_lo] = sd::fast_two_sum(m, m_error + (fp::unfused_mul(w_hi, sqrt2_lo) + fp::unfused_mul(w_lo, sqrt2_hi)));
    return upper ? double_double{x_hi, x_lo} : double_double{-x_hi, -x_lo};
}

// μ ± t rounded once, t > 0 with its exponent apart (beyond the doubles if need be).
constexpr double affine_scaled(double mu, bool negative, scaled t) noexcept {
    if (mu == 0) {
        double const r = xd::rounded(t);
        return negative ? -r : r;
    }
    // Near the overflow, computed at the scale 2^−k (exact both ways: the result is rounded once,
    // at a large scale).
    int const et = t.e;
    int const em = xd::exponent_of(magnitude(mu));
    int const k = (et > em ? et : em) - 1020;
    if (k > 0) {
        t.e -= k;
        mu = xd::scale(mu, -k);
    }
    auto const [t_hi, t_lo] = xd::unscaled(t);
    auto const [s, s_error] = sd::two_sum(mu, negative ? -t_hi : t_hi);
    double const y = s + (s_error + (negative ? -t_lo : t_lo));
    return k > 0 ? xd::scale(y, k) : y;
}

// μ + σ x rounded once, x a nonzero double-double.
constexpr double affine(double mu, double sigma, double x_hi, double x_lo) noexcept {
    bool const negative = x_hi < 0;
    return affine_scaled(mu, negative, xd::normalized(negative ? -x_hi : x_hi, negative ? -x_lo : x_lo) * xd::normalized(sigma, 0.0));
}

} // namespace lever::probability::detail

LEVER_FPA_PROTECTED_END
