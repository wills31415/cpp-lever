// The exact probability of events, and the expectation, variance and covariance of variables
// (design/decisions.md S84): P(A) against tools/references/events.py, which sums point by point over
// the supports where the library cuts each line at its constants; the laws of probability (P(A) + P(Aᶜ)
// = 1, inclusion and exclusion, independence); the agreement with each law's masses; constant
// evaluation; the Monte Carlo estimates within five standard errors; what is refused at compile time.
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"
#include "events_vectors.hpp"

#include <cmath>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
namespace vectors = lever::test::event_vectors;
using lever::rational;
using lever::generators::philox4x64;

rational from_text(std::string_view text) { return *lever::from_decimal<rational>(text); }

template <class A>
concept exactly_probable = requires(A const& a) { proba::probability(a); };
template <class A>
concept estimated = requires(A const& a, philox4x64 const& g) { proba::probability(a, g, 10, lever::approximate); };
template <class X>
concept has_expectation = requires(X const& x) { proba::expectation(x); };

// P(A) of the event of a shape of tools/references/events.py.
rational shaped(vectors::event_case const& c) {
    proba::space omega;
    proba::variable const X(omega, laws::binomial<rational>({.trials = c.n, .p = from_text(c.p)}));
    proba::variable const Y(omega, laws::geometric<rational>({.p = from_text(c.q)}));
    proba::variable const Z(omega, laws::discrete_uniform<rational>({.lower = c.lo, .upper = c.hi}));
    proba::variable const B(omega, laws::bernoulli<rational>({.p = from_text(c.r)}));
    std::int64_t const a = c.constants[0], b = c.constants[1], d = c.constants[3];
    std::int64_t const k = c.constants[2];
    switch (c.shape) {
    case 0:
        return proba::probability((X > a && Y <= b) || lever::equal(Z, k));
    case 1:
        return proba::probability(!(X >= a) || (Y < b && lever::not_equal(X, k)));
    case 2:
        return proba::probability((X < a || k <= X) && (Z >= b || !(Y > d)));
    case 3:
        return proba::probability((lever::equal(B, 1) && Z < a) || (lever::equal(B, 0) && b < X) || (Y >= k && Z <= d));
    default:
        return proba::probability(((a <= Z && Z <= b) || lever::equal(Z, k)) && !(lever::equal(Z, d) || Z > b));
    }
}

// In constant evaluation: two coins and a die.
constexpr bool constant_evaluation() {
    proba::space omega;
    proba::variable const C(omega, laws::bernoulli<rational>({.p = rational(1, 3)}));
    proba::variable const D(omega, laws::discrete_uniform<rational>({.lower = 1, .upper = 6}));
    proba::variable const E(omega, laws::bernoulli<rational>({.p = rational(1, 2)}));
    return proba::probability(lever::equal(C, 1) && D >= 5) == rational(1, 9) &&
           proba::probability(lever::equal(C, 1) || lever::equal(E, 1)) == rational(2, 3) &&
           proba::probability(D > 2 && D <= 4) == rational(1, 3) && proba::probability(3 < D) == rational(1, 2) &&
           proba::expectation(D) == rational(7, 2) && proba::variance(D) == rational(35, 12) &&
           proba::covariance(C, E) == 0 && proba::covariance(D, D) == rational(35, 12);
}
static_assert(constant_evaluation());

} // namespace

int main() {
    // Against the reference, point by point.
    for (auto const& c : vectors::event_cases) {
        LEVER_TEST_CHECK(shaped(c) == from_text(c.probability));
    }

    proba::space omega;
    proba::variable const X(omega, laws::binomial<rational>({.trials = 10, .p = rational(1, 3)}));
    proba::variable const Y(omega, laws::geometric<rational>({.p = rational(2, 5)}));
    proba::variable const Z(omega, laws::discrete_uniform<rational>({.lower = -3, .upper = 4}));
    proba::variable const W(omega, laws::binomial<rational>({.trials = 4, .p = rational(1)})); // W = 4

    // The masses of the law: P(X ≤ k) = F(k), P(X = k) = f(k), P(k < X) = 1 − F(k), on and off the support.
    for (std::int64_t k = -2; k <= 12; ++k) {
        LEVER_TEST_CHECK(proba::probability(X <= k) == X.law().cdf(k) && proba::probability(lever::equal(X, k)) == X.law().pmf(k));
        LEVER_TEST_CHECK(proba::probability(k < X) == X.law().ccdf(k) && proba::probability(Y >= k) == Y.law().ccdf(k - 1));
        LEVER_TEST_CHECK(proba::probability(lever::not_equal(Z, k)) == 1 - Z.law().pmf(k));
    }
    // Ω and ∅; a variable that is constant (its other pieces have mass 0).
    LEVER_TEST_CHECK(proba::probability(X < 3 || !(X < 3)) == 1 && proba::probability(X < 3 && X >= 3) == 0);
    LEVER_TEST_CHECK(proba::probability(lever::equal(W, 4)) == 1 && proba::probability(W < 4 || W > 4) == 0);
    LEVER_TEST_CHECK(proba::probability(lever::equal(W, 4) && X > 2) == proba::probability(X > 2));

    // The laws of probability, on events of the three variables, each repeated, with shared constants.
    for (std::int64_t a = -1; a <= 5; ++a) {
        for (std::int64_t b = -1; b <= 5; ++b) {
            auto const A = (X > a && Y <= b) || lever::equal(Z, a - b);
            auto const C = !(Z >= b) || (X <= a + 2 && lever::not_equal(Y, a));
            auto const F = Y < a;
            auto const G = Z >= b || X < b;
            rational const pa = proba::probability(A), pc = proba::probability(C);
            LEVER_TEST_CHECK(proba::probability(!A) == 1 - pa);
            LEVER_TEST_CHECK(proba::probability(A || C) == pa + pc - proba::probability(A && C));
            LEVER_TEST_CHECK(proba::probability(A && C) + proba::probability(A && !C) == pa);
            // Independence: F reads Y only, G reads X and Z.
            LEVER_TEST_CHECK(proba::probability(F && G) == proba::probability(F) * proba::probability(G));
            LEVER_TEST_CHECK(proba::probability(F || G) == 1 - (1 - proba::probability(F)) * (1 - proba::probability(G)));
        }
    }

    // The moments of a variable: those of its law; independent variables have no covariance.
    LEVER_TEST_CHECK(proba::expectation(X) == rational(10, 3) && proba::variance(X) == rational(20, 9));
    LEVER_TEST_CHECK(proba::expectation(Y) == rational(3, 2) && proba::variance(Y) == rational(15, 4));
    LEVER_TEST_CHECK(proba::covariance(X, Y) == 0 && proba::covariance(Y, X) == 0 && proba::covariance(X, X) == proba::variance(X));
    LEVER_TEST_CHECK(proba::covariance(Y, Y) == proba::variance(Y) && proba::covariance(X, W) == 0);

    // The notation of the blackboard, one line of the user's code per object.
    constexpr auto const& P = proba::probability;
    constexpr auto const& E = proba::expectation;
    constexpr auto const& Var = proba::variance;
    constexpr auto const& Cov = proba::covariance;
    LEVER_TEST_CHECK(P(X > 2 && Y <= 1) == P(X > 2) * P(Y <= 1) && E(Z) == rational(1, 2) && Var(Z) == rational(21, 4) &&
                     Cov(Z, Z) == Var(Z));

    // The Monte Carlo estimates, within five standard errors of the exact values (the bits are fixed
    // by the seed: a deterministic check), over 10⁴ outcomes for the exact draws over the rationals
    // (slow) and 10⁵ otherwise; over double, the moments of the law, as it gives them.
    philox4x64 const g(2084);
    auto const A = (X > 2 && Y <= 1) || lever::equal(Z, 0);
    double const p = static_cast<double>(proba::probability(A));
    LEVER_TEST_CHECK(std::fabs(proba::probability(A, g, 10000, lever::approximate) - p) < 5 * std::sqrt(p * (1 - p) / 10000));
    LEVER_TEST_CHECK(std::fabs(proba::expectation(X, g, 10000, lever::approximate) - 10.0 / 3) < 5 * std::sqrt(20.0 / 9 / 10000));
    proba::variable const N(omega, laws::normal({.mean = 1, .stddev = 2}));
    LEVER_TEST_CHECK(proba::expectation(N) == 1.0 && proba::variance(N) == 4.0 && proba::covariance(N, N) == 4.0);
    LEVER_TEST_CHECK(std::fabs(proba::probability(N > 1.0, g, 100000, lever::approximate) - 0.5) < 5 * 0.5 / std::sqrt(100000.0));
    LEVER_TEST_CHECK(std::fabs(proba::expectation(N, g, 100000, lever::approximate) - 1.0) < 5 * 2 / std::sqrt(100000.0));

    // Refused at compile time: the exact probability of an event of a law over double, of two
    // variables compared, of an expression compared; the moments of an expression. They are estimated.
    proba::variable const D(omega, laws::binomial({.trials = 10, .p = 0.5}));
    static_assert(exactly_probable<decltype(X > 2 && !(Y < 1))> && !exactly_probable<decltype(D > 2)>);
    static_assert(!exactly_probable<decltype(X < Z)> && !exactly_probable<decltype(X + 1 > 2)> &&
                  !exactly_probable<decltype(X > 2 && D > 2)>);
    static_assert(estimated<decltype(D > 2)> && estimated<decltype(X < Z)> && !estimated<decltype(X)>);
    static_assert(has_expectation<decltype(X)> && !has_expectation<decltype(X + Y)>);
    static_assert(std::same_as<decltype(proba::probability(X > 2)), rational> && std::same_as<decltype(E(N)), double>);
    return LEVER_TEST_RESULT();
}
