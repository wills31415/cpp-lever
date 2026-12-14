// Hyperbolic functions and their inverses, correctly rounded (design/decisions.md S13):
//
//   lever::sinh(x)    lever::cosh(x)    lever::tanh(x)
//   lever::asinh(x)   lever::acosh(x)   lever::atanh(x)
//
// For float and double (binary32 and binary64), each returns f(x) rounded to nearest, ties to even:
// the correct rounding of IEEE 754-2019 §9.2, unique, hence the same bits on every compiler,
// platform and option set (charter R3), in constant evaluation too. Other argument types are refused
// (no overload). Exceptional values follow IEEE 754 §9.2.1 and Annex F of the C standard, and a NaN
// argument gives a NaN:
//   sinh(±0) = ±0, sinh(±∞) = ±∞; cosh(±0) = 1, cosh(±∞) = +∞; tanh(±0) = ±0, tanh(±∞) = ±1;
//   sinh and cosh overflow to ±∞ beyond |x| ≈ 710.48 (89.42 in float);
//   asinh(±0) = ±0, asinh(±∞) = ±∞; acosh(1) = +0, acosh(+∞) = +∞, acosh(x < 1) = NaN (−∞ included);
//   atanh(±0) = ±0, atanh(±1) = ±∞, atanh(|x| > 1) = NaN (±∞ included).
// Cost: a fast phase in double-double (tens of nanoseconds), decided by Ziv's rounding test except
// rarely, when the accurate phase in fixed point decides (microseconds). Wide contracts, noexcept;
// they refuse to run in an environment that flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp).
// Floating-point exception flags are not part of the guarantee.
#pragma once

#include <lever/notions/elementary_functions/detail/accurate.hpp>
#include <lever/notions/elementary_functions/detail/primitives.hpp>
#include <lever/notions/elementary_functions/exponential.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary_functions::detail {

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

// Σ c_n y^n, n = 0 … last, y = y_hi + y_lo < 2^−8, in double-double: the terms n ≥ head in double
// (Horner on y_hi), then those below in double-double (s ← c_n + y s, |y s| < |c_n| / 4), c(n) the
// coefficient {hi, lo}.
template <int last, int head, class Coefficient>
constexpr double_double polynomial(double y_hi, double y_lo, Coefficient c) noexcept {
    double t = c(last)[0];
    for (int n = last - 1; n >= head; --n) {
        t = c(n)[0] + y_hi * t;
    }
    double s_hi = t, s_lo = 0.0;
    for (int n = head - 1; n >= 0; --n) {
        auto const [p, p_error] = two_product(y_hi, s_hi);
        double const p_lo = p_error + (y_hi * s_lo + y_lo * s_hi);
        auto const [u, u_error] = fast_two_sum(c(n)[0], p);
        auto const [v, v_lo] = fast_two_sum(u, u_error + (c(n)[1] + p_lo));
        s_hi = v;
        s_lo = v_lo;
    }
    return {s_hi, s_lo};
}

// a (s_hi + s_lo) in double-double, the product exact (a ≥ 2^−27, s ≈ 1).
constexpr double_double multiplied(double a, double_double s) noexcept {
    auto const [h, h_error] = two_product(a, s.hi);
    return fast_two_sum(h, h_error + a * s.lo);
}

// sinh a in double-double, 2^−27 ≤ a < 2^−4 (the series above).
constexpr double_double sinh_series(double a) noexcept {
    auto const [y_hi, y_lo] = two_product(a, a); // exact: a² ≥ 2^−54
    return multiplied(a, polynomial<7, 3>(y_hi, y_lo, [](int n) -> double const* { return factorial_inverses[2 * n + 1]; }));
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

// ---- The inverse functions: the fast phase --------------------------------------------------------
//
// asinh a = log(a + √(a² + 1)), acosh x = log(x + √(x² − 1)), atanh a = log((1 + a)/(1 − a))/2: the
// argument w of the logarithm in double-double (a², x² − 1 and 1 ± a exact or within 2^−104, the square
// root and the quotient within 2^−104), log w = log_accurate(w_hi) + w_lo/w_hi (the rest below 2^−105),
// decided as the logarithm (log_decided: 2^−66 relatively plus 2^−76 absolutely); the values there
// are at least 0.06, so the absolute term weighs at most 2^−72. Near 0 (near 1 for acosh), where the
// absolute term would weigh too much, relatively, by the series of asinh a / a = G(a²) and atanh a / a
// = Σ a^2n/(2n+1), and acosh(1 + t) = 2 asinh √(t/2) = √(2t) G(t/2): y < 2^−8, the terms of weight
// above 2^−36 in double-double, the others in double (error < 2^−86), the rest below 2^−100; ε ≤ 2^−84,
// 2^−76 used. Far from 0 (a ≥ 2^28), asinh a = log 2a + 1/(4a²) and acosh x = log 2x − 1/(4x²), the
// next terms below 2^−112 relatively.

// G(y) = Σ (−1)^n (2n)!/(4^n n!² (2n+1)) y^n, n ≤ 12: asinh a / a at y = a².
inline constexpr double asinh_coefficients[13][2] = {
    {0x1.0000000000000p+0, 0.0},
    {-0x1.5555555555555p-3, -0x1.5555555555555p-57},
    {0x1.3333333333333p-4, 0x1.999999999999ap-59},
    {-0x1.6db6db6db6db7p-5, 0x1.2492492492492p-60},
    {0x1.f1c71c71c71c7p-6, 0x1.c71c71c71c71cp-62},
    {-0x1.6e8ba2e8ba2e9p-6, 0x1.1745d1745d174p-60},
    {0x1.1c4ec4ec4ec4fp-6, -0x1.d89d89d89d89ep-61},
    {-0x1.c99999999999ap-7, 0x1.999999999999ap-61},
    {0x1.7a87878787878p-7, 0x1.e1e1e1e1e1e1ep-61},
    {-0x1.3fde50d79435ep-7, -0x1.435e50d79435ep-61},
    {0x1.12ef3cf3cf3cfp-7, 0x1.e79e79e79e79ep-62},
    {-0x1.df3bd37a6f4dfp-8, 0x1.90b21642c8591p-62},
    {0x1.a6863d70a3d71p-8, -0x1.70a3d70a3d70ap-62}};

// 1/(2n + 1), n ≤ 12: atanh a / a = Σ a^2n/(2n + 1).
inline constexpr double atanh_coefficients[13][2] = {
    {0x1.0000000000000p+0, 0.0},
    {0x1.5555555555555p-2, 0x1.5555555555555p-56},
    {0x1.999999999999ap-3, -0x1.999999999999ap-57},
    {0x1.2492492492492p-3, 0x1.2492492492492p-57},
    {0x1.c71c71c71c71cp-4, 0x1.c71c71c71c71cp-58},
    {0x1.745d1745d1746p-4, -0x1.745d1745d1746p-59},
    {0x1.3b13b13b13b14p-4, -0x1.3b13b13b13b14p-58},
    {0x1.1111111111111p-4, 0x1.1111111111111p-60},
    {0x1.e1e1e1e1e1e1ep-5, 0x1.e1e1e1e1e1e1ep-61},
    {0x1.af286bca1af28p-5, 0x1.af286bca1af28p-59},
    {0x1.8618618618618p-5, 0x1.8618618618618p-59},
    {0x1.642c8590b2164p-5, 0x1.642c8590b2164p-60},
    {0x1.47ae147ae147bp-5, -0x1.eb851eb851eb8p-61}};

constexpr double_double asinh_ratio(double y_hi, double y_lo) noexcept {
    return polynomial<12, 4>(y_hi, y_lo, [](int n) -> double const* { return asinh_coefficients[n]; });
}

// log(w_hi + w_lo), w ≥ 1 normal.
constexpr double_double log_of(double_double w) noexcept {
    auto const [h, l] = log_accurate(bits(w.hi));
    auto const [s, s_error] = two_sum(h, w.lo / w.hi);
    return fast_two_sum(s, s_error + l);
}

// log 2a ± 1/(4a²), a ≥ 2^28 finite.
constexpr double_double log_twice(double a, bool plus) noexcept {
    auto const [h, l] = log_accurate(bits(a));
    auto const [s, s_error] = two_sum(h, ln2_hi);
    double const tail = a < 0x1p500 ? 0.25 / (a * a) : 0.0; // beyond, below 2^−1000: negligible
    return fast_two_sum(s, s_error + ((l + ln2_lo) + (plus ? tail : -tail)));
}

// a + √v, v = (v_hi, v_lo), in double-double.
constexpr double_double plus_root(double a, double_double v) noexcept {
    auto const root = square_root(v);
    auto const [w, w_error] = two_sum(a, root.hi);
    return fast_two_sum(w, w_error + root.lo);
}

constexpr double asinh(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    double const sign = x < 0 ? -1.0 : 1.0;
    if (a < 0x1p-26 || is_infinite(x)) {
        return x; // x (1 − x²/6), x²/6 < 2^−54.5: rounds to x (±0, subnormals and ±∞ included)
    }
    if (a < 0x1p-4) {
        auto const [y_hi, y_lo] = two_product(a, a); // exact: a² ≥ 2^−52
        auto const [h, l] = multiplied(a, asinh_ratio(y_hi, y_lo));
        if (rounding_decided(h, l, 0x1p-76)) {
            return sign * h;
        }
    } else {
        double_double value{};
        if (a < 0x1p28) {
            auto const [p, p_error] = two_product(a, a); // exact: a² < 2^56
            auto const [v, v_error] = two_sum(p, 1.0);
            value = log_of(plus_root(a, fast_two_sum(v, v_error + p_error)));
        } else {
            value = log_twice(a, true);
        }
        if (log_decided(value.hi, value.lo, 0x1p-76)) {
            return sign * value.hi;
        }
    }
    return from_bits(accurate::asinh<double>(x));
}

constexpr double acosh(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x < 1.0) {
        return quiet_nan; // −∞ included
    }
    if (x == 1.0) {
        return 0.0;
    }
    if (x == infinity) {
        return x;
    }
    if (x < 1.0 + 0x1p-8) {
        double const t = x - 1.0; // exact (Sterbenz), ≥ 2^−52
        auto const [h, l] = asinh_ratio(0.5 * t, 0.0); // t/2 exact
        auto const root = square_root({2 * t, 0.0});
        auto const [p, p_error] = two_product(root.hi, h); // exact: √(2t) ≥ 2^−25.5
        auto const [r, r_lo] = fast_two_sum(p, p_error + (root.hi * l + root.lo * h));
        if (rounding_decided(r, r_lo, 0x1p-76)) {
            return r;
        }
        return from_bits(accurate::acosh<double>(x));
    }
    double_double value{};
    if (x < 0x1p28) {
        auto const [p, p_error] = two_product(x, x); // exact: x² < 2^56
        auto const [v, v_error] = two_sum(p, -1.0);
        value = log_of(plus_root(x, fast_two_sum(v, v_error + p_error)));
    } else {
        value = log_twice(x, false);
    }
    if (log_decided(value.hi, value.lo, 0x1p-76)) {
        return value.hi;
    }
    return from_bits(accurate::acosh<double>(x));
}

constexpr double atanh(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    double const sign = x < 0 ? -1.0 : 1.0;
    if (a > 1.0) {
        return quiet_nan; // ±∞ included
    }
    if (a == 1.0) {
        return sign * infinity;
    }
    if (a < 0x1p-27) {
        return x; // x (1 + x²/3), x²/3 < 2^−55.5: rounds to x (±0 and subnormals included)
    }
    if (a < 0x1p-4) {
        auto const [y_hi, y_lo] = two_product(a, a);
        auto const [h, l] = multiplied(a, polynomial<12, 4>(y_hi, y_lo, [](int n) -> double const* {
                                           return atanh_coefficients[n];
                                       }));
        if (rounding_decided(h, l, 0x1p-76)) {
            return sign * h;
        }
    } else {
        auto const [n, n_error] = two_sum(1.0, a);
        auto const [d, d_error] = two_sum(1.0, -a); // exact: 1 − a ≥ 2^−53
        auto const value = log_of(divide({n, n_error}, {d, d_error}));
        if (log_decided(value.hi, value.lo, 0x1p-76)) {
            return sign * (0.5 * value.hi);
        }
    }
    return from_bits(accurate::atanh<double>(x));
}

} // namespace lever::elementary_functions::detail

namespace lever {

// sinh x = (e^x − e^−x)/2, correctly rounded (the guarantee and the exceptional values: the top of
// this file).
constexpr double sinh(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::sinh(x);
}
constexpr float sinh(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::sinh(v); },
        [](double v) { return elementary_functions::detail::accurate::sinh<float>(v); });
}

// cosh x = (e^x + e^−x)/2, correctly rounded.
constexpr double cosh(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::cosh(x);
}
constexpr float cosh(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::cosh(v); },
        [](double v) { return elementary_functions::detail::accurate::cosh<float>(v); });
}

// tanh x = sinh x / cosh x in (−1, 1), correctly rounded (±1 when it rounds there).
constexpr double tanh(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::tanh(x);
}
constexpr float tanh(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::tanh(v); },
        [](double v) { return elementary_functions::detail::accurate::tanh<float>(v); });
}


// asinh x = log(x + √(x² + 1)), the inverse of sinh, correctly rounded; asinh(±0) = ±0,
// asinh(±∞) = ±∞.
constexpr double asinh(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::asinh(x);
}
constexpr float asinh(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::asinh(v); },
        [](double v) { return elementary_functions::detail::accurate::asinh<float>(v); });
}

// acosh x = log(x + √(x² − 1)) ≥ 0, the inverse of cosh on [0, +∞), correctly rounded; domain x ≥ 1
// (NaN below), acosh(1) = +0, acosh(+∞) = +∞.
constexpr double acosh(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::acosh(x);
}
constexpr float acosh(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::acosh(v); },
        [](double v) { return elementary_functions::detail::accurate::acosh<float>(v); });
}

// atanh x = log((1 + x)/(1 − x))/2, the inverse of tanh, correctly rounded; domain −1 ≤ x ≤ 1 (NaN
// beyond), atanh(±1) = ±∞, atanh(±0) = ±0.
constexpr double atanh(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::atanh(x);
}
constexpr float atanh(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::atanh(v); },
        [](double v) { return elementary_functions::detail::accurate::atanh<float>(v); });
}

} // namespace lever

LEVER_FPA_PROTECTED_END
