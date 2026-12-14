// The elementary functions on certified numbers (design/decisions.md S14, S53): lever::exp(x) encloses
// the exponential of the number that x encloses, and likewise exp2, expm1, log, log2, log10, log1p,
// pow, sin, cos, tan, asin, acos, atan, atan2, sinh, cosh, tanh, asinh, acosh and atanh, with the
// names of <lever/elementary_functions>.
//
//     lever::certified<double> const x = 2;
//     lever::exp(x); lever::log(x); lever::sin(x); lever::atan2(x, x); lever::pow(x, x);
//
// Guarantee "certified" (charter §2.2): the result contains the exact value of the function at every
// point of the argument's enclosure. Each bound comes from the correctly rounded value r of the
// function at a bound of the argument (<lever/elementary_functions>, proven): the exact value lies
// between the neighbours of r, so each bound lies within one ulp of the tightest enclosure, and is r
// itself where a theorem makes the value a floating-point number (exp(0) = 1, log(1) = 0,
// exp2(n) = 2^n, log2(2^n) = n, log10(10^n) = n, sin(0) = 0, cos(0) = 1, sinh(0) = tanh(0) = 0,
// cosh(0) = 1, asinh(0) = atanh(0) = acosh(1) = 0, asin(0) = acos(1) = 0, pow(x, 1) = x, pow(x, n)
// for an integer |n| ≤ 64 when x^n is a floating-point number, …; by
// Lindemann–Weierstrass, exp, log, sin, cos, tan and atan take no other floating-point value at a
// floating-point argument): the image of such a point is a point. Elsewhere (pow at a non-integer
// exponent, say) the bound is the neighbour, even when the value happens to be exact. Ranges are kept: exp ≥ 0,
// expm1 ≥ −1, sin and cos in [−1, 1], cosh ≥ 1, tanh in [−1, 1]. Cost: one or two evaluations of the function per bound (sin
// and cos also locate the quarter periods), as <lever/elementary_functions>.
//
// Domains (charter §4.4 case 3 and §2.1): an enclosure entirely outside the domain throws
// lever::outside_domain (log of [−2, 0], acosh of [0, 0.5], atanh of [1, 2], asin of [2, 3], atan2 of
// the point (0, 0)); one that straddles its edge throws lever::undecidable (log of [−1, 2], acosh of
// [0, 2], atanh of [0, 1], acos of [0, 2], tan of an enclosure that contains a pole, atan2 of a box that contains the origin or meets
// the cut y = 0, x < 0). pow(x, y) has a real exponent: x ≥ 0, and
// x > 0 unless y > 0 (charter §5.5); integer and rational exponents of certified numbers, which
// accept a negative base, are to come.
//
// For every type of the protocol of enclosures (<lever/notions/core/enclosure.hpp>: lever::certified<F>
// declares it), without including it: part of <lever/elementary_functions>, and lever::exp(x) works with the
// headers of the two libraries, in any order (S53).
#pragma once

#include <lever/notions/core/enclosure.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/elementary_functions/exponential.hpp>
#include <lever/notions/elementary_functions/hyperbolic.hpp>
#include <lever/notions/elementary_functions/trigonometric.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>
#include <lever/notions/logic/undecidable.hpp>

#include <bit>
#include <cstdint>
#include <limits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary_functions::detail {
namespace fpa = floating_point_arithmetic;

// The enclosure [low, high] of the type X, through its access (S14: never from a user's bounds).
template <class X>
constexpr std::remove_cvref_t<X> enclose(enclosure_bounds_t<X> low, enclosure_bounds_t<X> high) {
    return enclosure_access_t<X>::from_bounds(low, high);
}

// The bounds of the exact value of a function whose correct rounding is r: r itself when the value
// is exact, its neighbours otherwise.
template <class F>
constexpr F down_from(F r, bool exact) noexcept {
    return exact ? r : fpa::detail::next_down(r);
}

template <class F>
constexpr F up_from(F r, bool exact) noexcept {
    return exact ? r : fpa::detail::next_up(r);
}

// At an infinite bound t of the argument, r is the limit of the function there; when that limit is
// 0, −1 or ±∞, it is exact, and a valid bound since the number itself is finite.
template <class F>
constexpr bool exact_limit(F t, F r) noexcept {
    return !fpa::detail::is_finite(t) && (fpa::detail::is_zero(r) || !fpa::detail::is_finite(r) || r == F(-1));
}

template <class F>
constexpr F at_least(F x, F floor) noexcept {
    return x < floor ? floor : x;
}

template <class F>
constexpr F at_most(F x, F ceiling) noexcept {
    return ceiling < x ? ceiling : x;
}

// The image of x by an increasing function f, `exact(t, f(t))` telling when f(t) is exact.
template <class X, class Function, class Exact>
constexpr X increasing(X const& x, Function f, Exact exact) {
    using F = enclosure_bounds_t<X>;
    F const low = f(x.lower());
    F const high = f(x.upper());
    return enclose<X>(down_from(low, exact(x.lower(), low)), up_from(high, exact(x.upper(), high)));
}

// Whether t is an integer (finite).
template <class F>
constexpr bool is_integral(F t) noexcept {
    if (!fpa::detail::is_finite(t)) {
        return false;
    }
    if (fpa::detail::exponent_of(t) >= fpa::detail::fraction_bits<F>) {
        return true;
    }
    return t == static_cast<F>(static_cast<std::int64_t>(t)); // |t| < 2^52
}

// The domain (edge, +∞) of a logarithm: entirely outside, lever::outside_domain; across its edge,
// lever::undecidable.
template <class X>
constexpr void require_above(X const& x, enclosure_bounds_t<X> edge, char const* outside) {
    if (x.upper() <= edge) {
        throw lever::outside_domain(outside);
    }
    if (x.lower() <= edge) {
        throw undecidable();
    }
}

// The open domain (low, high) (atanh: (−1, 1)): entirely outside, lever::outside_domain; across an
// edge, lever::undecidable.
template <class X>
constexpr void require_between(X const& x, enclosure_bounds_t<X> low, enclosure_bounds_t<X> high, char const* outside) {
    if (x.upper() <= low || high <= x.lower()) {
        throw lever::outside_domain(outside);
    }
    if (x.lower() <= low || high <= x.upper()) {
        throw undecidable();
    }
}

// The closed domain [low, high] (acosh: [1, +∞), asin and acos: [−1, 1]): entirely outside,
// lever::outside_domain; across an edge, lever::undecidable.
template <class X>
constexpr void require_within(X const& x, enclosure_bounds_t<X> low, enclosure_bounds_t<X> high, char const* outside) {
    if (x.upper() < low || high < x.lower()) {
        throw lever::outside_domain(outside);
    }
    if (x.lower() < low || high < x.upper()) {
        throw undecidable();
    }
}

// The quarter periods that contain t: the integers k with k·π/2 ≤ t < (k + 1)·π/2 lie in [low,
// high] (π/2 itself enclosed in two doubles); false when |t| is too large to locate them.
struct quadrants {
    std::int64_t low, high;
};

constexpr bool locate(double t, quadrants& q) noexcept {
    constexpr double half_pi_down = 0x1.921fb54442d18p0; // < π/2
    constexpr double half_pi_up = 0x1.921fb54442d19p0;   // > π/2
    if (!fpa::detail::is_finite(t) || t > 0x1p50 || t < -0x1p50) {
        return false;
    }
    double const a = fpa::divide(t, half_pi_down, fpa::toward_negative);
    double const b = fpa::divide(t, half_pi_up, fpa::toward_negative);
    double const c = fpa::divide(t, half_pi_down, fpa::toward_positive);
    double const d = fpa::divide(t, half_pi_up, fpa::toward_positive);
    auto const floor_of = [](double u) {
        auto const k = static_cast<std::int64_t>(u); // |u| < 2^50
        return static_cast<double>(k) > u ? k - 1 : k;
    };
    q = {floor_of(a < b ? a : b), floor_of(c > d ? c : d)};
    return true;
}

// sin (shift 0) or cos (shift 1) of x: the values at the bounds, and ±1 when an extremum j·π/2 may
// lie inside (sin: j ≡ 1 (max) or 3 (min) modulo 4; cos: j ≡ 0 or 2). The exact value at a
// floating-point t is f(t) only for t = 0.
template <class X, class Function>
constexpr X periodic(X const& x, Function f, int shift) {
    using F = enclosure_bounds_t<X>;
    auto const exact = [](F t, F) { return fpa::detail::is_zero(t); };
    F const one(1);
    F const at_lower = f(x.lower());
    F const at_upper = f(x.upper());
    if (x.lower() == x.upper()) { // a point: no extremum strictly inside
        return enclose<X>(at_least(down_from(at_lower, exact(x.lower(), at_lower)), -one),
                                   at_most(up_from(at_lower, exact(x.lower(), at_lower)), one));
    }
    quadrants qa{}, qb{};
    if (!locate(static_cast<double>(x.lower()), qa) || !locate(static_cast<double>(x.upper()), qb) ||
        qb.high - qa.low >= 4) {
        return enclose<X>(-one, one);
    }
    F const down_lower = down_from(at_lower, exact(x.lower(), at_lower));
    F const down_upper = down_from(at_upper, exact(x.upper(), at_upper));
    F const up_lower = up_from(at_lower, exact(x.lower(), at_lower));
    F const up_upper = up_from(at_upper, exact(x.upper(), at_upper));
    F low = down_lower < down_upper ? down_lower : down_upper;
    F high = up_lower < up_upper ? up_upper : up_lower;
    for (std::int64_t j = qa.low + 1; j <= qb.high; ++j) {
        auto const r = ((j + shift) % 4 + 4) % 4;
        if (r == 1) {
            high = one;
        } else if (r == 3) {
            low = -one;
        }
    }
    return enclose<X>(at_least(low, -one), at_most(high, one));
}

// 10^n exactly for 0 ≤ n ≤ 22 (binary64) or 10 (binary32), the powers of ten that are
// floating-point numbers; 0 otherwise.
template <class F>
constexpr F exact_power_of_ten(F n) noexcept {
    int const largest = std::numeric_limits<F>::digits == 53 ? 22 : 10;
    if (!is_integral(n) || n < F(0) || n > static_cast<F>(largest)) {
        return F(0);
    }
    F p(1);
    for (int i = 0; i < static_cast<int>(n); ++i) {
        p *= F(10); // exact: 5^22 < 2^53, 5^10 < 2^24
    }
    return p;
}

// Whether a^n is a floating-point number of F, for a > 0 finite and an integer n, 0 < |n| ≤ 64:
// with a = m · 2^e, m odd, a^n = m^n · 2^(en) is one exactly when m^n fits the significand (m = 1 for
// n < 0) and its bits lie within the exponent range, subnormals included. Exact integer arithmetic on
// the significand: no rational needed.
template <class F>
constexpr bool exact_power(F a, int n) noexcept {
    using U = fpa::detail::bits_of<F>;
    constexpr int p = fpa::detail::precision<F>;
    U const bits = fpa::detail::magnitude(a);
    U const fraction = bits & ((U{1} << fpa::detail::fraction_bits<F>) - 1);
    int const biased = static_cast<int>(bits >> fpa::detail::fraction_bits<F>);
    std::uint64_t m = biased == 0 ? fraction : (fraction | (U{1} << fpa::detail::fraction_bits<F>));
    // a = m · 2^e: e the exponent of the significand's last bit (normal: biased − bias − (p − 1)).
    long e = biased == 0 ? static_cast<long>(fpa::detail::min_exponent<F> - fpa::detail::fraction_bits<F>)
                         : static_cast<long>(biased) - (1 - fpa::detail::min_exponent<F>) - fpa::detail::fraction_bits<F>;
    while ((m & 1) == 0) {
        m >>= 1;
        ++e;
    }
    std::uint64_t power = 1;
    if (n < 0) {
        if (m != 1) {
            return false; // 1/m^|n| has infinitely many bits
        }
    } else {
        for (int i = 0; i < n; ++i) {
            if (power > (std::uint64_t{1} << p) / m) {
                return false; // m^n would have more bits than the significand holds
            }
            power *= m; // ≤ 2^p: no overflow
            if (power >> p != 0) {
                return false;
            }
        }
    }
    long const low = e * n;                                   // the exponent of the last bit
    long const high = low + std::bit_width(power) - 1;         // of the first bit
    return low >= static_cast<long>(fpa::detail::min_exponent<F> - fpa::detail::fraction_bits<F>) &&
           high <= static_cast<long>(std::numeric_limits<F>::max_exponent - 1);
}

} // namespace lever::elementary_functions::detail

LEVER_FPA_PROTECTED_END

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

// e^x, 2^x and e^x − 1: increasing on ℝ; exact at 0 (and 2^n at integers), at −∞ the limits 0 and −1.
template <enclosure X>
constexpr X exp(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    auto const r = increasing(x, [](F t) { return lever::exp(t); },
                              [](F t, F v) { return floating_point_arithmetic::detail::is_zero(t) || exact_limit(t, v); });
    return enclose<X>(at_least(r.lower(), F(0)), r.upper());
}

template <enclosure X>
constexpr X exp2(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    auto const r = increasing(x, [](F t) { return lever::exp2(t); }, [](F t, F v) {
        // 2^n is exact for an integer n when the result is neither 0 nor ∞ (no underflow, no overflow).
        return exact_limit(t, v) || (is_integral(t) && !floating_point_arithmetic::detail::is_zero(v) && floating_point_arithmetic::detail::is_finite(v));
    });
    return enclose<X>(at_least(r.lower(), F(0)), r.upper());
}

template <enclosure X>
constexpr X expm1(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    auto const r = increasing(x, [](F t) { return lever::expm1(t); },
                              [](F t, F v) { return floating_point_arithmetic::detail::is_zero(t) || exact_limit(t, v); });
    return enclose<X>(at_least(r.lower(), F(-1)), r.upper());
}

// Logarithms: increasing on their domain (0, +∞) ((−1, +∞) for log1p).
template <enclosure X>
constexpr X log(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_above(x, F(0), "lever::log: the logarithm of a number that is not positive");
    return increasing(x, [](F t) { return lever::log(t); },
                      [](F t, F v) { return t == F(1) || exact_limit(t, v); });
}

template <enclosure X>
constexpr X log2(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_above(x, F(0), "lever::log2: the logarithm of a number that is not positive");
    return increasing(x, [](F t) { return lever::log2(t); }, [](F t, F v) {
        return exact_limit(t, v) ||
               (floating_point_arithmetic::detail::is_finite(t) && floating_point_arithmetic::detail::two_to<F>(floating_point_arithmetic::detail::exponent_of(t)) == t); // 2^n
    });
}

template <enclosure X>
constexpr X log10(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_above(x, F(0), "lever::log10: the logarithm of a number that is not positive");
    return increasing(x, [](F t) { return lever::log10(t); },
                      [](F t, F v) { return exact_limit(t, v) || exact_power_of_ten(v) == t; }); // 10^n
}

template <enclosure X>
constexpr X log1p(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_above(x, F(-1), "lever::log1p: the logarithm of a number that is not greater than −1");
    return increasing(x, [](F t) { return lever::log1p(t); },
                      [](F t, F v) { return floating_point_arithmetic::detail::is_zero(t) || exact_limit(t, v); });
}

// sinh and tanh: increasing on ℝ, exact at 0; at an infinite bound, the limits ±∞ and ±1 (valid bounds:
// the number itself is finite). cosh: decreasing then increasing, its minimum 1 at 0.
template <enclosure X>
constexpr X sinh(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    return increasing(x, [](F t) { return lever::sinh(t); },
                      [](F t, F v) { return floating_point_arithmetic::detail::is_zero(t) || exact_limit(t, v); });
}

template <enclosure X>
constexpr X tanh(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    auto const r = increasing(x, [](F t) { return lever::tanh(t); },
                              [](F t, F) { return floating_point_arithmetic::detail::is_zero(t) || !floating_point_arithmetic::detail::is_finite(t); });
    return enclose<X>(at_least(r.lower(), F(-1)), at_most(r.upper(), F(1)));
}

template <enclosure X>
constexpr X cosh(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    auto const exact = [](F t, F v) { return floating_point_arithmetic::detail::is_zero(t) || exact_limit(t, v); };
    F const at_lower = lever::cosh(x.lower());
    F const at_upper = lever::cosh(x.upper());
    F const up_lower = up_from(at_lower, exact(x.lower(), at_lower));
    F const up_upper = up_from(at_upper, exact(x.upper(), at_upper));
    F const high = up_lower < up_upper ? up_upper : up_lower;
    F low(1);
    if (F(0) < x.lower()) {
        low = down_from(at_lower, exact(x.lower(), at_lower));
    } else if (x.upper() < F(0)) {
        low = down_from(at_upper, exact(x.upper(), at_upper));
    }
    return enclose<X>(at_least(low, F(1)), high);
}

// asinh: increasing on ℝ, exact at 0, its limits ±∞ at ±∞. acosh: increasing on its domain [1, +∞),
// exact at 1. atanh: increasing on its domain (−1, 1), exact at 0.
template <enclosure X>
constexpr X asinh(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    return increasing(x, [](F t) { return lever::asinh(t); },
                      [](F t, F v) { return floating_point_arithmetic::detail::is_zero(t) || exact_limit(t, v); });
}

template <enclosure X>
constexpr X acosh(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_within(x, F(1), std::numeric_limits<F>::infinity(), "lever::acosh: the inverse hyperbolic cosine of a number below 1");
    auto const r = increasing(x, [](F t) { return lever::acosh(t); },
                              [](F t, F v) { return t == F(1) || exact_limit(t, v); });
    return enclose<X>(at_least(r.lower(), F(0)), r.upper());
}

template <enclosure X>
constexpr X atanh(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_between(x, F(-1), F(1), "lever::atanh: the inverse hyperbolic tangent of a number outside (−1, 1)");
    return increasing(x, [](F t) { return lever::atanh(t); }, [](F t, F) { return floating_point_arithmetic::detail::is_zero(t); });
}

// asin: increasing on its domain [−1, 1], exact at 0; acos: decreasing there, exact at 1 (their values
// at ±1, ±π/2 and π, are not floating-point numbers).
template <enclosure X>
constexpr X asin(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_within(x, F(-1), F(1), "lever::asin: the inverse sine of a number outside [−1, 1]");
    return increasing(x, [](F t) { return lever::asin(t); }, [](F t, F) { return floating_point_arithmetic::detail::is_zero(t); });
}

template <enclosure X>
constexpr X acos(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    require_within(x, F(-1), F(1), "lever::acos: the inverse cosine of a number outside [−1, 1]");
    F const at_upper = lever::acos(x.upper());
    F const at_lower = lever::acos(x.lower());
    return enclose<X>(at_least(down_from(at_upper, x.upper() == F(1)), F(0)), up_from(at_lower, x.lower() == F(1)));
}

// atan: increasing on ℝ, exact at 0 only (its limits ±π/2 are not floating-point numbers).
template <enclosure X>
constexpr X atan(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    return increasing(x, [](F t) { return lever::atan(t); }, [](F t, F) { return floating_point_arithmetic::detail::is_zero(t); });
}

template <enclosure X>
constexpr X sin(X const& x) {
    using F = enclosure_bounds_t<X>;
    return elementary_functions::detail::periodic(x, [](F t) { return lever::sin(t); }, 0);
}

template <enclosure X>
constexpr X cos(X const& x) {
    using F = enclosure_bounds_t<X>;
    return elementary_functions::detail::periodic(x, [](F t) { return lever::cos(t); }, 1);
}

// tan: increasing between its poles (2k + 1)·π/2. An enclosure that may contain a pole:
// lever::undecidable (the number may be the pole, where tan is not defined; a floating-point number
// never is one, so a point always has a value).
template <enclosure X>
constexpr X tan(X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    auto const exact = [](F t, F) { return floating_point_arithmetic::detail::is_zero(t); };
    if (x.lower() != x.upper()) {
        quadrants qa{}, qb{};
        if (!locate(static_cast<double>(x.lower()), qa) || !locate(static_cast<double>(x.upper()), qb)) {
            throw undecidable();
        }
        for (std::int64_t j = qa.low + 1; j <= qb.high; ++j) {
            if ((j % 2 + 2) % 2 == 1) {
                throw undecidable();
            }
        }
    }
    return increasing(x, [](F t) { return lever::tan(t); }, exact);
}

// x^y for a real exponent y (charter §5.5): defined for x > 0, and for x = 0 when y > 0. Monotone in
// each variable, so its extremes over the box are at the corners.
template <enclosure X>
constexpr X pow(X const& x, X const& y) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    constexpr F unbounded = std::numeric_limits<F>::infinity();
    if (x.upper() < F(0) || (floating_point_arithmetic::detail::is_zero(x.upper()) && y.upper() <= F(0))) {
        throw lever::outside_domain("lever::pow: a real power of a negative number, or of 0 with an exponent ≤ 0");
    }
    if (x.lower() < F(0) || (floating_point_arithmetic::detail::is_zero(x.lower()) && y.lower() <= F(0))) {
        throw undecidable();
    }
    if (!floating_point_arithmetic::detail::is_finite(x.upper()) || !floating_point_arithmetic::detail::is_finite(y.lower()) ||
        !floating_point_arithmetic::detail::is_finite(y.upper())) {
        return enclose<X>(F(0), unbounded);
    }
    // a^b exact: 1^b, a^0, a^1, 0^b for b > 0, and a^n for an integer |n| ≤ 64 when r, neither 0 nor
    // ∞, is a^n: a^n is a floating-point number (exact_power).
    auto const exact = [](F a, F b, F r) {
        if (a == F(1) || floating_point_arithmetic::detail::is_zero(b) || b == F(1) || floating_point_arithmetic::detail::is_zero(a)) {
            return true;
        }
        if (!is_integral(b) || b < F(-64) || F(64) < b || floating_point_arithmetic::detail::is_zero(r) || !floating_point_arithmetic::detail::is_finite(r)) {
            return false;
        }
        return exact_power(a, static_cast<int>(b));
    };
    F const as[2] = {x.lower(), x.upper()};
    F const bs[2] = {y.lower(), y.upper()};
    F low = unbounded;
    F high = -unbounded;
    for (F const a : as) {
        for (F const b : bs) {
            F const r = lever::pow(a, b);
            bool const is_exact = exact(a, b, r);
            F const down = down_from(r, is_exact);
            F const up = up_from(r, is_exact);
            low = down < low ? down : low;
            high = high < up ? up : high;
        }
    }
    return enclose<X>(at_least(low, F(0)), high);
}

// atan2(y, x): the angle of the point (x, y) in (−π, π]. Over a box that neither contains the origin
// nor meets the cut (y = 0, x < 0), the angle is continuous and its extremes are at the corners;
// otherwise lever::undecidable, and lever::outside_domain for the point (0, 0) itself.
template <enclosure X>
constexpr X atan2(X const& y, X const& x) {
    using F = enclosure_bounds_t<X>;
    using namespace elementary_functions::detail;
    constexpr F unbounded = std::numeric_limits<F>::infinity();
    bool const x_may_be_zero = x.lower() <= F(0) && F(0) <= x.upper();
    bool const y_may_be_zero = y.lower() <= F(0) && F(0) <= y.upper();
    if (x_may_be_zero && y_may_be_zero) {
        if (floating_point_arithmetic::detail::is_zero(x.lower()) && floating_point_arithmetic::detail::is_zero(x.upper()) && floating_point_arithmetic::detail::is_zero(y.lower()) &&
            floating_point_arithmetic::detail::is_zero(y.upper())) {
            throw lever::outside_domain("lever::atan2: the angle of the origin is not defined");
        }
        throw undecidable();
    }
    if (x.lower() < F(0) && y.lower() < F(0) && F(0) <= y.upper()) {
        throw undecidable(); // the box meets the cut: the angle may be π or near −π
    }
    F const ys[2] = {y.lower(), y.upper()}; // +0, never −0: a zero ordinate gives +0 or π
    F const xs[2] = {x.lower(), x.upper()};
    F low = unbounded;
    F high = -unbounded;
    for (F const b : ys) {
        for (F const a : xs) {
            F const r = lever::atan2(b, a);
            bool const is_exact = floating_point_arithmetic::detail::is_zero(b) && a > F(0); // atan2(0, a > 0) = 0
            F const down = down_from(r, is_exact);
            F const up = up_from(r, is_exact);
            low = down < low ? down : low;
            high = high < up ? up : high;
        }
    }
    return enclose<X>(low, high);
}

} // namespace lever

LEVER_FPA_PROTECTED_END
