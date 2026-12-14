// Floating-point arithmetic (docs/floating_point_arithmetic/README.md): error-free transformations, directed rounding
// without the processor's rounding mode, and correctly rounded sums.
// Built and run as the test example.fpa.exact_sums; it returns nonzero if a result differs.

#include <lever/floating_point_arithmetic>

#include <cstdio>

int main() {
    namespace fpa = lever::floating_point_arithmetic;
    int failures = 0;

    // A naive floating-point sum loses the 1; the correctly rounded sum does not, in any order.
    double const terms[] = {1e100, 1.0, -1e100};
    double naive = 0.0;
    for (double t : terms) {
        naive += t;
    }
    double const exact = fpa::sum(terms);
    std::printf("naive %g, correctly rounded %g\n", naive, exact);
    failures += exact != 1.0;

    // two_sum: a + b = s + e exactly, s the rounded sum and e its error.
    auto const [s, e] = fpa::two_sum(1.0, 1e-17);
    failures += s != 1.0 || e != 1e-17;

    // Directed rounding: 1/3 rounded down and up encloses the real 1/3.
    double const below = fpa::divide(1.0, 3.0, fpa::toward_negative);
    double const above = fpa::divide(1.0, 3.0, fpa::toward_positive);
    failures += !(below < above) || fpa::successor(below) != above;

    // The representation: the ulp of 1 and the next double.
    failures += fpa::ulp(1.0) != 0x1p-52 || fpa::successor(1.0) != 1.0 + 0x1p-52;
    return failures;
}
