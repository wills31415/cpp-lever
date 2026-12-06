// Measure theory (N4 Constructions, M4 Analysis; design/decisions.md S20).
//
//   extended_nonnegative<K>            [0, +∞] over an exact ordered ring K: the values of a measure
//   measure<M>, total_mass(μ)          a measure on the line, given by μ(I) for every interval I
//   lebesgue<K>, counting_measure<Z>,  Lebesgue's measure, the counting measure on ℤ, Dirac's δₓ
//   dirac(x)
//   c * μ, μ + ν, restriction(μ, B),   constructions of measures
//   pushforward(μ, affine_map<K>(a, b))
//
// The conformance suite of a measure is included where it is used:
// <lever/measure_theory/conformance.hpp>.
#pragma once

#include <lever/measure_theory/constructions.hpp>
#include <lever/measure_theory/extended.hpp>
#include <lever/measure_theory/measure.hpp>
#include <lever/measure_theory/measures.hpp>
