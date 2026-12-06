// Sets (N1 Theories, M0 Logic and sets; design/decisions.md S20).
//
//   lever::sets::interval<T>          an interval of the line: bounds included, excluded
//                                     (sets::open(a)) or infinite (±sets::infinity); membership
//                                     decided (bool) or not (lever::tribool), inclusion, equality,
//                                     intersection, convex hull
//   lever::sets::discrete_order<T>    whether intervals with bounds of type T are sets of integers
//
// The conformance suite of the operations on sets is included where it is used:
// <lever/sets/conformance.hpp>.
#pragma once

#include <lever/sets/discrete.hpp>
#include <lever/sets/infinity.hpp>
#include <lever/sets/interval.hpp>
