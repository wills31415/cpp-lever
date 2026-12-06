// Computable real numbers (N3 Realizations, M2 Numbers): lever::real, a real number kept as the
// graph of its computation and evaluated on demand at increasing precision, never rounded: + − × ÷,
// sqrt, abs, integer powers, three-valued comparisons (lever::tribool), the correct rounding to float
// and double when decidable, and the tightest certified enclosure (design/decisions.md S17). The
// elementary functions and the named constants on reals are in <lever/elementary/real.hpp>, included
// on purpose.
#pragma once

#include <lever/real/real.hpp>
