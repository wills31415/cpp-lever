// Random draws (L3, M6 Randomness): draws with an exact law from the generators of the substrate,
// which this header includes (design/decisions.md S16).
//
//   random_bits(g)                64 uniform bits
//   uniform_below(n, g)           an integer uniform on [0, n)
//   uniform_int(a, b, g)          an integer uniform on [a, b]
//   uniform_real<T>(g)            U rounded down to T: each float of [0, 1) with its probability
//   uniform_dyadic<T>(g)          uniform on the multiples of 2^−p in [0, 1)
//   bernoulli_trial(num, den, g)  true with probability num/den
//   bernoulli_trial(p, g)         true with probability p, a binary64 number
//   shuffle(sequence, g)          a uniform permutation in place
//
// Draws over exact numbers — lever::integer, lever::rational, every type of the protocols of
// <lever/core/exact_number.hpp> — with the headers of the two libraries, in any order (S60):
// uniform_below(n, g) and uniform_int(a, b, g) for an unbounded integer, bernoulli_trial(p, g) for an
// exact fraction.
//
//   namespace rnd = lever::random;
//   lever::generators::philox4x64 g(2026);
//   int const die = rnd::uniform_int(1, 6, g);
//   double const u = rnd::uniform_real<double>(g.substream(7));   // the variable 7's own words
#pragma once

#include <lever/generators.hpp>
#include <lever/random/bernoulli.hpp>
#include <lever/random/exact.hpp>
#include <lever/random/shuffle.hpp>
#include <lever/random/uniform.hpp>
