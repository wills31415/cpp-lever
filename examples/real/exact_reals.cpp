// Computable real numbers (docs/real/README.md): never rounded, read as the correct rounding of the
// whole expression, compared only when proven.
// Built and run as the test example.real.exact_reals; it returns nonzero if a result differs.

#include <lever/rational.hpp>
#include <lever/real.hpp>

#include <cstdio>

int main() {
    using lever::real;
    int failures = 0;

    real const two = 2;
    real const root = sqrt(two);                          // nothing is computed: a graph
    double const d = static_cast<double>(root);           // the correct rounding of √2
    std::printf("sqrt(2) = %.17g\n", d);
    failures += d != 0x1.6a09e667f3bcdp+0;

    failures += !(root < lever::rational(3, 2)).is_true(); // decided: √2 < 3/2

    // √4 = 2 is decided (exact square roots give exact balls)...
    failures += !(sqrt(real(4)) == 2).is_true();
    // ...but √2 · √2 = 2 is not decidable in general: the comparison says so.
    failures += !(root * root == 2).is_undecided();

    // Read as a double: the correct rounding of the exact value 2, decided by the balls.
    try {
        double const two_again = static_cast<double>(root * root);
        failures += two_again != 2.0;
    } catch (lever::undecidable const&) {
        std::printf("the rounding of sqrt(2) * sqrt(2) is not decided\n");
    }
    return failures;
}
