// Special functions (L3 Realizations, M4 Analysis), for float and double, in namespace lever, with
// the names of <cmath> where it has them, of Boost.Math otherwise:
//
//   error function (DLMF 7)                erf, erfc, erf_inv, erfc_inv
//   gamma function (DLMF 5)                tgamma, lgamma, digamma
//   incomplete gamma functions (DLMF 8)    gamma_p, gamma_q, gamma_p_inv, gamma_q_inv
//   beta functions (DLMF 5.12, 8.17)       beta, lbeta, ibeta, ibetac, ibeta_inv, ibetac_inv
//   modified Bessel function (DLMF 10.25)  cyl_bessel_i
//
//   double p = lever::erfc(3.0, lever::approximate);   // within 0.51 ulp
//   float  g = lever::lgamma(0.5f, lever::approximate);
//   lever::erfc(3.0);                                  // refused: no correctly rounded erfc yet
//
// Each is approximate, asked for with lever::approximate (design/decisions.md S27), with a published
// bound on its forward error, in ulps of the exact value: 0.51
// ulp in double, 1/2 + 2^-28 ulp in float (the double result rounded once), measured against mpmath
// and not proven (charter §2.1), each header saying where; lgamma and digamma of a negative argument
// are accurate in absolute value only near their zeros, lbeta near the curve B(a, b) = 1. Constexpr
// (the incomplete functions and I_ν may need raised constant-evaluation step limits: their headers
// say how many steps); the same bits for the same build, the same result up to the bound elsewhere
// (charter R3). Exceptional values follow Annex F of the C standard where it defines
// the function. Qualify the calls (lever::erf): with `using namespace lever`, erf(2.0) is ambiguous
// with ::erf of <math.h>. Design: design/decisions.md S15, S18.
#pragma once

#include <lever/special/bessel.hpp>
#include <lever/special/beta.hpp>
#include <lever/special/error_function.hpp>
#include <lever/special/gamma.hpp>
#include <lever/special/incomplete_gamma.hpp>
#include <lever/special/pointwise.hpp>
