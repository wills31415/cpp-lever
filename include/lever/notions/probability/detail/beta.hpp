// The means of the laws built on the incomplete beta function at a double-double argument (Student's
// t law, Fisher's F law): I_x(a, b) with x and 1 − x both in double-double, the inverse giving both,
// and the logarithm of the prefix x^a (1 − x)^b / B(a, b). No public guarantee of their own
// (design/decisions.md S24); the bounds are those the laws publish.
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/special_functions/beta.hpp>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::detail {
namespace fpa = floating_point_arithmetic;

// I_x(a, b) on its smaller side at x = x_hi + x_lo, y = 1 − x = y_hi + y_lo, both in double-double:
// evaluated at the smaller of the high parts, then corrected to the first order (dI/dx = x^(a−1)
// y^(b−1)/B(a, b); the second order is negligible).
constexpr sd::incomplete_beta_result incomplete_beta_dd(double a, double b, double_double x, double_double y) noexcept {
    bool const in_x = x.hi <= y.hi;
    double const s = in_x ? a : b;
    double const t = in_x ? b : a;
    double_double const u = in_x ? x : y;
    auto [value, complement] = sd::incomplete_beta(s, t, u.hi); // I_u(s, t), at the point u_hi
    if (u.lo != 0 && value.hi != 0) {
        auto const [w_hi, w_lo] = sd::two_sum(1.0, -u.hi);
        scaled const density =
            xd::quotient(xd::quotient(sd::beta_prefix(s, t, u.hi, {w_hi, w_lo}), xd::normalized(u.hi, 0.0)), xd::normalized(w_hi, w_lo));
        double const r = xd::rounded(xd::quotient(xd::multiply(density, xd::normalized(magnitude(u.lo), 0.0)), value));
        double const signed_r = (u.lo > 0) != complement ? r : -r; // dI/du = f, d(1 − I)/du = −f
        auto const [c_hi, c_lo] = sd::two_sum(1.0, signed_r);
        value = value * xd::normalized(c_hi, c_lo);
    }
    return {value, in_x ? complement : !complement}; // I_x(a, b) = 1 − I_y(b, a)
}

// x and y = 1 − x, both in double-double, with I_x(a, b) = p (complement: 1 − I_x(a, b) = p), p in
// (0, 1): the smaller is accurate to its rounding, the other is 1 minus it.
struct beta_solution {
    double_double x, y;
};

constexpr beta_solution beta_inverse_xy(double a, double b, double p, bool complement) noexcept {
    auto const [half_lower, half_upper] = sd::ibeta_halves(a, b);
    bool const in_x = complement ? p >= half_upper : p <= half_lower;
    bool const minority_upper = complement ? p <= 0.5 : p > 0.5;
    double const t = p <= 0.5 ? p : 1.0 - p;
    double_double const u = in_x ? sd::beta_inverse_u(a, b, t, minority_upper) : sd::beta_inverse_u(b, a, t, !minority_upper);
    auto const [r, r_error] = sd::two_sum(1.0, -u.hi);
    auto const [w_hi, w_lo] = sd::fast_two_sum(r, r_error - u.lo);
    double_double const w{w_hi, w_lo};
    if (in_x) {
        return {u, w};
    }
    return {w, u};
}

// log(s B(s, t)), s, t > 0, in double-double: for s ≤ 1/4, log Γ(1 + s) + log Γ(t) − log Γ(t + s) by
// the series of the first and the ratio of the others, accurate relatively to s (log s + log B(s, t)
// cancels: about 2^−63 absolutely, which the tails of the quantiles divide by s).
constexpr double_double log_shape_beta(double s, double t) noexcept {
    if (s <= 0.25) {
        return xd::sum(sd::lgamma1p_small(s), sd::log_gamma_ratio(s, t));
    }
    return xd::sum(xd::log_precise(s), xd::log_beta(s, t));
}

// log(x^a y^b / B(a, b)), x and y = 1 − x both in double-double: Loader's decomposition when a, b > 2
// (nx and ny in double-double), otherwise a log x + b log y − log B(a, b).
constexpr double_double beta_log_prefix(double a, double b, double_double x, double_double y) noexcept {
    if (a > 2 && b > 2) {
        auto const [n_hi, n_lo] = sd::two_sum(a, b);
        double_double const nx = xd::mul({n_hi, n_lo}, x);
        double_double const ny = xd::mul({n_hi, n_lo}, y);
        double_double e = xd::stirling_error(n_hi, n_lo);
        e = xd::sum(e, xd::negated(xd::stirling_error(a)));
        e = xd::sum(e, xd::negated(xd::stirling_error(b)));
        e = xd::sum(e, xd::negated(xd::deviance(a, nx.hi, nx.lo)));
        e = xd::sum(e, xd::negated(xd::deviance(b, ny.hi, ny.lo)));
        // + ½ (log a + log b − log n) − ½ log 2π
        double_double f = xd::sum(xd::log_precise(a), xd::log_precise(b));
        f = xd::sum(f, xd::negated(xd::log(xd::normalized(n_hi, n_lo))));
        e = xd::sum(e, {fpa::detail::unfused_mul(f.hi, 0.5), fpa::detail::unfused_mul(f.lo, 0.5)});
        return xd::sum(e, {-half_log_2pi_hi, -half_log_2pi_lo});
    }
    double_double l = xd::mul({a, 0.0}, xd::log(xd::normalized(x.hi, x.lo)));
    l = xd::sum(l, xd::mul({b, 0.0}, xd::log(xd::normalized(y.hi, y.lo))));
    return xd::sum(l, xd::negated(xd::log_beta(a, b)));
}

} // namespace lever::probability::detail

LEVER_FPA_PROTECTED_END
