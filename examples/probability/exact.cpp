// Exact probabilities of events, and the moments of variables (docs/probability/README.md): the
// problem of four dice that the Chevalier de Méré put to Pascal, a hand of cards and an urn, in rationals.
// Built and run as the test example.probability.exact; it returns nonzero if a result differs.

#include <lever/measure_theory>
#include <lever/probability>
#include <lever/rational>

#include <cstdio>

int main() {
    namespace proba = lever::probability;
    namespace laws = proba::laws;
    using lever::rational;
    int failures = 0;

    // The notation of the blackboard: one line of our code per object.
    constexpr auto const& P = proba::probability;
    constexpr auto const& E = proba::expectation;
    constexpr auto const& Var = proba::variance;
    constexpr auto const& Cov = proba::covariance;

    // Four independent dice: at least one six is a little more likely than not, 1 − (5/6)⁴ = 671/1296.
    proba::space omega;
    laws::discrete_uniform<rational> const die({.lower = 1, .upper = 6});
    proba::variable const D1(omega, die), D2(omega, die), D3(omega, die), D4(omega, die);
    rational const six = P(lever::equal(D1, 6) || lever::equal(D2, 6) || lever::equal(D3, 6) || lever::equal(D4, 6));
    std::printf("P(at least one six in four throws) = 671/1296: %s\n", six == rational(671, 1296) ? "yes" : "no");
    failures += !(six == rational(671, 1296) && rational(1, 2) < six);

    // Events mix variables and constants on either side; the variables are independent.
    proba::variable const B(omega, laws::binomial<rational>({.trials = 10, .p = rational(1, 3)}));
    rational const both = P(B > 2 && 4 <= D1);
    failures += !(both == P(B > 2) * P(D1 >= 4) && P(!(B > 2)) == B.law().cdf(2));

    // Drawn without replacement: at least three hearts in a hand of five cards.
    proba::variable const H(omega, laws::hypergeometric<rational>({.population = 52, .marked = 13, .draws = 5}));
    rational const hearts = P(H >= 3);
    std::printf("P(at least three hearts in five cards) = 3091/33320: %s\n", hearts == rational(3091, 33320) ? "yes" : "no");
    failures += !(hearts == rational(3091, 33320) && E(H) == rational(5, 4));

    // An urn of 3 red, 5 blue and 2 green balls: the categorical law proportional to these weights. Two
    // balls drawn with replacement, both blue.
    laws::categorical<rational> const urn({.weights = {3, 5, 2}});
    proba::variable const U1(omega, urn), U2(omega, urn);
    failures += !(P(lever::equal(U1, 1) && lever::equal(U2, 1)) == rational(1, 4) && E(U1) == rational(9, 10));

    // A law is a probability measure: the sum of two dice, a convolution, is a variable of its own.
    proba::variable const S(omega, lever::measure_theory::convolution(die, die));
    failures += !(P(lever::equal(S, 7)) == rational(1, 6) && P(S >= 11) == rational(3, 36));

    // The moments of a variable are those of its law; two independent variables have no covariance.
    failures += !(E(B) == rational(10, 3) && Var(B) == rational(20, 9) && Cov(B, D1) == 0 && Cov(B, B) == Var(B));

    // An event without an exact probability here (two variables compared) is estimated by Monte Carlo.
    lever::generators::philox4x64 const g(2026);
    double const tie = P(lever::equal(D1, D2), g, 10000, lever::approximate); // 1/6
    std::printf("P(D1 = D2) ~ %.4f (1/6 = 0.1667)\n", tie);
    failures += !(tie > 0.15 && tie < 0.18);
    return failures;
}
