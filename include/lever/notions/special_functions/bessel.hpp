// The modified Bessel function of the first kind (DLMF chapter 10.25), approximate with a published
// bound (design/decisions.md S18), named as std::cyl_bessel_i:
//
//   lever::cyl_bessel_i(ν, x)   I_ν(x) = Σ_k (x/2)^(2k + ν) / (k! Γ(k + ν + 1))
//
// Guarantee (charter §2.1): a forward error bound, in ulps of the exact value v (Goldberg's ulp of a
// real number):
//   double  |result − v| < 0.51 ulp(v): a measured bound, tested against mpmath on the reference
//           vectors (tests/special_functions), not proven, and claimed where it was measured: ν from 0 to 8192,
//           integers among them, x from 2^−30 to 2^11 and from ν/8 to 4ν, results from e^−700 to
//           e^700 (beyond: overflow and underflow, or not measured). The kernels compute in
//           double-double, about 2^−60 relatively before the final rounding;
//   float   |result − v| < (1/2 + 2^−28) ulp(v): the double result rounded once to float, which the
//           double bound implies.
// Same bits for the same build (charter R1); from one compiler, platform or option set to another,
// the same result up to the bound (R3). Constexpr, but some arguments take up to 100 000 of Clang's
// constant-evaluation steps, which MSVC's default limit (/constexpr:steps) may not allow.
// Domain: ν ≥ 0 and x ≥ 0; for an integer ν also ν < 0 (I_(−n) = I_n) and x < 0 (I_n(−x) =
// (−1)ⁿ I_n(x)); NaN elsewhere, and a NaN argument gives a NaN. Exceptional values: I_0(0) = 1,
// I_ν(0) = +0 (ν ≠ 0), I_ν(+∞) = +∞ (ν finite), I_∞(x) = +0 (x > 0, +∞ included, as in the old
// code); overflow gives +∞ and a result below the subnormals +0.
// Regimes (all in double-double, one final rounding):
// - ν ≥ 50: Debye's uniform expansion (DLMF 10.41.3), I_ν(νz) = e^(νη) Σ_k u_k(t)/ν^k / (√(2πν)
//   (1 + z²)^(1/4)), t = 1/√(1 + z²), η = √(1 + z²) + log(z/(1 + √(1 + z²))), 28 polynomials u_k
//   generated exactly;
// - otherwise, x ≥ max(60, ν²/2): Hankel's expansion, e^x/√(2πx) Σ_k (−1)^k a_k(ν)/x^k (the omitted
//   exponentially small term is below e^(−2x) relatively);
// - otherwise: the power series, positive terms (no cancellation), the sum with its exponent apart
//   (it exceeds 2^1024 for x near 1250).
// Cost (measured with Apple Clang 21, -O2, x86-64 without FMA): 1 to 2 µs by the series and Hankel's
// expansion, 13 µs by Debye's.
// Wide contracts, noexcept; like the elementary functions, it refuses to run in an environment that
// flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point exception flags are not
// part of the guarantee. Only float and double, both arguments of one type.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/special_functions/detail/bessel_tables.hpp>
#include <lever/notions/special_functions/detail/extended.hpp>
#include <lever/notions/special_functions/detail/loader.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>
#include <lever/notions/special_functions/incomplete_gamma.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail {

// I_ν(x) = e^(log_prefactor) · sum.
struct bessel_parts {
    double_double log_prefactor;
    xd::scaled sum;
};

// log Γ(1 + ν), ν ≥ 0, in double-double.
constexpr double_double lgamma_one_plus(double nu) noexcept {
    if (nu == 0) {
        return {0.0, 0.0};
    }
    if (nu <= 0.25) {
        return lgamma1p_small(nu);
    }
    auto const [s_hi, s_lo] = two_sum(1.0, nu);
    return xd::log_gamma(s_hi, s_lo);
}

// The series: (x/2)^ν/Γ(ν + 1) · Σ_k (x²/4)^k / (k! (ν + 1)_k).
constexpr bessel_parts bessel_series(double nu, double x) noexcept {
    auto const lx = xd::sum(xd::log_precise(x), {-elementary_functions::detail::ln2_hi, -elementary_functions::detail::ln2_lo});
    double_double prefactor = nu == 0 ? double_double{0.0, 0.0} : xd::mul({nu, 0.0}, lx);
    prefactor = xd::sum(prefactor, xd::negated(lgamma_one_plus(nu)));
    if (x < 0x1p-400) { // x²/4 (ν + 1) < 2^−800: one term
        return {prefactor, xd::normalized(1.0, 0.0)};
    }
    auto const [p, p_error] = two_product(x, x);
    double_double const q{p * 0.25, p_error * 0.25}; // x²/4, exact
    double_double s{1.0, 0.0}, t{1.0, 0.0};
    int e = 0; // s and t scaled by 2^e
    for (int k = 1;; ++k) {
        double const kd = static_cast<double>(k);
        auto const [a, a_error] = two_sum(nu, kd); // k (k + ν)
        double_double const d = xd::mul({a, a_error}, {kd, 0.0});
        t = xd::divide(xd::mul(t, q), d);
        s = xd::sum(s, t);
        if (s.hi > 0x1p600) {
            s = {xd::scale(s.hi, -600), xd::scale(s.lo, -600)};
            t = {xd::scale(t.hi, -600), xd::scale(t.lo, -600)};
            e += 600;
        }
        if (t.hi <= s.hi * 0x1p-112 && kd * kd >= q.hi) {
            break;
        }
    }
    xd::scaled total = xd::normalized(s.hi, s.lo);
    total.e += e;
    return {prefactor, total};
}

// Hankel: e^x/√(2πx) Σ_k (−1)^k a_k(ν)/x^k, a_k = a_(k−1) (4ν² − (2k − 1)²)/(8k).
constexpr bessel_parts bessel_hankel(double nu, double x) noexcept {
    auto const lx = xd::log_precise(x);
    double_double prefactor = xd::sum({x, 0.0}, {-half_log_two_pi_hi, -half_log_two_pi_lo});
    prefactor = xd::sum(prefactor, {lx.hi * -0.5, lx.lo * -0.5});
    auto const [m, m_error] = two_product(nu, nu);
    double_double const mu4{m * 4.0, m_error * 4.0};
    double_double s{1.0, 0.0}, t{1.0, 0.0};
    for (int k = 1; k < 200; ++k) {
        double const odd = static_cast<double>(2 * k - 1);
        auto const f = xd::sum(mu4, {-odd * odd, 0.0});
        auto const [d, d_error] = two_product(static_cast<double>(8 * k), x);
        t = xd::negated(xd::divide(xd::mul(t, f), {d, d_error}));
        s = xd::sum(s, t);
        if (xd::magnitude(t.hi) <= 0x1p-112) {
            break;
        }
    }
    return {prefactor, xd::normalized(s.hi, s.lo)};
}

// Debye: I_ν(νz) = e^(νη) √t / √(2πν) · Σ_k u_k(t) ν^(−k).
constexpr bessel_parts bessel_uniform(double nu, double x) noexcept {
    double const down = nu > 0x1p900 ? 0x1p-100 : 1.0; // the exact product of divide: factors below 2^995
    double_double const z = xd::divide({x * down, 0.0}, {nu * down, 0.0});
    double_double const w = xd::sum({1.0, 0.0}, xd::mul(z, z)); // 1 + z²
    xd::scaled const ws = xd::normalized(w.hi, w.lo);
    double_double const sw = xd::unscaled(xd::sqrt(ws)); // √(1 + z²)
    double_double const r = xd::divide(z, xd::sum({1.0, 0.0}, sw));
    double_double const eta = xd::sum(sw, xd::log(xd::normalized(r.hi, r.lo)));
    if (nu >= 0x1p1000) { // |ν η| beyond 2^900 (x ≥ ν/2): +∞ or 0, and ν η would overflow
        return {{eta.hi > 0 ? 2000.0 : -2000.0, 0.0}, xd::normalized(1.0, 0.0)};
    }
    double_double prefactor = xd::mul({nu, 0.0}, eta);
    prefactor = xd::sum(prefactor, {-half_log_two_pi_hi, -half_log_two_pi_lo});
    auto const ln = xd::log_precise(nu);
    prefactor = xd::sum(prefactor, {ln.hi * -0.5, ln.lo * -0.5});
    auto const lw = xd::log(ws); // ½ log t = −¼ log(1 + z²)
    prefactor = xd::sum(prefactor, {lw.hi * -0.25, lw.lo * -0.25});
    double_double const tau = xd::divide({1.0, 0.0}, w);   // t²
    double_double const t = xd::divide({1.0, 0.0}, sw);
    double_double const step = xd::divide(t, {nu, 0.0}); // t/ν
    // Σ_k (t/ν)^k P_k(t²), P_k(τ) = Σ_j c_kj τ^j: Horner in k, then in τ.
    double_double s{0.0, 0.0};
    for (int k = bessel_debye_terms - 1; k >= 0; --k) {
        int const base = k * (k + 1) / 2;
        double_double pk{bessel_debye[base + k][0], bessel_debye[base + k][1]};
        for (int j = k - 1; j >= 0; --j) {
            pk = xd::sum(xd::mul(pk, tau), {bessel_debye[base + j][0], bessel_debye[base + j][1]});
        }
        s = xd::sum(xd::mul(s, step), pk);
    }
    return {prefactor, xd::normalized(s.hi, s.lo)};
}

// ν ≥ 0, x > 0 finite.
constexpr bessel_parts bessel_parts_of(double nu, double x) noexcept {
    if (nu >= bessel_debye_from) {
        return bessel_uniform(nu, x);
    }
    double const half_square = nu * nu * 0.5;
    if (x >= bessel_hankel_from && x >= half_square) {
        return bessel_hankel(nu, x);
    }
    return bessel_series(nu, x);
}

// I_ν(x), ν ≥ 0, x > 0 finite, rounded once.
constexpr double bessel_positive(double nu, double x) noexcept {
    if (nu >= bessel_debye_from && x < 0x1p-900) { // (x/2)^ν/Γ(ν + 1) < 2^−45000
        return 0;
    }
    if (nu >= 0x1p1000 && x < nu * 0.5) { // η < 0 (below z₀ = 0.6627…): ν η < −2^999
        return 0;
    }
    auto const [prefactor, total] = bessel_parts_of(nu, x);
    if (prefactor.hi > 1400) {
        return infinity;
    }
    if (prefactor.hi < -1500 && total.e < 600) {
        return 0;
    }
    return xd::rounded(xd::multiply(xd::exp_scaled(prefactor.hi, prefactor.lo), total));
}

// log I_ν(x), 0 ≤ ν < 2^1000, x > 0 finite, in double-double (for the von Mises law; no published
// bound).
constexpr double_double log_cyl_bessel_i(double nu, double x) noexcept {
    auto const [prefactor, total] = bessel_parts_of(nu, x);
    return xd::sum(prefactor, xd::log(total));
}

// An odd integer? (Every double beyond 2^53 is even.)
constexpr bool is_odd_integer(double v) noexcept {
    double const a = xd::magnitude(v);
    if (a >= 0x1p53) {
        return false;
    }
    double const h = a * 0.5;
    return xd::floor_nonnegative(h) != h;
}

constexpr double cyl_bessel_i(double nu, double x) noexcept {
    if (is_nan(nu) || is_nan(x)) {
        return propagate(nu, x);
    }
    // Every double beyond 2^52 is an integer (is_integer would convert beyond 2^63: undefined).
    bool const integral = xd::is_finite(nu) && (xd::magnitude(nu) >= 0x1p52 || is_integer(nu));
    if (nu < 0) {
        if (!integral) {
            return quiet_nan;
        }
        nu = -nu;
    }
    bool negative = false;
    if (x < 0) {
        if (!integral) {
            return quiet_nan;
        }
        negative = is_odd_integer(nu);
        x = -x;
    }
    double r = 0;
    if (x == 0) {
        r = nu == 0 ? 1.0 : 0.0;
    } else if (nu == infinity) {
        r = 0;
    } else if (x == infinity) {
        r = infinity;
    } else {
        r = bessel_positive(nu, x);
    }
    return negative ? -r : r;
}

} // namespace lever::special_functions::detail

namespace lever {

// I_ν(x) (the bound and the exceptional values: the top of this file).
constexpr double cyl_bessel_i(double nu, double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::cyl_bessel_i(nu, x);
}
constexpr float cyl_bessel_i(float nu, float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::cyl_bessel_i(static_cast<double>(nu), static_cast<double>(x)));
}

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class... T, class cyl_bessel_i_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void cyl_bessel_i(T...) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
