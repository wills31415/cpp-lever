// The floating-point means of the laws over double: the extended arithmetic of the special functions
// (double-double values, with a separate exponent: <lever/notions/special_functions/detail/extended.hpp>), and what the
// laws add to it — quotients and interpolations rounded once, the logarithm of a double-double, exact
// splits of 64-bit integers, constants in double-double. No public guarantee of their own
// (design/decisions.md S23); the bounds are those the laws publish.
//
// Writing rule (as in the special functions): the header is a protected region (charter §4.1); a
// product whose rounded value an algorithm relies on goes through floating_point_arithmetic::detail::unfused_mul, and the
// error bounds hold with or without the contraction of the other products.
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/special_functions/detail/extended.hpp>
#include <lever/notions/special_functions/detail/loader.hpp>
#include <lever/notions/special_functions/detail/primitives.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::detail {
namespace fpa = floating_point_arithmetic;

namespace sd = lever::special_functions::detail;
namespace xd = lever::special_functions::detail::extended;
using sd::double_double;
using xd::scaled;

inline constexpr double infinity = sd::infinity;
inline constexpr double quiet_nan = sd::quiet_nan;
inline constexpr double largest_double = 0x1.fffffffffffffp1023;

constexpr bool is_finite(double x) noexcept {
    return fpa::detail::is_finite(x);
}

constexpr bool is_nan(double x) noexcept {
    return fpa::detail::is_nan(x);
}

constexpr double magnitude(double x) noexcept {
    return x < 0 ? -x : x;
}

// The double just below x, x finite.
constexpr double next_below(double x) noexcept {
    return fpa::detail::next_down(x);
}

// (n_hi + n_lo) / (d_hi + d_lo), d > 0, n ≥ 0, rounded once (within 2^−100 relatively before the
// rounding). d is scaled into [1, 2) and n raised when it is tiny, so that the product q · d is exact.
constexpr double divide(double n_hi, double n_lo, double d_hi, double d_lo) noexcept {
    if (n_hi == 0) {
        return 0.0;
    }
    int const e = xd::exponent_of(d_hi);
    double const dh = xd::scale(d_hi, -e);
    double const dl = xd::scale(d_lo, -e);
    int shift = -e;
    if (xd::exponent_of(n_hi) - e < -800) { // a tiny quotient: raised
        shift += 400;
    }
    double const nh = xd::scale(n_hi, shift);
    double const nl = xd::scale(n_lo, shift);
    double const q = nh / dh;
    auto const [p, p_error] = sd::two_product(q, dh);
    double const r = q + (((nh - p) - p_error) + (nl - q * dl)) / dh;
    return xd::scale(r, -(shift + e));
}

// (x − a) / (b − a), a ≤ x ≤ b, a < b finite, rounded once. The differences, which may overflow,
// are taken on the halves (exact).
constexpr double ratio(double x, double a, double b) noexcept {
    if (!is_finite(b - a)) {
        x = x * 0.5;
        a = a * 0.5;
        b = b * 0.5;
    }
    auto const [n, n_error] = sd::two_sum(x, -a);
    auto const [d, d_error] = sd::two_sum(b, -a);
    return divide(n, n_error, d, d_error);
}

// a + p (b − a), p in [0, 1], a < b finite, rounded once.
constexpr double interpolate(double a, double b, double p) noexcept {
    double factor = 1.0;
    if (!is_finite(b - a)) {
        a = a * 0.5;
        b = b * 0.5;
        factor = 2.0;
    }
    auto const [d, d_error] = sd::two_sum(b, -a); // b − a exactly
    int const e = xd::exponent_of(d);
    double const dn = xd::scale(d, -e); // in [1, 2)
    double const dl = xd::scale(d_error, -e);
    int shift = e;
    double pp = p;
    if (p != 0 && p < 0x1p-800) { // the product kept far from the subnormals
        pp = p * 0x1p400;
        shift -= 400;
    }
    auto const [m, m_error] = sd::two_product(pp, dn);
    double const tail = m_error + pp * dl;
    auto const [s, s_error] = sd::two_sum(a, xd::scale(m, shift));
    return (s + (s_error + xd::scale(tail, shift))) * factor;
}

// log(hi + lo), hi > 0: log(hi) + lo/hi, within an ulp.
constexpr double log_dd(double hi, double lo) noexcept {
    return sd::log_of(hi) + lo / hi;
}

// A 64-bit integer as the exact sum of two doubles (the second zero below 2^53).
constexpr double_double exact_split(std::uint64_t v) noexcept {
    if (v < (std::uint64_t{1} << 53)) {
        return {static_cast<double>(v), 0.0};
    }
    return {static_cast<double>(v & ~std::uint64_t{0x7ff}), static_cast<double>(v & 0x7ff)};
}

// (k_hi + k_lo)(l_hi + l_lo) in double-double: k an exact integer, l any.
constexpr double_double times(double_double k, double_double l) noexcept {
    auto const [p, p_error] = xd::product(k.hi, magnitude(l.hi));
    double const signed_p = l.hi < 0 ? -p : p;
    double const signed_error = l.hi < 0 ? -p_error : p_error;
    return sd::fast_two_sum(signed_p, signed_error + (k.hi * l.lo + k.lo * l.hi));
}

// ⌈hi + lo⌉, 0 ≤ hi + lo < 2^63, as an integer.
constexpr std::uint64_t ceiling(double hi, double lo) noexcept {
    auto const n = static_cast<std::uint64_t>(hi); // ⌊hi⌋, exact in double
    if (static_cast<double>(n) < hi) {             // hi not an integer: lo crosses no integer
        return n + 1;
    }
    // hi an integer: ⌈hi + lo⌉ = hi + ⌈lo⌉ (lo may exceed 1 when hi ≥ 2^54).
    auto const m = static_cast<std::int64_t>(lo); // truncated toward 0
    std::int64_t const c = (lo > 0 && static_cast<double>(m) < lo) ? m + 1 : m;
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(n) + c);
}

// e^x − 1 rounded once, x in [−40, 1].
constexpr double expm1_dd(double x_hi, double x_lo) noexcept {
    auto const [hi, lo] = xd::expm1_double_double(x_hi, x_lo);
    return hi + lo;
}

// Constants in double-double (hi + lo within 2^−106 of the value; checked against mpmath by
// tools/references/probability.py).
inline constexpr double inv_sqrt_2pi_hi = 0x1.9884533d43651p-2, inv_sqrt_2pi_lo = -0x1.cbc0d30ebfd15p-56; // 1/√(2π)
inline constexpr double half_log_2pi_hi = 0x1.d67f1c864beb5p-1, half_log_2pi_lo = -0x1.65b5a1b7ff5dfp-55; // log(2π)/2

// Sign of v − d, v ≥ 0 with its exponent apart, d ≥ 0 in double-double.
constexpr int compare(scaled const& v, double_double d) noexcept {
    if (d.hi == 0) {
        return v.hi == 0 ? 0 : 1;
    }
    if (v.hi == 0) {
        return -1;
    }
    scaled const r = v / xd::normalized(d.hi, d.lo); // v/d = (hi + lo) 2^e
    if (r.e != 0) {
        return r.e < 0 ? -1 : 1;
    }
    if (r.hi != 1.0) {
        return r.hi < 1.0 ? -1 : 1;
    }
    return r.lo < 0 ? -1 : r.lo > 0 ? 1 : 0;
}

// F ≥ p, given value = F when is_f, value = 1 − F otherwise.
constexpr bool at_least(scaled const& value, bool is_f, double p) noexcept {
    if (is_f) {
        return compare(value, {p, 0.0}) >= 0;
    }
    auto const [q_hi, q_lo] = sd::two_sum(1.0, -p); // 1 − p, exactly
    return compare(value, {q_hi, q_lo}) <= 0;       // 1 − F ≤ 1 − p
}

// The least k of [low, high] with ge(k), 0 ≤ low ≤ high, ge nondecreasing and ge(high) true: an
// exponential search from the guess, then bisection. The steps double without overflow: a step
// never exceeds high − low.
template <class I, class Ge>
constexpr I smallest_true(I guess, I low, I high, Ge ge) {
    guess = guess < low ? low : guess > high ? high : guess;
    auto const doubled = [&](I step) { return step > (high - low) / 2 ? static_cast<I>(high - low) : static_cast<I>(step * 2); };
    I below = low;
    I above = high; // ge(above) is true; ge(below) is false once known
    if (ge(guess)) {
        above = guess;
        I step = 1;
        for (;;) {
            if (above == low) {
                return low;
            }
            I const probe = above - low > step ? static_cast<I>(above - step) : low;
            if (!ge(probe)) {
                below = probe;
                break;
            }
            above = probe;
            step = doubled(step);
        }
    } else {
        below = guess;
        I step = 1;
        for (;;) {
            if (high - below <= step) {
                above = high;
                break;
            }
            I const probe = static_cast<I>(below + step);
            if (ge(probe)) {
                above = probe;
                break;
            }
            below = probe;
            step = doubled(step);
        }
    }
    while (above - below > 1) { // ge(below) false, ge(above) true
        I const middle = static_cast<I>(below + (above - below) / 2);
        if (ge(middle)) {
            above = middle;
        } else {
            below = middle;
        }
    }
    return above;
}

} // namespace lever::probability::detail

LEVER_FPA_PROTECTED_END
