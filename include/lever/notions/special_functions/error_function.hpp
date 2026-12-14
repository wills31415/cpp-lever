// The error function and its relatives (DLMF chapter 7), approximate with a published bound
// (design/decisions.md S15):
//
//   lever::erf(x)       erf x = (2/√π) ∫₀ˣ e^(−t²) dt
//   lever::erfc(x)      erfc x = 1 − erf x, accurate where it is tiny (subnormal results included)
//   lever::erf_inv(y)   the x with erf x = y, y in [−1, 1]
//   lever::erfc_inv(z)  the x with erfc x = z, z in [0, 2]
//
// Guarantee (charter §2.1): a forward error bound, in ulps of the exact value v (Goldberg's ulp of a
// real number):
//   double  |result − v| < 0.51 ulp(v): a measured bound, tested against mpmath on the reference
//           vectors (tests/special_functions), not proven; the kernels' error analyses give about 2^−60
//           relatively before the final rounding, and the result is correctly rounded except near
//           a midpoint of two doubles;
//   float   |result − v| < (1/2 + 2^−28) ulp(v): the double result rounded once to float, which the
//           double bound implies (so the float result is correctly rounded unless v lies within
//           2^−28 ulp of a midpoint of two floats).
// Same bits for the same build (charter R1); from one compiler, platform or option set to another,
// the same result up to the bound (R3), since contraction into fused multiply-adds is allowed where
// the bound survives it. Constexpr.
// Exceptional values (Annex F of the C standard for erf and erfc), and a NaN argument gives a NaN:
//   erf(±0) = ±0, erf(±∞) = ±1; erfc(+∞) = +0, erfc(−∞) = 2, erfc(±0) = 1;
//   erf_inv(±0) = ±0, erf_inv(±1) = ±∞, NaN outside [−1, 1];
//   erfc_inv(0) = +∞, erfc_inv(1) = +0, erfc_inv(2) = −∞, NaN outside [0, 2].
// Cost (measured with Apple Clang 21, -O2, x86-64 without FMA): about 55 ns for erf and erfc, 160 ns
// for the inverses (an initial approximation and one Newton step).
// Wide contracts, noexcept; like the elementary functions, they refuse to run in an environment that
// flushes subnormals to zero (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point exception flags are not
// part of the guarantee. Only float and double: another argument type is refused (no overload).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/special_functions/detail/error_function_tables.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail {

// erf(x) for 2^−900 ≤ |x| < 1/4, in double-double: erf(x) = (2/√π) x (1 + x² Q(x²)), Q(u) = −1/3 +
// u (1/10 − …), within 2^−63 relatively: the leading term (2/√π) x and the leading correction
// p · x² · (−1/3) are formed exactly (exact products, x² and −1/3 in double-double), the rest
// weighing only 2^−11. (With x² rounded, the relative error was 2^−59: enough for erf, not for
// erf_inv, which carries it into its result.)
constexpr double_double erf_small(double x) noexcept {
    auto const [p, p_error] = two_product(x, two_over_sqrt_pi_hi);
    if (x > -0x1p-300 && x < 0x1p-300) { // x² Q < 2^−600: no effect, and x², x³ would be subnormal
        return fast_two_sum(p, p_error + x * two_over_sqrt_pi_lo);
    }
    auto const [u, u_lo] = two_product(x, x);
    constexpr int terms = static_cast<int>(sizeof(erf_small_q) / sizeof(erf_small_q[0]));
    double rest = erf_small_q[terms - 1]; // q_2 + q_3 u + …
    for (int n = terms - 2; n >= 1; --n) {
        rest = erf_small_q[n] + u * rest;
    }
    double const q1 = erf_small_q[0];         // −1/3 rounded
    auto const [m, m_error] = two_product(u, q1); // u q_1, exact
    double const uq_lo = (m_error + (u_lo * q1 + u * erf_small_q1_lo)) + u * u * rest;
    auto const [c, c_error] = two_product(p, m); // p · x² Q, its leading term exact
    auto const [s, s_error] = two_sum(p, c);
    double const tail = (s_error + (p_error + x * two_over_sqrt_pi_lo)) + (c_error + p * uq_lo);
    return fast_two_sum(s, tail);
}

// F(x) = e^(x²) erfc(x), smooth and slowly varying, for x in [1/4, 28), in double-double: by pieces
// (width 1/8 below 4, 1/2 beyond), Taylor of degree 15 around the middle c (rest < 2^−66, checked by
// the generator). t = x − c is exact (Sterbenz); the term a_1 t is formed exactly, the rest weighing
// a few percent.
constexpr double_double erfc_factor(double x) noexcept {
    int i = 0;
    double c = 0;
    if (x < 4.0) {
        i = static_cast<int>((x - 0.25) * 8.0);
        c = static_cast<double>(2 * i + 1) * 0x1p-4 + 0.25; // exact
    } else {
        int const j = static_cast<int>((x - 4.0) * 2.0);
        i = erfc_fine_pieces + j;
        c = static_cast<double>(2 * j + 1) * 0x1p-2 + 4.0; // exact
    }
    double const t = x - c; // exact
    auto const& a = erfc_table[i];
    constexpr int last = 4 + erfc_degree - 2; // a_15
    double h = a[last];
    for (int k = last - 1; k >= 4; --k) { // a_2 + a_3 t + … + a_15 t^13
        h = a[k] + t * h;
    }
    auto const [q, q_error] = two_product(a[2], t);
    auto const [s, s_error] = two_sum(a[0], q);
    double const tail = ((s_error + a[1]) + (q_error + a[3] * t)) + t * t * h;
    return fast_two_sum(s, tail);
}

// erfc(x) = 2^e (hi + lo), hi in [1, 2), for x in [1/4, 28): e^(−x²) F(x), x² exact (an exact
// product), e^(−x²) by the kernel of exp with a double-double argument, the product in double-double.
struct scaled_double_double {
    double hi, lo;
    int e;
};

constexpr scaled_double_double erfc_scaled(double x) noexcept {
    auto const [s, s_lo] = two_product(x, x);
    auto const [k, r_hi, r_lo] = reduce_exp(-s);
    auto const [t_hi, t_tail, e] = exp_parts_of(k, r_hi, r_lo - s_lo);
    auto const [f_hi, f_lo] = erfc_factor(x);
    auto const [m, m_error] = two_product(t_hi, f_hi);
    double const m_tail = m_error + (t_hi * f_lo + t_tail * f_hi);
    int const shift = 1023 - static_cast<int>(bits(m) >> 52); // m · 2^shift in [1, 2)
    double const factor = power_of_two(shift);
    return {m * factor, m_tail * factor, e - shift};
}

// erfc(x) in double-double, for x in [1/4, 6] (a normal result).
constexpr double_double erfc_double_double(double x) noexcept {
    auto const [hi, lo, e] = erfc_scaled(x);
    double const factor = power_of_two(e);
    return {hi * factor, lo * factor};
}

// erf: the series for |x| < 1/4, 1 − erfc(|x|) beyond (the cancellation costs a factor 2.6 at most,
// on an error of 2^−59), ±1 once erfc(|x|) is below half an ulp of 1.
constexpr double erf(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x == 0) {
        return x; // keeps the sign of −0
    }
    double const ax = x < 0 ? -x : x;
    if (ax >= 6.0) { // erfc(6) < 2^−54
        return x < 0 ? -1.0 : 1.0;
    }
    if (ax < 0.25) {
        if (ax < 0x1p-900) { // partial products kept normal; one rounding, subnormal results included
            auto const [hi, lo] = erf_small(x * 0x1p200); // exact
            return scaled_once(hi, lo, -200);
        }
        auto const [hi, lo] = erf_small(x);
        return hi + lo;
    }
    auto const [c_hi, c_lo] = erfc_double_double(ax);
    auto const [u, u_error] = two_sum(1.0, -c_hi);
    double const y = u + (u_error - c_lo);
    return x < 0 ? -y : y;
}

// erfc: 1 − erf(x) for |x| < 1/4, e^(−x²) F(x) for x ≥ 1/4 (one rounding, subnormal results
// included), 2 − erfc(−x) for x ≤ −1/4.
constexpr double erfc(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (x >= 28.0) { // erfc(28) < 2^−1100; +∞ included
        return 0.0;
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0.25) {
        if (ax < 0x1p-60) { // |erf(x)| < 2^−59
            return 1.0;
        }
        auto const [e_hi, e_lo] = erf_small(x);
        auto const [u, u_error] = two_sum(1.0, -e_hi);
        return u + (u_error - e_lo);
    }
    if (x > 0) {
        auto const [hi, lo, e] = erfc_scaled(x);
        return scale_exp(hi, lo, e);
    }
    if (ax >= 6.0) { // 2 − erfc(6) rounds to 2; −∞ included
        return 2.0;
    }
    auto const [c_hi, c_lo] = erfc_double_double(ax);
    auto const [u, u_error] = two_sum(2.0, -c_hi);
    return u + (u_error - c_lo);
}

// A polynomial, its coefficients from the highest degree.
template <std::size_t n>
constexpr double horner(double const (&c)[n], double u) noexcept {
    double p = c[0];
    for (std::size_t i = 1; i < n; ++i) {
        p = c[i] + u * p;
    }
    return p;
}

// The initial approximation of erf⁻¹, within 2^−35 relatively, for |y| < 1, z = 1 − |y|:
// erf⁻¹(y) = |y| P, P in w = −log(z (2 − z)) in the centre (w ≤ 5), in s = √w in the tails (six
// pieces). z is given apart: near 1, computing 1 − |y| would keep nothing.
constexpr double erfinv_initial(double ay, double z) noexcept {
    double const w = -log_of(z * (2.0 - z));
    if (w <= 5.0) {
        return ay * horner(erfinv_central, w * 0.4 - 1.0);
    }
    double const s = sqrt_of(w);
    int i = 0;
    while (i < 5 && s > erfinv_tail_bounds[i + 1]) {
        ++i;
    }
    double const a = erfinv_tail_bounds[i], b = erfinv_tail_bounds[i + 1];
    double u = (s - (a + b) * 0.5) / ((b - a) * 0.5);
    u = u < -1.0 ? -1.0 : (u > 1.0 ? 1.0 : u);
    return ay * horner(erfinv_tail[i], u);
}

// One Newton step on erf, for |y| ≤ 1/2: the residual erf(x) − |y| in double-double (erf_small, or
// 1 − erfc), then x − residual / erf'(x); from 2^−35, the step leaves 2^−70.
constexpr double erfinv_refine_central(double ay, double x) noexcept {
    double e_hi = 0, e_lo = 0;
    if (x < 0.25) {
        auto const [hi, lo] = erf_small(x);
        e_hi = hi;
        e_lo = lo;
    } else {
        auto const [c_hi, c_lo] = erfc_double_double(x);
        auto const [u, u_error] = two_sum(1.0, -c_hi);
        e_hi = u;
        e_lo = u_error - c_lo;
    }
    double const residual = (e_hi - ay) + e_lo; // e_hi − |y| exact
    double const slope = two_over_sqrt_pi_hi * exp_of(-(x * x));
    return x - residual / slope;
}

// One Newton step on log erfc, for z in (0, 1/2] (subnormals included): (log erfc)'(x) =
// −(2/√π)/F(x), hence x ← x + log(erfc(x)/z) · F(x) · √π/2, the ratio erfc(x)/z formed in
// double-double by scalings (erfc(x) = 2^e (h + l), z = 2^ez m), without leaving the normal range.
constexpr double erfcinv_refine(double z, double x) noexcept {
    x = x < 0.25 ? 0.25 : (x > 27.9 ? 27.9 : x);
    auto const [h, l, e] = erfc_scaled(x);
    double zs = z;
    int ez = 0;
    if (zs < 0x1p-1022) {
        zs = zs * 0x1p64; // exact
        ez = -64;
    }
    std::uint64_t const bz = bits(zs);
    ez += static_cast<int>(bz >> 52) - 1023;
    double const m = from_bits((bz & 0x000f'ffff'ffff'ffffu) | 0x3ff0'0000'0000'0000u);
    double const factor = power_of_two(e - ez);
    double const q = ((h * factor - m) + l * factor) / m; // erfc(x)/z − 1
    double const f = erfc_factor(x).hi;
    return x + log1p_of(q) * f * half_sqrt_pi_hi;
}

// erf⁻¹: for |y| ≤ 1/2, the approximation and one Newton step on erf; beyond, erfc⁻¹(1 − |y|),
// 1 − |y| exact (Sterbenz).
constexpr double erf_inv(double y) noexcept {
    if (is_nan(y)) {
        return propagate(y);
    }
    double const ay = y < 0 ? -y : y;
    if (ay > 1.0) {
        return quiet_nan;
    }
    if (ay == 1.0) {
        return y < 0 ? -infinity : infinity;
    }
    if (y == 0) {
        return y; // keeps the sign of −0
    }
    double x = 0;
    if (ay < 0x1p-60) { // (√π/2) y (1 + π y²/12), y² negligible
        bool const tiny = ay < 0x1p-900;
        double const ys = tiny ? ay * 0x1p200 : ay; // partial products kept normal
        auto const [p, p_error] = two_product(ys, half_sqrt_pi_hi);
        auto const [r, r_lo] = fast_two_sum(p, p_error + ys * half_sqrt_pi_lo);
        x = tiny ? scaled_once(r, r_lo, -200) : r; // one rounding, subnormal results included
    } else if (ay <= 0.5) {
        x = erfinv_refine_central(ay, erfinv_initial(ay, 1.0 - ay));
    } else {
        x = erfcinv_refine(1.0 - ay, erfinv_initial(ay, 1.0 - ay));
    }
    return y < 0 ? -x : x;
}

// erfc⁻¹: z ≤ 1/2 by Newton's method on log erfc; 1/2 < z < 3/2, erf⁻¹(1 − z); z ≥ 3/2,
// −erfc⁻¹(2 − z) (both exact: Sterbenz).
constexpr double erfc_inv(double z) noexcept {
    if (is_nan(z)) {
        return propagate(z);
    }
    if (z < 0 || z > 2) {
        return quiet_nan;
    }
    if (z == 0) {
        return infinity;
    }
    if (z == 2) {
        return -infinity;
    }
    if (z <= 0.5) {
        return erfcinv_refine(z, erfinv_initial(1.0 - z, z));
    }
    if (z < 1.5) {
        return erf_inv(1.0 - z);
    }
    double const w = 2.0 - z;
    return -erfcinv_refine(w, erfinv_initial(1.0 - w, w));
}

} // namespace lever::special_functions::detail

namespace lever {

// erf x (the bound and the exceptional values: the top of this file).
constexpr double erf(double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::erf(x);
}
constexpr float erf(float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::erf(static_cast<double>(x)));
}

// erfc x = 1 − erf x.
constexpr double erfc(double x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::erfc(x);
}
constexpr float erfc(float x, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::erfc(static_cast<double>(x)));
}

// erf⁻¹ y; domain [−1, 1] (NaN outside).
constexpr double erf_inv(double y, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::erf_inv(y);
}
constexpr float erf_inv(float y, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::erf_inv(static_cast<double>(y)));
}

// erfc⁻¹ z; domain [0, 2] (NaN outside).
constexpr double erfc_inv(double z, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::erfc_inv(z);
}
constexpr float erfc_inv(float z, approximate_t) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return special_functions::detail::to_float(special_functions::detail::erfc_inv(static_cast<double>(z)));
}

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class... T, class erf_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void erf(T...) = delete;
template <class... T, class erfc_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void erfc(T...) = delete;
template <class... T, class erf_inv_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void erf_inv(T...) = delete;
template <class... T, class erfc_inv_has_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(sizeof...(T) > 0 && (std::is_arithmetic_v<T> && ...))
void erfc_inv(T...) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
