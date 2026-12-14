// The floating-point means of the special functions: the double-double kernels of the elementary
// functions they share (<lever/notions/elementary_functions/…>: exact transformations, the reduction of exp, the
// logarithm in double-double, sin and cos near 0), and the approximate kernels that only they use:
// exp of a double-double argument with one final rounding, subnormal results included. No public
// guarantee of their own (design/decisions.md S15).
//
// Writing rule (as in the elementary functions): contraction into a fused multiply-add is forbidden
// in the protected region (charter §4.1); where the code generator may still fuse
// (-ffp-contract=fast), the error bounds hold with or without the fusion, and a product whose rounded
// value an algorithm relies on goes through floating_point_arithmetic::detail::unfused_mul.
#pragma once

#include <lever/notions/elementary_functions/exponential.hpp>
#include <lever/notions/elementary_functions/trigonometric.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::special_functions::detail {
namespace fpa = floating_point_arithmetic;

using elementary_functions::detail::bits;
using elementary_functions::detail::cos_of;
using elementary_functions::detail::double_double;
using elementary_functions::detail::exp_exponent;
using elementary_functions::detail::exp_index;
using elementary_functions::detail::exp_table;
using elementary_functions::detail::fast_two_sum;
using elementary_functions::detail::from_bits;
using elementary_functions::detail::infinity;
using elementary_functions::detail::is_nan;
using elementary_functions::detail::log_accurate;
using elementary_functions::detail::pi_hi;
using elementary_functions::detail::pi_lo;
using elementary_functions::detail::power_of_two;
using elementary_functions::detail::propagate;
using elementary_functions::detail::quiet_nan;
using elementary_functions::detail::reduce_exp;
using elementary_functions::detail::sin_of;
using elementary_functions::detail::sincos_prepare;
using elementary_functions::detail::to_float;
using elementary_functions::detail::two_product;
using elementary_functions::detail::two_sum;
using fpa::detail::unfused_mul;

// The correctly rounded functions of the elementary domain, used where an approximation suffices.
constexpr double log_of(double x) noexcept {
    return elementary_functions::detail::log(x);
}
constexpr double exp_of(double x) noexcept {
    return elementary_functions::detail::exp(x);
}
constexpr double log1p_of(double x) noexcept {
    return elementary_functions::detail::log1p(x);
}
constexpr double sqrt_of(double x) noexcept {
    return fpa::detail::sqrt(x);
}

// log x in double-double, x > 0 finite (subnormal included): about 2^−72 relatively near 1 and 2^−80
// absolutely (<lever/notions/elementary_functions/exponential.hpp>).
constexpr double_double log_double_double(double x) noexcept {
    std::uint64_t ix = bits(x);
    if (x < 0x1p-1022) {
        ix = bits(x * 0x1p52) - (std::uint64_t{52} << 52);
    }
    return log_accurate(ix);
}

// 2^e · (t_hi + tail), with t_hi + tail in [0.99, 2): one rounding, subnormal results included.
constexpr double scale_exp(double t_hi, double tail, int e) noexcept {
    if (e >= -1022) {
        double const y = t_hi + tail;
        if (e > 1023) { // a result just below the largest double
            return y * power_of_two(1023) * 2.0;
        }
        return y * power_of_two(e);
    }
    // A subnormal result. Rounding y to 53 bits, then into the subnormal range of lower precision,
    // would round twice (up to 0.75 ulp). Instead y = result · 2^1022 in (0, 1): 1 + y rounds at the
    // bit wanted (2^−52, which is 2^−1074 once scaled back), and the error of each step is carried,
    // so that the result is rounded once. The final scaling is exact.
    double const scale = power_of_two(e + 1022); // e + 1022 in [−58, −1]
    double const a = scale * t_hi;               // exact: a power of two
    double const b = scale * tail;
    double const y = a + b;
    double const y_error = (a - y) + b; // exact: |a| ≥ |b|
    double const high = 1.0 + y;
    double const low = ((1.0 - high) + y) + y_error;
    return ((high + low) - 1.0) * 0x1p-1022;
}

// (hi + lo) · 2^e rounded once, hi normal and nonzero, |lo| ≤ ulp(hi)/2, e < 0: a subnormal result
// is not rounded twice (first to 53 bits, then into the subnormals), as (hi + lo) · 2^e would be.
constexpr double scaled_once(double hi, double lo, int e) noexcept {
    bool const negative = hi < 0;
    double const a = negative ? -hi : hi;
    double const b = negative ? -lo : lo;
    int const k = static_cast<int>(bits(a) >> 52) - 1023;
    double const down = power_of_two(-k); // a · 2^−k in [1, 2), exact
    double const v = scale_exp(a * down, b * down, e + k);
    return negative ? -v : v;
}

// exp(x) = 2^e (t_hi + tail) before the final rounding, t_hi + tail in [0.99, 2), within about
// 2^−60 relatively, for x = k ln2/N + r + t (reduce_exp), t small (|t| < 2^−40): exp(r + t) − 1 ≈
// p(r) + t + r t, Taylor of degree 5 (rest < 2^−60), the cross term r t kept (it reaches half an ulp).
// For whoever must still multiply the result (erfc).
struct exp_parts {
    double t_hi, tail;
    int e;
};

constexpr exp_parts exp_parts_of(std::int64_t k, double r, double t) noexcept {
    double const r2 = r * r;
    double const p = r + ((t + r * t) + r2 * (0x1p-1 + r * (0x1.5555555555555p-3 + r * (0x1.5555555555555p-5 + r * 0x1.1111111111111p-7))));
    int const j = exp_index(k);
    double const t_hi = exp_table[j][0];
    return {t_hi, exp_table[j][1] + t_hi * p, exp_exponent(k)};
}

// exp(a_hi + a_lo), a_lo below half an ulp of a_hi, rounded once: the error of exp_parts_of (about
// 2^−60 relatively) and the final rounding, subnormal results included; for a_hi between −746 and
// ln(largest double).
constexpr double exp_double_double(double a_hi, double a_lo) noexcept {
    auto const [k, r_hi, r_lo] = reduce_exp(a_hi);
    auto const [t_hi, tail, e] = exp_parts_of(k, r_hi, r_lo + a_lo);
    return scale_exp(t_hi, tail, e);
}

// 1/(a_hi + a_lo) in double-double, |1/a| < 2^990.
constexpr double_double reciprocal(double a_hi, double a_lo) noexcept {
    double const q = 1.0 / a_hi;
    auto const [p, p_error] = two_product(q, a_hi);
    return fast_two_sum(q, (((1.0 - p) - p_error) - q * a_lo) / a_hi);
}

constexpr double_double add(double_double a, double_double b) noexcept {
    auto const [s, s_error] = two_sum(a.hi, b.hi);
    return fast_two_sum(s, s_error + (a.lo + b.lo));
}

constexpr bool sign_bit(double x) noexcept {
    return (bits(x) >> 63) != 0;
}

// x an integer? (|x| < 2^52; beyond, every double is an integer.)
constexpr bool is_integer(double x) noexcept {
    return static_cast<double>(static_cast<std::int64_t>(x)) == x;
}

} // namespace lever::special_functions::detail

LEVER_FPA_PROTECTED_END
