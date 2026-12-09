// Random variables with the operations of arrays (docs/probability/README.md): functions, events and
// Monte Carlo means, reproducible bit for bit. Built and run as the test example.probability.events; it
// returns nonzero if a result differs.

#include <lever/probability.hpp>

#include <cstdio>

int main() {
    namespace prob = lever::probability;
    namespace laws = prob::laws;
    int failures = 0;

    prob::space omega;
    prob::variable const X(omega, laws::normal({.mean = 0, .stddev = 1}));
    prob::variable const B(omega, laws::bernoulli({.p = 0.5}));
    lever::generators::philox4x64 g(2026);

    // The logistic function of a normal variable, and the event {X > 0}.
    auto const Z = lever::exp(X) / (1.0 + lever::exp(X));
    auto const A = X > 0.0;
    // At one outcome, the same values as the operations on numbers.
    auto const w = prob::outcome(omega, g);
    failures += !(A(w) == (X(w) > 0.0) && Z(w) == lever::exp(X(w)) / (1.0 + lever::exp(X(w))));

    // P(X > 0) and E[Z] by Monte Carlo: both 1/2 by symmetry; 10⁵ outcomes, the same bits everywhere.
    double const p = prob::mean(A, g, 100000, lever::approximate);
    double const z = prob::mean(Z, g, 100000, lever::approximate);
    std::printf("P(X > 0) ~ %.4f, E[logistic(X)] ~ %.4f\n", p, z);
    failures += !(p > 0.49 && p < 0.51 && z > 0.49 && z < 0.51);

    // max(X, 0), and a coin that decides between X and −X: still a standard normal variable.
    auto const Y = lever::where(A, X, 0.0);
    auto const S = lever::where(B > 0, X, -X);
    double const s = prob::mean(S > 1.0, g, 100000, lever::approximate); // P(N > 1) ≈ 0.1587
    std::printf("E[max(X, 0)] ~ %.4f (1/sqrt(2 pi) = 0.3989), P(S > 1) ~ %.4f (0.1587)\n",
                prob::mean(Y, g, 100000, lever::approximate), s);
    failures += !(s > 0.15 && s < 0.167);
    return failures;
}
