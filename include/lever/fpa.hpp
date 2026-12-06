// Floating-point arithmetic (N2, substrate): the theory of binary floating-point numbers (Muller et
// al., Handbook of Floating-Point Arithmetic, 2nd ed., 2018) for float (binary32) and double
// (binary64), with its names, in namespace lever::fpa:
//
//   representation              exponent, ulp, successor, predecessor
//   error-free transformations  two_sum, fast_two_sum, two_product, unfused_mul
//   directed rounding           add, subtract, multiply, divide, sqrt, round<T>, in the direction
//                               to_nearest, toward_zero, toward_positive or toward_negative,
//                               without touching the processor's rounding mode
//   sums                        sum: correctly rounded, in a direction
//
// Every guarantee survives the compiler's options and is checked against the floating-point
// environment: <lever/fpa/environment.hpp> says how (charter §4.1; design/decisions.md S10).
#pragma once

#include <lever/fpa/environment.hpp>
#include <lever/fpa/error_free.hpp>
#include <lever/fpa/representation.hpp>
#include <lever/fpa/rounding.hpp>
#include <lever/fpa/sum.hpp>
