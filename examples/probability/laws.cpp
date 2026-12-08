// Laws and random variables (docs/probability/README.md): exact draws where they exist, approximate
// functions and draws asked for with lever::approximate, exact laws over the rationals.
// Built and run as the test example.probability.laws; it returns nonzero if a result differs.

#include <lever/probability.hpp>
#include <lever/rational.hpp>

#include <cstdint>
#include <cstdio>

int main() {
    namespace prob = lever::probability;
    namespace laws = prob::laws;
    using lever::rational;
    int failures = 0;

    // Over double: the moments are the reference (correctly rounded), the functions approximate.
    laws::normal const n({.mean = 1, .stddev = 2});
    failures += n.variance() != 4.0;
    double const q = n.quantile(0.975, lever::approximate);
    std::printf("97.5%% quantile of N(1, 4): %.6f\n", q);
    failures += !(q > 4.91 && q < 4.93);

    // Over the rationals: every function exact, and the law is a measure.
    laws::binomial<rational> const exact({.trials = 10, .p = rational(1, 3)});
    failures += !(exact.pmf(3) == rational(15360, 59049));

    // Variables on a space: drawn exactly when their law has an exact draw...
    prob::space omega;
    prob::variable const X(omega, n);
    prob::variable const G(omega, laws::gamma({.shape = 2.5, .rate = 2}));
    lever::generators::philox4x64 g(2026);
    double mean = 0;
    for (std::uint64_t i = 0; i < 1000; ++i) {
        mean += X(g.substream(i)); // the correct rounding of an exact normal draw
    }
    mean /= 1000;
    failures += !(mean > 0.8 && mean < 1.2);
    // ...and only when asked otherwise: G(g) does not compile, G(g, lever::approximate) draws by
    // Marsaglia and Tsang's method.
    double const y = G(g, lever::approximate);
    failures += !(y > 0);
    // An expression of variables: the same outcome gives the same value of X everywhere.
    prob::outcome const w(omega, g);
    failures += (X - X)(w) != 0.0;
    return failures;
}
