// The elementary functions on real numbers (design/decisions.md S17, S53): lever::exp(x) is the real
// number e^x, kept as a node of x's graph and evaluated at the precision a read asks for; likewise
// exp2, expm1, log, log2, log10, log1p, pow, sin, cos, tan, asin, acos, atan, atan2, sinh, cosh,
// tanh, asinh, acosh and atanh, with the names of <lever/elementary_functions>. And the named constants of
// <lever/numbers> as reals: lever::numbers::pi_v<lever::real>, e_v, ln2_v…
//
//     using lever::real;
//     real const x = 2;
//     static_cast<double>(lever::exp(x));           // e², correctly rounded
//     lever::exp(lever::log(real(7))) == 7;         // undecided: equal reals
//     lever::sin(lever::numbers::pi_v<real>) < 1/1000_q;   // true
//     lever::exp(lever::rational(1, 2));            // a real: ℚ is not closed under exp
//
// Guarantee "exact" (charter §2.2), as every real: a read is the correct rounding of the exact value
// of the whole expression, or lever::undecidable; the balls are computed with rigorous error bounds
// (lever/real/detail/kernels.hpp), the same on every platform. Exact values: exp(0) = 1,
// log(1) = 0, sin(0) = 0, cos(0) = 1, atan(0) = 0 are exact balls (their comparisons with 0 or 1
// are decided); by Lindemann–Weierstrass the transcendental functions take no other algebraic value
// at an algebraic argument, and those values are decided only by separation (never equal).
//
// Domains (charter §4.4 case 3): log of a real certainly ≤ 0, atan2(0, 0) (both exact zeros),
// pow(x, y) with x certainly negative or x = 0 and y ≤ 0 throw lever::outside_domain when read; an
// argument whose balls keep straddling the edge of the domain up to the ceiling makes the read
// lever::undecidable. pow(x, y) has a real exponent: x ≥ 0, and x > 0 unless y > 0 (charter §5.5);
// pow(x, k) with a machine integer k (any sign of x) is in <lever/real>. tan(x) = sin(x)/cos(x).
// asin and acos of |x| certainly > 1, acosh of x certainly < 1, atanh of x certainly outside (−1, 1)
// (±1 included) throw lever::outside_domain; asin, acos and the hyperbolic functions are their
// definitions through exp, log, sqrt and atan2 (sinh, tanh, asinh, atanh and asin of 0, cosh of 0 and
// acosh of 1 are exact balls; acos(1) = π/2 − asin(1) reads 0, its comparison with 0 undecided).
//
// Costs: a node per call; a read evaluates the series at each level it needs: about p/log p terms
// of p-bit products at p bits. exp is unbounded beyond |x| = 2^60, sin and cos beyond 2^1100 (the
// read is then lever::undecidable).
//
// Part of <lever/real> (S53): the kernels compute on the balls of lever::real and use nothing of
// lever/elementary_functions, so a real comes with its functions, as std::complex with its exp; with
// <lever/elementary_functions> too, the overloads of both apply side by side.
#pragma once

#include <lever/notions/numbers/constants.hpp>
#include <lever/notions/real/detail/kernels.hpp>
#include <lever/notions/real/real.hpp>

namespace lever {

namespace detail::reals {

inline real unary(::lever::detail::reals::unary_kernel f, real const& x) {
    return ::lever::detail::reals::real_access::unary(f, x);
}

inline real constant_real(::lever::detail::reals::constant_node const& n) {
    return real(n);
}

} // namespace detail::reals

inline real exp(real const& x) { return detail::reals::unary(detail::reals::kernels::exp, x); }

// 2^x = e^(x ln 2).
inline real exp2(real const& x) {
    return exp(x * detail::reals::constant_real(detail::reals::kernels::ln2_node));
}

// e^x − 1, exactly (the read decides it at the precision it needs, also near 0).
inline real expm1(real const& x) { return exp(x) - 1; }

// x certainly ≤ 0: lever::outside_domain when read.
inline real log(real const& x) { return detail::reals::unary(detail::reals::kernels::log, x); }

inline real log2(real const& x) {
    return log(x) / detail::reals::constant_real(detail::reals::kernels::ln2_node);
}

inline real log10(real const& x) {
    return log(x) / detail::reals::constant_real(detail::reals::kernels::ln10_node);
}

// log(1 + x), exactly.
inline real log1p(real const& x) { return log(x + 1); }

// x^y for a real exponent: x ≥ 0, and x > 0 unless y > 0.
inline real pow(real const& x, real const& y) {
    return ::lever::detail::reals::real_access::binary(detail::reals::kernels::pow, x, y);
}

inline real sin(real const& x) { return detail::reals::unary(detail::reals::kernels::sin, x); }
inline real cos(real const& x) { return detail::reals::unary(detail::reals::kernels::cos, x); }
inline real tan(real const& x) { return sin(x) / cos(x); }
inline real atan(real const& x) { return detail::reals::unary(detail::reals::kernels::atan, x); }

// The angle of (x, y) in (−π, π]; atan2(0, 0) throws lever::outside_domain when read; y possibly 0 with
// x < 0 (the cut) up to the ceiling: lever::undecidable.
inline real atan2(real const& y, real const& x) {
    return ::lever::detail::reals::real_access::binary(detail::reals::kernels::atan2, y, x);
}

// asin x = atan2(x, √(1 − x²)) and acos x = π/2 − asin x: |x| certainly > 1 throws
// lever::outside_domain when read (the square root of a negative number).
inline real asin(real const& x) { return atan2(x, sqrt(1 - x * x)); }
inline real acos(real const& x) {
    return detail::reals::constant_real(detail::reals::kernels::pi_node) / 2 - asin(x);
}

// The hyperbolic functions and their inverses, by their definitions, exactly (as expm1): the read
// decides at the precision it needs, the cancellations included (sinh near 0, asinh far below 0).
// acosh: x certainly < 1, atanh: x certainly outside (−1, 1), throw lever::outside_domain when read.
inline real sinh(real const& x) { return (exp(x) - exp(-x)) / 2; }
inline real cosh(real const& x) { return (exp(x) + exp(-x)) / 2; }
inline real tanh(real const& x) { return sinh(x) / cosh(x); }
inline real asinh(real const& x) { return log(x + sqrt(x * x + 1)); }
inline real acosh(real const& x) { return log(x + sqrt(x * x - 1)); }
inline real atanh(real const& x) { return (log(1 + x) - log(1 - x)) / 2; }

// The named constants as reals: immortal nodes, constant-initialized (no dynamic initialization),
// whose balls are computed once per level for the whole program.
namespace numbers {

#define LEVER_REAL_CONSTANT(name)                                                                              \
    template <>                                                                                              \
    inline constinit real const name##_v<real> =                                                             \
        real(::lever::detail::reals::kernels::name##_node);
LEVER_REAL_CONSTANT(e)
LEVER_REAL_CONSTANT(log2e)
LEVER_REAL_CONSTANT(log10e)
LEVER_REAL_CONSTANT(pi)
LEVER_REAL_CONSTANT(inv_pi)
LEVER_REAL_CONSTANT(inv_sqrtpi)
LEVER_REAL_CONSTANT(ln2)
LEVER_REAL_CONSTANT(ln10)
LEVER_REAL_CONSTANT(sqrt2)
LEVER_REAL_CONSTANT(sqrt3)
LEVER_REAL_CONSTANT(inv_sqrt3)
LEVER_REAL_CONSTANT(phi)
#undef LEVER_REAL_CONSTANT

} // namespace numbers

} // namespace lever
