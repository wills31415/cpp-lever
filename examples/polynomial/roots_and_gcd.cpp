// Polynomials K[X] over a ring K (docs/polynomial/README.md): exact arithmetic over ℚ, the Euclidean
// division and the gcd over a field, evaluation and composition, and 𝔽ₚ[X], where the characteristic
// shows. Built and run as the test example.polynomial.roots_and_gcd; it returns nonzero if a result
// differs.

#include <lever/modular.hpp>
#include <lever/polynomial.hpp>
#include <lever/rational.hpp>

#include <cstdio>

int main() {
    using lever::rational;
    using P = lever::polynomial<rational>;
    int failures = 0;

    // Written by its coefficients (increasing degree) or with X: the same polynomial.
    auto const X = P::monomial(1);
    P const p{1, 0, -2}; // 1 − 2X²
    failures += !(p == 1 - 2 * X * X && degree(p) == 2 && leading(p) == -2);

    // Evaluation (Horner), exact: p(1/2) = 1/2.
    failures += !(p(rational(1, 2)) == rational(1, 2));

    // The Euclidean division by X + 1: 1 − 2X² = (2 − 2X)(X + 1) − 1.
    auto const [q, r] = divide(p, X + 1);
    failures += !(q == 2 - 2 * X && r == -1);

    // The square-free part of f = (X − 1)²(X + 2): f / gcd(f, f′).
    P const f = (X - 1) * (X - 1) * (X + 2);
    P const g = gcd(f, derivative(f)); // monic: X − 1
    failures += !(g == X - 1 && divide(f, g).quotient == (X - 1) * (X + 2));

    // Composition: p(X + 1) is a polynomial too.
    failures += !(p(X + 1) == -1 - 4 * X - 2 * X * X);

    // 𝔽₅[X]: (X + 1)⁵ = X⁵ + 1 (the Frobenius map), and (X⁵)′ = 5X⁴ = 0.
    using F = lever::polynomial<lever::modular<5>>;
    auto const Y = F::monomial(1);
    failures += !(pow(Y + 1, 5) == pow(Y, 5) + 1 && derivative(pow(Y, 5)).is_zero());

    std::printf("gcd(f, f') has degree %zu; (X + 1)^5 = X^5 + 1 over F5\n", degree(g).value());
    return failures;
}
