// The beta function and the regularized incomplete beta functions with their inverses (DLMF chapter
// 5.12 and 8.17), approximate with a published bound (design/decisions.md S18):
//
//   lever::beta(a, b)           B(a, b) = Γ(a) Γ(b) / Γ(a + b)
//   lever::lbeta(a, b)          log B(a, b)
//   lever::ibeta(a, b, x)       Iₓ(a, b) = B(a, b)⁻¹ ∫₀ˣ t^(a−1) (1 − t)^(b−1) dt
//   lever::ibetac(a, b, x)      1 − Iₓ(a, b) = I_(1−x)(b, a)
//   lever::ibeta_inv(a, b, p)   the x with Iₓ(a, b) = p
//   lever::ibetac_inv(a, b, q)  the x with 1 − Iₓ(a, b) = q
//
// ibeta and ibetac are each accurate relatively, even where tiny: the smaller of the two is
// computed, the other is 1 minus it.
//
// Guarantee (charter §2.1): a forward error bound, in ulps of the exact value v (Goldberg's ulp of a
// real number):
//   double  |result − v| < 0.51 ulp(v): a measured bound, tested against mpmath on the reference
//           vectors (tests/special_functions), not proven, and claimed where it was measured: beta and lbeta for
//           a and b from 2^−40 to 2^40; ibeta and ibetac for a and b from 2^−30 to 2^20, x anywhere
//           in (0, 1), its tails down to 2^−60 and up to 1 − 2^−53; the inverses for a and b up to
//           2^12 and probabilities down to 2^−600. The kernels compute in double-double, about 2^−60
//           relatively before the final rounding. Beyond these ranges, the results of the same
//           algorithms are not measured: the continued fraction takes milliseconds for parameters
//           of 2^40, and overflows (NaN) beyond about 2^500. For lbeta, |result − v| < 0.51 ulp(v) or
//           |result − v| < 2^−70: near the curve B(a, b) = 1, where log B vanishes, the result is
//           accurate in absolute value only (like lgamma near its zeros); lbeta(1, b) = −log b is
//           correctly rounded;
//   float   |result − v| < (1/2 + 2^−28) ulp(v): the double result rounded once to float, which the
//           double bound implies; for lbeta, the double bound plus that rounding: |result − v| <
//           (1/2 + 2^−28) ulp(v) + 2^−70.
// Same bits for the same build (charter R1); from one compiler, platform or option set to another,
// the same result up to the bound (R3). Constexpr, but some arguments take more constant-evaluation
// steps than the default limits of Clang (2^20: -fconstexpr-steps) and MSVC (/constexpr:steps) allow:
// up to 16 million of Clang's steps for an inverse, a million for I and 1 − I.
// Exceptional values, and a NaN argument gives a NaN:
//   NaN outside the domain a, b > 0 (x, p, q in [0, 1]);
//   beta(a, +∞) = beta(+∞, b) = +0, lbeta(a, +∞) = lbeta(+∞, b) = −∞; beta(1, b) = 1/b;
//   I₀ = 0, I₁ = 1; Iₓ(+∞, b) = 0 and Iₓ(a, +∞) = 1 for 0 < x < 1, NaN for a = b = +∞;
//   ibeta_inv(a, b, 0) = 0, ibeta_inv(a, b, 1) = 1; ibetac_inv(a, b, 0) = 1, ibetac_inv(a, b, 1) =
//   0; the inverses are NaN for an infinite a or b.
// Method: the prefix xᵃ (1 − x)ᵇ / B(a, b) by Loader's decomposition when a, b > 2 (a generalized
// binomial), otherwise directly, log B in double-double without cancellation; then the continued
// fraction of Iₓ(a, b) (Lentz, in double-double) for x < (a + 1)/(a + b + 2), that of I_(1−x)(b, a)
// otherwise. When the value found exceeds 1/2 with a small parameter, the other side is
// proportional to it (1 − v would lose its digits): a formula of its own, as for the incomplete gamma
// function. The inverses: Newton's method on the logarithm of the smaller side, bracketed, in the
// variable u = x or 1 − x that stays below 1/2, the last step in double-double.
// Cost (measured with Apple Clang 21, -O2, x86-64 without FMA): 0.3 to 1.3 µs for beta and lbeta, 6
// µs for ibeta and ibetac with parameters of a few units, 16 µs with hundreds, 55 to 135 µs for the
// inverses; more for larger parameters (the continued fraction takes more terms).
// Wide contracts, noexcept; like the elementary functions, they refuse to run in an environment that
// flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point exception flags are not
// part of the guarantee. Only float and double, all arguments of one type.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/special_functions/detail/extended.hpp>
#include <lever/notions/special_functions/detail/loader.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>
#include <lever/notions/special_functions/incomplete_gamma.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail {

// xᵃ yᵇ / B(a, b), y = 1 − x (in double-double), with its exponent apart.
constexpr xd::scaled beta_prefix(double a, double b, double x, double_double y) noexcept {
    if (a > 2 && b > 2) { // Loader: √(ab/(2πn)) e^(δ(n) − δ(a) − δ(b) − bd0(a, nx) − bd0(b, ny))
        auto const [n_hi, n_lo] = two_sum(a, b);
        double_double const nx = xd::mul({n_hi, n_lo}, {x, 0.0});
        double_double const ny = xd::mul({n_hi, n_lo}, y);
        double_double e = xd::stirling_error(n_hi, n_lo);
        e = xd::sum(e, xd::negated(xd::stirling_error(a)));
        e = xd::sum(e, xd::negated(xd::stirling_error(b)));
        e = xd::sum(e, xd::negated(xd::deviance(a, nx.hi, nx.lo)));
        e = xd::sum(e, xd::negated(xd::deviance(b, ny.hi, ny.lo)));
        if (!(e.hi > -1500)) {
            return xd::scaled_zero;
        }
        xd::scaled const factor = xd::multiply(
            xd::sqrt(xd::quotient(xd::multiply(xd::normalized(a, 0.0), xd::normalized(b, 0.0)), xd::normalized(n_hi, n_lo))),
            xd::normalized(inv_sqrt_two_pi_hi, inv_sqrt_two_pi_lo));
        return xd::multiply(xd::exp_scaled(e.hi, e.lo), factor);
    }
    // a log x + b log y − log B(a, b)
    double_double l = xd::mul({a, 0.0}, xd::log_precise(x));
    double_double const ly = xd::log(xd::normalized(y.hi, y.lo));
    l = xd::sum(l, xd::mul({b, 0.0}, ly));
    l = xd::sum(l, xd::negated(xd::log_beta(a, b)));
    if (!(l.hi > -1500)) {
        return xd::scaled_zero;
    }
    return xd::exp_scaled(l.hi, l.lo);
}

// h with Iₓ(a, b) = prefix · h / a: the continued fraction
//     1/(1 + d₁/(1 + d₂/(1 + …))),  d_(2m+1) = −(a + m)(a + b + m) x / ((a + 2m)(a + 2m + 1)),
//                                   d_(2m)   = m (b − m) x / ((a + 2m − 1)(a + 2m)),
// by Lentz's algorithm, in double-double (x = x_hi + x_lo).
constexpr double_double beta_fraction(double a, double b, double_double x) noexcept {
    constexpr double tiny = 0x1p-900;
    auto const fix = [](double_double v) { return xd::magnitude(v.hi) < tiny ? double_double{tiny, 0.0} : v; };
    auto const [ab_hi, ab_lo] = two_sum(a, b);
    double_double const ab{ab_hi, ab_lo};
    auto const [a1_hi, a1_lo] = two_sum(a, 1.0);
    double_double c{1.0, 0.0};
    double_double d = fix(xd::sum({1.0, 0.0}, xd::divide(xd::mul(ab, x), {-a1_hi, -a1_lo})));
    d = xd::divide({1.0, 0.0}, d);
    double_double h = d;
    for (int m = 1; m < 10000000; ++m) {
        double const md = static_cast<double>(m);
        auto const [p_hi, p_lo] = two_sum(a, static_cast<double>(2 * m - 1)); // a + 2m − 1
        auto const [q_hi, q_lo] = two_sum(a, static_cast<double>(2 * m));     // a + 2m
        auto const [r_hi, r_lo] = two_sum(a, static_cast<double>(2 * m + 1)); // a + 2m + 1
        auto const [bm_hi, bm_lo] = two_sum(b, -md);                          // b − m
        double_double const even =
            xd::divide(xd::mul(xd::mul({md, 0.0}, {bm_hi, bm_lo}), x), xd::mul({p_hi, p_lo}, {q_hi, q_lo}));
        d = xd::divide({1.0, 0.0}, fix(xd::sum({1.0, 0.0}, xd::mul(even, d))));
        c = fix(xd::sum({1.0, 0.0}, xd::divide(even, c)));
        h = xd::mul(h, xd::mul(d, c));
        auto const [am_hi, am_lo] = two_sum(a, md);      // a + m
        double_double const abm = xd::sum(ab, {md, 0.0}); // a + b + m
        double_double const odd =
            xd::divide(xd::mul(xd::mul({-am_hi, -am_lo}, abm), x), xd::mul({q_hi, q_lo}, {r_hi, r_lo}));
        d = xd::divide({1.0, 0.0}, fix(xd::sum({1.0, 0.0}, xd::mul(odd, d))));
        c = fix(xd::sum({1.0, 0.0}, xd::divide(odd, c)));
        double_double const delta = xd::mul(d, c);
        h = xd::mul(h, delta);
        if (xd::magnitude((delta.hi - 1.0) + delta.lo) < 0x1p-80) {
            break;
        }
    }
    return h;
}

// lgamma(t) − lgamma(t + s), 0 < s ≤ 1/4, t > 0, in double-double, accurate relatively to s: the
// recurrence up to u = t + n ≥ 16 (terms log1p(s/(t + i))), then Stirling, lgamma(u) − lgamma(u + s)
// = −(u − 1/2) log1p(s/u) − s (log(u + s) − 1) − (δ(u + s) − δ(u)), δ(u + s) − δ(u) term by term (the
// first exactly: −s / (12 u (u + s))).
constexpr double_double log_gamma_ratio(double s, double t) noexcept {
    double_double result{0.0, 0.0};
    int n = 0;
    if (t < 16) {
        n = 16 - static_cast<int>(t);
        for (int i = 0; i < n; ++i) { // + log1p(s/(t + i))
            auto const [f_hi, f_lo] = two_sum(t, static_cast<double>(i));
            double_double const r = xd::divide({s, 0.0}, {f_hi, f_lo});
            result = xd::sum(result, xd::log1p_positive(r.hi, r.lo));
        }
    }
    auto const [u_hi, u_lo] = two_sum(t, static_cast<double>(n));
    double_double const u{u_hi, u_lo};
    double_double const r = xd::divide({s, 0.0}, u);
    double_double const l1 = xd::log1p_positive(r.hi, r.lo);
    double_double const uh = xd::sum(u, {-0.5, 0.0});
    result = xd::sum(result, xd::negated(xd::mul(uh, l1)));
    double_double const us = xd::sum(u, {s, 0.0});
    double_double const lus = xd::log(xd::normalized(us.hi, us.lo));
    result = xd::sum(result, xd::negated(xd::mul({s, 0.0}, xd::sum(lus, {-1.0, 0.0}))));
    // δ(u + s) − δ(u) = Σ_k c_k (u + s)^(1−2k) − c_k u^(1−2k)
    double_double const first = xd::divide(xd::mul({s, 0.0}, {one_twelfth_hi, one_twelfth_lo}), xd::mul(u, us));
    double rest = 0;
    constexpr int terms = static_cast<int>(sizeof(stirling) / sizeof(stirling[0]));
    double const w = 1.0 / (u.hi * u.hi);
    double power = 1.0 / u.hi; // u^(1−2k)
    for (int k = 2; k <= terms; ++k) {
        power = power * w;
        double const m = static_cast<double>(1 - 2 * k);
        rest = rest + stirling[k - 1] * power * elementary_functions::detail::expm1(m * log1p_of(r.hi));
    }
    // −(δ(u + s) − δ(u)) = first − rest
    result = xd::sum(result, first);
    return xd::sum(result, {-rest, 0.0});
}

// T = Σ_{j≥1} (1 − t)_j z^j / (j! (s + j)), in double-double, z = z_hi + z_lo.
constexpr double_double beta_small_series(double s, double t, double_double z) noexcept {
    double_double term{1.0, 0.0}, total{0.0, 0.0};
    double const peak = t * z.hi;
    for (int j = 1; j < 100000; ++j) {
        double const jd = static_cast<double>(j);
        auto const [c_hi, c_lo] = two_sum(jd, -t); // j − t
        term = xd::mul(term, xd::divide(xd::mul({c_hi, c_lo}, z), {jd, 0.0}));
        auto const [d_hi, d_lo] = two_sum(s, jd);
        double_double const addend = xd::divide(term, {d_hi, d_lo});
        total = xd::sum(total, addend);
        if (jd > peak && xd::magnitude(addend.hi) <= xd::magnitude(total.hi) * 0x1p-80) {
            break;
        }
    }
    return total;
}

// 1 − I_z(s, t), s ≤ 1/4, z ≤ 3/4, t z ≤ 8 (z = z_hi + z_lo): as for the incomplete gamma function,
//     1 − I = −expm1(L) − u s T,   L = s log z − log(s B(s, t)),  u = e^L,
// log(s B(s, t)) = lgamma(1 + s) + lgamma(t) − lgamma(s + t): everything is proportional to s.
constexpr xd::scaled beta_small_complement(double s, double t, double_double z) noexcept {
    double_double const lsb = xd::sum(lgamma1p_small(s), log_gamma_ratio(s, t));
    double_double const lz = xd::log(xd::normalized(z.hi, z.lo));
    double_double const l = xd::sum(xd::mul({s, 0.0}, lz), xd::negated(lsb));
    double_double first{1.0, 0.0}, u{0.0, 0.0};
    if (l.hi < -40) {
        u = xd::unscaled(xd::exp_scaled(l.hi, l.lo));
        first = xd::sum({1.0, 0.0}, xd::negated(u));
    } else {
        auto const [m_hi, m_lo] = xd::expm1_double_double(l.hi, l.lo);
        first = {-m_hi, -m_lo};
        u = xd::sum({m_hi, m_lo}, {1.0, 0.0});
    }
    double_double const second = xd::mul(xd::mul(u, {s, 0.0}), beta_small_series(s, t, z));
    return xd::to_scaled(xd::sum(first, xd::negated(second)));
}

struct incomplete_beta_result {
    xd::scaled value;
    bool complement; // value is 1 − Iₓ (otherwise Iₓ)
};

// a, b > 0 finite, 0 < x < 1.
constexpr incomplete_beta_result incomplete_beta(double a, double b, double x) noexcept {
    auto const [y_hi, y_lo] = two_sum(1.0, -x); // 1 − x, exact
    xd::scaled const prefix = beta_prefix(a, b, x, {y_hi, y_lo});
    if (prefix.hi == 0) {
        // A zero prefix: the smaller of the two is zero; which one? The one on the side of x.
        bool const lower = x < a / (a + b);
        return {xd::scaled_zero, !lower};
    }
    // The fraction of Iₓ(a, b) below the switching point, of I_(1−x)(b, a) beyond; when the value
    // found exceeds 1/2 (a tiny parameter: the other side is proportional to it, and 1 − v would lose
    // its digits), the other side directly; its fraction still converges, more slowly.
    bool const below = x < (a + 1.0) / ((a + b) + 2.0);
    xd::scaled v{};
    if (below) {
        double_double const h = beta_fraction(a, b, {x, 0.0});
        v = xd::multiply(prefix, xd::normalized(h.hi, h.lo)) / a;
    } else {
        double_double const h = beta_fraction(b, a, {y_hi, y_lo});
        v = xd::multiply(prefix, xd::normalized(h.hi, h.lo)) / b;
    }
    if (v.hi == 0 || v.e < -1) { // v < 1/2 (hi in [1, 2))
        return {v, !below};
    }
    // The other side is 1 − I_z(s, t), (s, t, z) = (a, b, x) when v = Iₓ(a, b), (b, a, 1 − x) otherwise.
    double const s = below ? a : b, t = below ? b : a;
    double_double const z = below ? double_double{x, 0.0} : double_double{y_hi, y_lo};
    if (s <= 0.25 && z.hi <= 0.75 && t * z.hi <= 8) {
        return {beta_small_complement(s, t, z), below};
    }
    return {v, !below}; // 1 − v: accurate enough here
}

constexpr bool incomplete_beta_special(double a, double b, double x, bool complement, double& result) noexcept {
    if (is_nan(a) || is_nan(b) || is_nan(x)) {
        result = propagate(is_nan(a) ? a : b, x);
    } else if (!(a > 0) || !(b > 0) || !(x >= 0 && x <= 1) || (a == infinity && b == infinity)) {
        result = quiet_nan;
    } else if (x == 0 || (a == infinity && x < 1)) {
        result = complement ? 1.0 : 0.0;
    } else if (x == 1 || b == infinity) {
        result = complement ? 0.0 : 1.0;
    } else {
        return false;
    }
    return true;
}

// ---- Inverses ------------------------------------------------------------------------------------
//
// The x with Iₓ(a, b) = p (or 1 − Iₓ(a, b) = q). The variable u = x when the solution is ≤ 1/2 (p ≤
// I_(1/2)), otherwise u = 1 − x with the parameters exchanged (Iₓ(a, b) = 1 − I_(1−x)(b, a)): u stays
// small, hence accurate. Then, as for the incomplete gamma function: Newton's method, bracketed, on
// log F(u) on the smaller side, slope u f(u)/F(u) = prefix/((1 − u) F), the step on u itself, the
// last step in double-double; in the lower tail of a small parameter s: log I = s log u − log(s B) +
// log1p(s T), with an absolute error proportional to s.

constexpr double lbeta_double(double a, double b) noexcept {
    auto const [hi, lo] = xd::log_beta(a, b);
    return hi + lo;
}

// I_(1/2)(a, b) and 1 − I_(1/2)(a, b), each computed on its side (to place the solution without
// forming 1 − p, which is 1 for a tiny p).
struct beta_halves {
    double lower, upper;
};

constexpr beta_halves ibeta_halves(double a, double b) noexcept {
    auto const [v, complement] = incomplete_beta(a, b, 0.5);
    double const direct = xd::rounded(v), other = one_minus(v);
    return complement ? beta_halves{other, direct} : beta_halves{direct, other};
}

// log Iᵤ(s, t), s ≤ 1/4, u ≤ 3/4, t u ≤ 8.
constexpr double_double log_ibeta_small(double s, double t, double u) noexcept {
    double_double const lsb = xd::sum(lgamma1p_small(s), log_gamma_ratio(s, t));
    double_double const st = xd::mul({s, 0.0}, beta_small_series(s, t, {u, 0.0})); // in (−1, ∞)
    double_double l1{};
    if (st.hi >= 0) {
        l1 = xd::log1p_positive(st.hi, st.lo);
    } else {
        auto const [h, lo] = xd::log1p_negative(st.hi);
        l1 = {h, lo + st.lo / (1.0 + st.hi)};
    }
    double_double result = xd::mul({s, 0.0}, xd::log_precise(u));
    result = xd::sum(result, xd::negated(lsb));
    return xd::sum(result, l1);
}

// log F(u) and the slope u f(u)/F(u), F = Iᵤ(a, b) (or 1 − Iᵤ when upper).
constexpr side_log beta_side(double a, double b, double u, bool upper) noexcept {
    auto const [y_hi, y_lo] = two_sum(1.0, -u);
    xd::scaled const density = xd::quotient(beta_prefix(a, b, u, {y_hi, y_lo}), xd::normalized(y_hi, y_lo)); // u f(u)
    if (!upper && a <= 0.25 && u <= 0.75 && b * u <= 8) {
        double_double const l = log_ibeta_small(a, b, u);
        return {l, xd::rounded(xd::quotient(density, xd::exp_scaled(l.hi, l.lo)))};
    }
    auto const [v, complement] = incomplete_beta(a, b, u);
    xd::scaled const value = complement == upper ? v : one_minus_scaled(v);
    if (value.hi == 0) {
        return {{-infinity, 0.0}, infinity};
    }
    return {xd::log(value), density.hi == 0 ? 0.0 : xd::rounded(xd::quotient(density, value))};
}

// u in (0, 1/2] with F(u) = t, F = Iᵤ(a, b) or 1 − Iᵤ(a, b) (upper), in double-double.
constexpr double_double beta_inverse_u(double a, double b, double t, bool upper) noexcept {
    auto const [lt_hi, lt_lo] = xd::log_precise(t);
    // The start: the lower tail Iᵤ ≈ uᵃ/(a B) when it gives u < 1/2, otherwise 1/4.
    double u = 0.25;
    if (!upper) {
        double const l = (log_of(t) + log_of(a) + lbeta_double(a, b)) / a;
        if (l < log_of(0.5)) {
            u = l < -744 ? 0x1p-1074 : exp_of(l);
        }
    }
    double low = 0, high = 0.5;
    for (int iteration = 0; iteration < 300; ++iteration) {
        auto const [l, slope] = beta_side(a, b, u, upper);
        double const g = l.hi == -infinity ? -infinity : (l.hi - lt_hi) + (l.lo - lt_lo);
        double const s = upper ? -slope : slope;
        if (g == 0) {
            return {u, 0.0};
        }
        bool const too_far = upper ? g < 0 : g > 0; // u too large (I increases with u, 1 − I decreases)
        if (too_far) {
            high = u;
        } else {
            low = u;
        }
        double const delta = s != 0 && xd::is_finite(s) && xd::is_finite(g) ? g / s : (too_far ? 4.0 : -4.0);
        double next = xd::magnitude(delta) < 0x1p-20 ? u - u * delta : u * exp_of(-delta);
        if (xd::magnitude(delta) < 0x1p-56 || next == u) {
            auto const [m, m_error] = two_product(u, delta);
            auto const [r, r_error] = two_sum(u, -m);
            return fast_two_sum(r, r_error - m_error);
        }
        if (!(next > low && (next < high || (next == 0.5 && high == 0.5)))) { // 1/2 itself is allowed
            next = low > 0 ? exp_of((log_of(low) + log_of(high)) * 0.5) : high * 0x1.2c1599b2a5cb3p-6; // e^−4
        }
        if (!(next > 0)) {
            if (high <= 0x1p-1074) {
                return {0.0, 0.0};
            }
            next = 0x1p-1074;
        }
        u = next;
    }
    return {u, 0.0};
}

// The x with Iₓ(a, b) = p (complement: 1 − Iₓ(a, b) = p), p in (0, 1).
constexpr double beta_inverse(double a, double b, double p, bool complement) noexcept {
    auto const [half_lower, half_upper] = ibeta_halves(a, b);
    bool const in_x = complement ? p >= half_upper : p <= half_lower; // a solution x ≤ 1/2
    bool const minority_upper = complement ? p <= 0.5 : p > 0.5;     // the side 1 − I is the smaller
    double const t = p <= 0.5 ? p : 1.0 - p;                          // exact
    if (in_x) {
        auto const [hi, lo] = beta_inverse_u(a, b, t, minority_upper);
        return hi + lo;
    }
    // u = 1 − x, the parameters exchanged: Iₓ(a, b) = 1 − Iᵤ(b, a), the sides exchange.
    auto const [hi, lo] = beta_inverse_u(b, a, t, !minority_upper);
    auto const [r, r_error] = two_sum(1.0, -hi);
    return r + (r_error - lo);
}

constexpr bool beta_inverse_special(double a, double b, double p, double& result) noexcept {
    if (is_nan(a) || is_nan(b) || is_nan(p)) {
        result = propagate(is_nan(a) ? a : b, p);
    } else if (!(a > 0) || !(b > 0) || a == infinity || b == infinity || !(p >= 0 && p <= 1)) {
        result = quiet_nan;
    } else {
        return false;
    }
    return true;
}

// ---- The functions -------------------------------------------------------------------------------

constexpr double lbeta(double a, double b) noexcept {
    if (is_nan(a) || is_nan(b)) {
        return propagate(a, b);
    }
    if (!(a > 0) || !(b > 0)) {
        return quiet_nan;
    }
    if (a == infinity || b == infinity) {
        return -infinity;
    }
    if (a == 1 || b == 1) { // B(1, b) = 1/b
        return -log_of(a == 1 ? b : a);
    }
    auto const [hi, lo] = xd::log_beta(a, b);
    return hi + lo;
}

constexpr double beta(double a, double b) noexcept {
    if (is_nan(a) || is_nan(b)) {
        return propagate(a, b);
    }
    if (!(a > 0) || !(b > 0)) {
        return quiet_nan;
    }
    if (a == infinity || b == infinity) {
        return 0.0;
    }
    if (a == 1 || b == 1) {
        double const c = a == 1 ? b : a;
        return c <= 0x1p-1024 ? infinity : 1.0 / c; // written out: an overflow is no constant expression
    }
    auto const [hi, lo] = xd::log_beta(a, b);
    if (hi > 1400) {
        return infinity;
    }
    if (hi < -1500) {
        return 0.0;
    }
    return xd::rounded(xd::exp_scaled(hi, lo));
}

constexpr double ibeta(double a, double b, double x) noexcept {
    double edge = 0;
    if (incomplete_beta_special(a, b, x, false, edge)) {
        return edge;
    }
    auto const [value, complement] = incomplete_beta(a, b, x);
    return complement ? one_minus(value) : xd::rounded(value);
}

constexpr double ibetac(double a, double b, double x) noexcept {
    double edge = 0;
    if (incomplete_beta_special(a, b, x, true, edge)) {
        return edge;
    }
    auto const [value, complement] = incomplete_beta(a, b, x);
    return complement ? xd::rounded(value) : one_minus(value);
}

constexpr double ibeta_inv(double a, double b, double p) noexcept {
    double edge = 0;
    if (beta_inverse_special(a, b, p, edge)) {
        return edge;
    }
    if (p == 0 || p == 1) {
        return p;
    }
    return beta_inverse(a, b, p, false);
}

constexpr double ibetac_inv(double a, double b, double q) noexcept {
    double edge = 0;
    if (beta_inverse_special(a, b, q, edge)) {
        return edge;
    }
    if (q == 0 || q == 1) {
        return 1.0 - q;
    }
    return beta_inverse(a, b, q, true);
}

} // namespace lever::special_functions::detail

namespace lever {

// B(a, b) (the bound and the exceptional values: the top of this file).
constexpr double beta(double a, double b, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::beta(a, b);
}
constexpr float beta(float a, float b, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::beta(static_cast<double>(a), static_cast<double>(b)));
}

// log B(a, b).
constexpr double lbeta(double a, double b, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::lbeta(a, b);
}
constexpr float lbeta(float a, float b, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::lbeta(static_cast<double>(a), static_cast<double>(b)));
}

// Iₓ(a, b).
constexpr double ibeta(double a, double b, double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::ibeta(a, b, x);
}
constexpr float ibeta(float a, float b, float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(
        special_functions::detail::ibeta(static_cast<double>(a), static_cast<double>(b), static_cast<double>(x)));
}

// 1 − Iₓ(a, b).
constexpr double ibetac(double a, double b, double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::ibetac(a, b, x);
}
constexpr float ibetac(float a, float b, float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(
        special_functions::detail::ibetac(static_cast<double>(a), static_cast<double>(b), static_cast<double>(x)));
}

// The x with Iₓ(a, b) = p.
constexpr double ibeta_inv(double a, double b, double p, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::ibeta_inv(a, b, p);
}
constexpr float ibeta_inv(float a, float b, float p, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(
        special_functions::detail::ibeta_inv(static_cast<double>(a), static_cast<double>(b), static_cast<double>(p)));
}

// The x with 1 − Iₓ(a, b) = q.
constexpr double ibetac_inv(double a, double b, double q, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::ibetac_inv(a, b, q);
}
constexpr float ibetac_inv(float a, float b, float q, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(
        special_functions::detail::ibetac_inv(static_cast<double>(a), static_cast<double>(b), static_cast<double>(q)));
}

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class... T, class beta_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void beta(T...) = delete;
template <class... T, class lbeta_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void lbeta(T...) = delete;
template <class... T, class ibeta_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void ibeta(T...) = delete;
template <class... T, class ibetac_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void ibetac(T...) = delete;
template <class... T, class ibeta_inv_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void ibeta_inv(T...) = delete;
template <class... T, class ibetac_inv_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void ibetac_inv(T...) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
