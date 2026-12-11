// Generators (L2, substrate): the sources of random bits, entirely specified, hence the same words
// on every platform, compiler and option set, and in constant evaluation (design/decisions.md S16).
//
//   philox4x64     counter-based (Philox4x64-10): seek in O(1), substreams indexed by the identity
//                  of the variables; the generator of draws that do not depend on the scheduling
//   splitmix64     counter-based Weyl sequence; seeds the others
//   xoshiro256pp   fast and sequential; jumps of 2^128 and 2^192 words
//   pcg64          PCG XSL RR 128/64; 2^127 streams, advance in O(log n)
//
// Each satisfies lever::generators::bit_generator (and the standard's
// uniform_random_bit_generator): 64-bit words, min() = 0, max() = 2^64 − 1. They are statistically
// good, not cryptographic. The draws with an exact law are in <lever/random.hpp>.
#pragma once

#include <lever/generators/bit_generator.hpp>
#include <lever/generators/pcg64.hpp>
#include <lever/generators/philox4x64.hpp>
#include <lever/generators/splitmix64.hpp>
#include <lever/generators/xoshiro256pp.hpp>
