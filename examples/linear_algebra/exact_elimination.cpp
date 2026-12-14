// Matrices over a field (docs/linear_algebra/README.md): exact Gaussian elimination over ℚ and over 𝔽₅ —
// determinant, inverse, solutions, kernel and image — with sizes known at compile time or at run
// time. Built and run as the test example.linear.exact_elimination; it returns nonzero if a result
// differs.

#include <lever/linear_algebra>
#include <lever/modular>
#include <lever/rational>

#include <cstdio>

int main() {
    using lever::matrix;
    using lever::rational;
    using lever::vector;
    int failures = 0;

    // A 3 × 3 system over ℚ, solved exactly.
    matrix<rational, 3, 3> const a{{2, 1, 0}, {1, 3, 1}, {0, 1, 4}};
    failures += !(det(a) == 18 && rank(a) == 3);
    failures += !(a * inverse(a) == matrix<rational, 3, 3>::identity());
    auto const x = solve(a, vector<rational, 3>{1, 2, 3});
    failures += !(x && *x == vector<rational, 3>{rational(1, 3), rational(1, 3), rational(2, 3)});
    std::printf("a x = (1, 2, 3): x = (1/3, 1/3, 2/3)\n");

    // A rank-deficient map ℚ³ → ℚ²: its kernel is a plane, its image a line.
    matrix<rational, 2, 3> const b{{1, 2, 3}, {2, 4, 6}};
    auto const k = kernel(b); // 3 × 2: two columns, a basis of ker b
    failures += !(k.columns() == 2 && b * k == matrix<rational>(2, 2));
    failures += !(image(b).columns() == 1 && rank(b) == 1);
    failures += solve(b, vector<rational, 2>{1, 3}).has_value(); // (1, 3) is not on the line: no solution

    // Over 𝔽₅, sizes at run time: a singular matrix has no inverse.
    using F = lever::modular<5>;
    matrix<F> const d{{1, 2}, {3, 1}}; // det = 1 − 6 = −5 = 0 in 𝔽₅
    failures += !(det(d) == 0 && rank(d) == 1);
    try {
        static_cast<void>(inverse(d));
        failures += 1; // not reached
    } catch (lever::outside_domain const& e) {
        std::printf("inverse over F5: %s\n", e.what());
    }
    return failures;
}
