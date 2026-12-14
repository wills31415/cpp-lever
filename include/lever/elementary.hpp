// Elementary functions (L3 Realizations, M4 Analysis), correctly rounded for float and double, in
// namespace lever, with the names of <cmath>:
//
//   exponentials and logarithms   exp, exp2, expm1, log, log2, log10, log1p
//   powers                        pow
//   trigonometric functions       sin, cos, tan, asin, acos, atan, atan2
//   hyperbolic functions          sinh, cosh, tanh, asinh, acosh, atanh
//
//   double y = lever::exp(1.0);        // e, correctly rounded: the same bits everywhere
//   float  z = lever::atan2(1.0f, -1.0f);
//
// Each result is the exact value rounded to nearest, ties to even (Ziv's method: a fast phase in
// double-double, an accurate phase in multiprecision fixed point), constexpr, and identical on every
// compiler, platform and option set (charter R3); exceptional values follow IEEE 754 and Annex F of
// the C standard. Qualify the calls (lever::exp): with `using namespace lever`, exp(2.0) is
// ambiguous with ::exp of <math.h>, which is not correctly rounded. Design: design/decisions.md S13.
// On families — arrays, random variables, a type of the user that defines the protocol lever_map of
// <lever/core/pointwise.hpp> — pointwise, with the headers of the two libraries (S53).
// On enclosures (certified numbers: the protocol of <lever/core/enclosure.hpp>) and complex numbers
// (<lever/core/complex_number.hpp>), with the headers of the two libraries (S53); on real numbers:
// with <lever/real.hpp> itself (S17, S53). The named constants (lever::numbers::pi_v…): <lever/numbers.hpp>,
// included here (S53).
#pragma once

#include <lever/elementary/certified.hpp>
#include <lever/elementary/complex.hpp>
#include <lever/elementary/complex_formulas.hpp>
#include <lever/elementary/complex_power.hpp>
#include <lever/elementary/exponential.hpp>
#include <lever/elementary/hyperbolic.hpp>
#include <lever/elementary/pointwise.hpp>
#include <lever/elementary/trigonometric.hpp>
#include <lever/numbers.hpp>
