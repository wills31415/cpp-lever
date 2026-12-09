// Probability (N3 Realizations, M6 Randomness; design/decisions.md S23): the laws of probability as
// objects, and the random variables that are drawn from them.
//
//   probability_law<L>, discrete_law<L>,   what a law is (<lever/probability/law.hpp>): a probability
//   continuous_law<L>, exact_law<L>        measure on the line, a measure of measure_theory when
//                                          its numbers are exact
//   space, outcome, variable               random variables on a probability space; only variables
//                                          are drawn (<lever/probability/variable.hpp>); events
//                                          (X > 0), mean(X, g, n, lever::approximate)
//   lever::exp(X), where(A, X, Y), cast    the functions of the library on variables, as on arrays
//                                          (<lever/probability/functions.hpp>, design/decisions.md S48)
//   laws::discrete_uniform, bernoulli,     laws on ℤ, over double (approximate within published
//   binomial, geometric, poisson           bounds) or an exact field such as lever::rational (exact)
//   laws::uniform, exponential, normal     laws on ℝ with a density
//   laws::gamma, chi_squared, beta,        the gamma family (design/decisions.md S24), over double
//   student_t, fisher_f
//
//   namespace prob = lever::probability;
//   prob::laws::normal const N({.mean = 1, .stddev = 2});
//   N.cdf(3.0, lever::approximate); N.quantile(0.975, lever::approximate); N.variance();
//   prob::space omega;
//   prob::variable const X(omega, N);
//   double const x = X(g);                 // the correct rounding of an exact normal draw
//
// Each law's header publishes the guarantee of each of its functions (correctly rounded, or a bound
// in ulps measured against mpmath) and whether its draws are exact; an approximate function or draw
// is asked for with lever::approximate (design/decisions.md S27).
#pragma once

#include <lever/probability/functions.hpp>
#include <lever/probability/law.hpp>
#include <lever/probability/laws/bernoulli.hpp>
#include <lever/probability/laws/beta.hpp>
#include <lever/probability/laws/binomial.hpp>
#include <lever/probability/laws/chi_squared.hpp>
#include <lever/probability/laws/discrete_uniform.hpp>
#include <lever/probability/laws/exponential.hpp>
#include <lever/probability/laws/fisher_f.hpp>
#include <lever/probability/laws/gamma.hpp>
#include <lever/probability/laws/geometric.hpp>
#include <lever/probability/laws/normal.hpp>
#include <lever/probability/laws/poisson.hpp>
#include <lever/probability/laws/student_t.hpp>
#include <lever/probability/laws/uniform.hpp>
#include <lever/probability/variable.hpp>
