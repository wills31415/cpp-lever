// The elementary functions on real numbers (design/decisions.md S17): lever::exp(x) is the real
// number e^x, kept as a node of x's graph and evaluated at the precision a read asks for; likewise
// exp2, expm1, log, log2, log10, log1p, pow, sin, cos, tan, atan and atan2, with the names of
// <lever/elementary.hpp>. And the named constants of <lever/elementary/constants.hpp> as reals:
// lever::numbers::pi_v<lever::real>, e_v, ln2_v…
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
// (lever/elementary/detail/balls.hpp), the same on every platform. Exact values: exp(0) = 1,
// log(1) = 0, sin(0) = 0, cos(0) = 1, atan(0) = 0 are exact balls (their comparisons with 0 or 1
// are decided); by Lindemann–Weierstrass the transcendental functions take no other algebraic value
// at an algebraic argument, and those values are decided only by separation (never equal).
//
// Domains (charter §4.4 case 3): log of a real certainly ≤ 0, atan2(0, 0) (both exact zeros),
// pow(x, y) with x certainly negative or x = 0 and y ≤ 0 throw std::domain_error when read; an
// argument whose balls keep straddling the edge of the domain up to the ceiling makes the read
// lever::undecidable. pow(x, y) has a real exponent: x ≥ 0, and x > 0 unless y > 0 (charter §5.5);
// pow(x, k) with a machine integer k (any sign of x) is in <lever/real.hpp>. tan(x) = sin(x)/cos(x).
//
// Costs: a node per call; a read evaluates the series at each level it needs: about p/log p terms
// of p-bit products at p bits. exp is unbounded beyond |x| = 2^60, sin and cos beyond 2^1100 (the
// read is then lever::undecidable).
//
// Not included by <lever/elementary.hpp> (S4): it pulls lever::real, hence certified, rational and
// integer, which the functions on float and double do not need.
#pragma once

#include <lever/elementary/constants.hpp>
#include <lever/elementary/detail/balls.hpp>
#include <lever/real/real.hpp>

namespace lever {

namespace elementary::detail {

inline real unary(::lever::detail::reals::unary_kernel f, real const& x) {
    return ::lever::detail::reals::real_access::unary(f, x);
}

inline real constant_real(::lever::detail::reals::constant_node const& n) {
    return ::lever::detail::reals::real_access::constant(n);
}

} // namespace elementary::detail

inline real exp(real const& x) { return elementary::detail::unary(elementary::detail::balls::exp, x); }

// 2^x = e^(x ln 2).
inline real exp2(real const& x) { return exp(x * elementary::detail::constant_real(elementary::detail::balls::ln2_node)); }

// e^x − 1, exactly (the read decides it at the precision it needs, also near 0).
inline real expm1(real const& x) { return exp(x) - 1; }

// x certainly ≤ 0: std::domain_error when read.
inline real log(real const& x) { return elementary::detail::unary(elementary::detail::balls::log, x); }

inline real log2(real const& x) { return log(x) / elementary::detail::constant_real(elementary::detail::balls::ln2_node); }

inline real log10(real const& x) {
    return log(x) / elementary::detail::constant_real(elementary::detail::balls::ln10_node);
}

// log(1 + x), exactly.
inline real log1p(real const& x) { return log(x + 1); }

// x^y for a real exponent: x ≥ 0, and x > 0 unless y > 0.
inline real pow(real const& x, real const& y) {
    return ::lever::detail::reals::real_access::binary(elementary::detail::balls::pow, x, y);
}

inline real sin(real const& x) { return elementary::detail::unary(elementary::detail::balls::sin, x); }
inline real cos(real const& x) { return elementary::detail::unary(elementary::detail::balls::cos, x); }
inline real tan(real const& x) { return sin(x) / cos(x); }
inline real atan(real const& x) { return elementary::detail::unary(elementary::detail::balls::atan, x); }

// The angle of (x, y) in (−π, π]; atan2(0, 0) throws std::domain_error when read; y possibly 0 with
// x < 0 (the cut) up to the ceiling: lever::undecidable.
inline real atan2(real const& y, real const& x) {
    return ::lever::detail::reals::real_access::binary(elementary::detail::balls::atan2, y, x);
}

// The named constants as reals: immortal nodes, constant-initialized (no dynamic initialization),
// whose balls are computed once per level for the whole program.
#define LEVER_REAL_CONSTANT(name)                                                                              \
    template <>                                                                                              \
    inline constinit real const numbers::name##_v<real> =                                                    \
        ::lever::detail::reals::real_access::constant(elementary::detail::balls::name##_node);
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

} // namespace lever
