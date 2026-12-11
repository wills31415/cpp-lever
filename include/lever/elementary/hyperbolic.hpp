// Hyperbolic functions, correctly rounded (design/decisions.md S13):
//
//   lever::sinh(x)   lever::cosh(x)   lever::tanh(x)
//
// For float and double (binary32 and binary64), each returns f(x) rounded to nearest, ties to even:
// the correct rounding of IEEE 754-2019 §9.2, unique, hence the same bits on every compiler,
// platform and option set (charter R3), in constant evaluation too. Other argument types are refused
// (no overload). Exceptional values follow IEEE 754 §9.2.1 and Annex F of the C standard, and a NaN
// argument gives a NaN:
//   sinh(±0) = ±0, sinh(±∞) = ±∞; cosh(±0) = 1, cosh(±∞) = +∞; tanh(±0) = ±0, tanh(±∞) = ±1;
//   sinh and cosh overflow to ±∞ beyond |x| ≈ 710.48 (89.42 in float).
// Cost: a fast phase in double-double (tens of nanoseconds), decided by Ziv's rounding test except
// rarely, when the accurate phase in fixed point decides (microseconds). Wide contracts, noexcept;
// they refuse to run in an environment that flushes subnormals to zero (lever/fpa/environment.hpp).
// Floating-point exception flags are not part of the guarantee.
#pragma once

#include <lever/elementary/detail/accurate.hpp>
#include <lever/elementary/detail/primitives.hpp>
#include <lever/elementary/exponential.hpp>
#include <lever/fpa/environment.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary::detail {

// ---- The fast phase -------------------------------------------------------------------------------
//
// a = |x|. Near 0 (a < 2^−4), sinh a = a g(a²), g(y) = Σ y^n/(2n+1)!: the terms n ≤ 2 in double-double
// (Horner, y = a² exact as a double-double), 3 ≤ n ≤ 7 in double (relative weight below 2^−36: error
// < 2^−87), the rest below 2^−112; ε ≤ 2^−86, 2^−78 used. Beyond, from e^a and e^−a in double-double
// (exp_double_double, within 2^−66 relatively each): cosh a = (e^a + e^−a)/2 within 2^−66 (2^−63
// used); sinh a = (e^a − e^−a)/2 within 2^−66 coth a ≤ 2^−62 (coth(1/16) < 16.02; 2^−60 used);
// tanh a = (e^a − e^−a)/(e^a + e^−a), or sinh a / cosh a near 0, the division in double-double
// (2^−104): within 2^−61.9 (2^−59 used), 2^−65.9 near 0 (2^−63 used). From a = 40 on, e^−a weighs
// less than 2^−115 beside e^a: sinh a and cosh a are e^a/2 (the fast phase of exp, ε = 2^−64).

// The largest double whose sinh (and cosh) is finite: below 1025 ln 2, so k ≤ 131 200 in the reduction
// of exp (e ≤ 1025).
inline constexpr double hyperbolic_overflow = 0x1.633ce8fb9f87dp+9;

// e^x in double-double, |x| < 40: a normal value, the fast phase of exp scaled (exactly) to it.
constexpr double_double exp_scaled(double x) noexcept {
    auto const [k, r_hi, r_lo] = reduce_exp(x);
    double h = 0, l = 0;
    exp_double_double(k, r_hi, r_lo, h, l); // e in [−58, 58]: true
    double const scale = power_of_two(exp_exponent(k));
    return {h * scale, l * scale};
}

// sinh a in double-double, 2^−27 ≤ a < 2^−4 (the series above).
constexpr double_double sinh_series(double a) noexcept {
    auto const& c = factorial_inverses; // the coefficient of y^n is c[2n + 1]
    auto const [y_hi, y_lo] = two_product(a, a); // exact: a² ≥ 2^−54
    double t = c[15][0];
    for (int n = 6; n >= 3; --n) {
        t = c[2 * n + 1][0] + y_hi * t;
    }
    double s_hi = t, s_lo = 0.0;
    for (int n = 2; n >= 0; --n) { // s ← c + y s, y and s in double-double: |y s| < |c| / 6
        auto const [p, p_error] = two_product(y_hi, s_hi);
        double const p_lo = p_error + (y_hi * s_lo + y_lo * s_hi);
        auto const [u, u_error] = fast_two_sum(c[2 * n + 1][0], p);
        auto const [v, v_lo] = fast_two_sum(u, u_error + (c[2 * n + 1][1] + p_lo));
        s_hi = v;
        s_lo = v_lo;
    }
    auto const [h, h_error] = two_product(a, s_hi); // exact: a ≥ 2^−27
    return fast_two_sum(h, h_error + a * s_lo);
}

// e^a / 2 rounded, 40 ≤ a ≤ hyperbolic_overflow, or false: the exponent of e^a lowered by one (k − N),
// so that e ≤ 1024 as exp_double_double requires.
constexpr bool half_exp(double a, double& result) noexcept {
    auto const [k, r_hi, r_lo] = reduce_exp(a);
    double h = 0, l = 0;
    if (exp_double_double(k - (std::int64_t{1} << exp_table_bits), r_hi, r_lo, h, l) &&
        rounding_decided(h, l, fast_path_error)) {
        result = scale_normal(h, exp_exponent(k) - 1); // +∞ when it rounds beyond the largest double
        return true;
    }
    return false;
}

constexpr double sinh(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    double const sign = x < 0 ? -1.0 : 1.0;
    if (a < 0x1p-26) {
        return x; // x (1 + x²/6), x²/6 < 2^−54.5: rounds to x (±0 and subnormals included)
    }
    if (a > hyperbolic_overflow) {
        return sign * infinity; // ±∞ included
    }
    double result = 0;
    if (a < 0x1p-4) {
        auto const [h, l] = sinh_series(a);
        if (rounding_decided(h, l, 0x1p-78)) {
            return sign * h;
        }
    } else if (a < 40.0) {
        auto const p = exp_scaled(a), m = exp_scaled(-a);
        auto const [d, d_error] = two_sum(p.hi, -m.hi);
        auto const [h, l] = fast_two_sum(d, d_error + (p.lo - m.lo)); // 2 sinh a ≥ 1/8
        if (rounding_decided(h, l, 0x1p-60)) {
            return sign * (h * 0.5);
        }
    } else if (half_exp(a, result)) {
        return sign * result;
    }
    return from_bits(accurate::sinh<double>(x));
}

constexpr double cosh(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    if (a < 0x1p-26) {
        return 1.0; // 1 + x²/2 + …, below 1 + 2^−53: rounds to 1
    }
    if (a > hyperbolic_overflow) {
        return infinity;
    }
    double result = 0;
    if (a < 40.0) {
        auto const p = exp_scaled(a), m = exp_scaled(-a);
        auto const [s, s_error] = fast_two_sum(p.hi, m.hi); // e^a ≥ e^−a
        auto const [h, l] = fast_two_sum(s, s_error + (p.lo + m.lo));
        if (rounding_decided(h, l, 0x1p-63)) {
            return h * 0.5;
        }
    } else if (half_exp(a, result)) {
        return result;
    }
    return from_bits(accurate::cosh<double>(x));
}

constexpr double tanh(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    double const sign = x < 0 ? -1.0 : 1.0;
    if (a < 0x1p-27) {
        return x; // x (1 − x²/3), x²/3 < 2^−55.5: rounds to x (±0 and subnormals included)
    }
    if (a >= 22.0) {
        return sign; // 1 − tanh a < 2e^−44 < 2^−62: rounds to 1 (±∞ included)
    }
    auto const p = exp_scaled(a), m = exp_scaled(-a);
    auto const [s, s_error] = fast_two_sum(p.hi, m.hi);
    double_double const two_cosh = fast_two_sum(s, s_error + (p.lo + m.lo));
    double_double two_sinh{};
    double epsilon = 0x1p-59;
    if (a < 0x1p-4) {
        auto const [h, l] = sinh_series(a);
        two_sinh = {2 * h, 2 * l};
        epsilon = 0x1p-63;
    } else {
        auto const [d, d_error] = two_sum(p.hi, -m.hi);
        two_sinh = fast_two_sum(d, d_error + (p.lo - m.lo));
    }
    auto const [h, l] = divide(two_sinh, two_cosh);
    if (rounding_decided(h, l, epsilon)) {
        return sign * h;
    }
    return from_bits(accurate::tanh<double>(x));
}

} // namespace lever::elementary::detail

namespace lever {

// sinh x = (e^x − e^−x)/2, correctly rounded (the guarantee and the exceptional values: the top of
// this file).
constexpr double sinh(double x) noexcept {
    fpa::detail::require_subnormals();
    return elementary::detail::sinh(x);
}
constexpr float sinh(float x) noexcept {
    fpa::detail::require_subnormals();
    return elementary::detail::narrowed(
        x, [](double v) { return elementary::detail::sinh(v); },
        [](double v) { return elementary::detail::accurate::sinh<float>(v); });
}

// cosh x = (e^x + e^−x)/2, correctly rounded.
constexpr double cosh(double x) noexcept {
    fpa::detail::require_subnormals();
    return elementary::detail::cosh(x);
}
constexpr float cosh(float x) noexcept {
    fpa::detail::require_subnormals();
    return elementary::detail::narrowed(
        x, [](double v) { return elementary::detail::cosh(v); },
        [](double v) { return elementary::detail::accurate::cosh<float>(v); });
}

// tanh x = sinh x / cosh x in (−1, 1), correctly rounded (±1 when it rounds there).
constexpr double tanh(double x) noexcept {
    fpa::detail::require_subnormals();
    return elementary::detail::tanh(x);
}
constexpr float tanh(float x) noexcept {
    fpa::detail::require_subnormals();
    return elementary::detail::narrowed(
        x, [](double v) { return elementary::detail::tanh(v); },
        [](double v) { return elementary::detail::accurate::tanh<float>(v); });
}

} // namespace lever

LEVER_FPA_PROTECTED_END
