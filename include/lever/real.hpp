// Computable real numbers (N3 Realizations, M2 Numbers): lever::real, a real number kept as the
// graph of its computation and evaluated on demand at increasing precision, never rounded: + − × ÷,
// sqrt, abs, integer powers, three-valued comparisons (lever::tribool), the correct rounding to float
// and double when decidable, and the tightest certified enclosure (design/decisions.md S17); the
// elementary functions on reals and the named constants as reals (lever::numbers::pi_v<real>), here
// (S53).
#pragma once

#include <lever/real/functions.hpp>
#include <lever/real/real.hpp>
