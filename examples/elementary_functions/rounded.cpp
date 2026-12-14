// Elementary functions (docs/elementary_functions/README.md): correctly rounded, so the same bits on every
// compiler, platform and option set, and in constant evaluation.
// Built and run as the test example.elementary.rounded; it returns nonzero if a result differs.

#include <lever/elementary_functions>

#include <cstdio>
#include <limits>

// Computed at compile time, with the same bits as at run time.
constexpr double e = lever::exp(1.0);
static_assert(e == 0x1.5bf0a8b145769p+1);

int main() {
    int failures = 0;

    double const x = 0.5;
    double const y = lever::exp(x);
    std::printf("exp(0.5) = %.17g\n", y);
    failures += lever::log(y) != x; // log(exp(0.5)) rounds back to 0.5 here

    failures += lever::sin(0.0) != 0.0 || lever::cos(0.0) != 1.0;
    failures += lever::sinh(1.0) != 0x1.2cd9fc44eb982p+0;      // (e − 1/e)/2, correctly rounded
    failures += lever::pow(2.0, 10.0) != 1024.0;
    failures += lever::atan2(1.0, 1.0) != 0x1.921fb54442d18p-1; // π/4, correctly rounded
    failures += lever::asin(0.5) != 0x1.0c152382d7366p-1;          // π/6, correctly rounded

    // Exceptional values follow IEEE 754: exp(−∞) = +0, log(0) = −∞.
    double const infinity = std::numeric_limits<double>::infinity();
    failures += lever::exp(-infinity) != 0.0;
    failures += lever::log(0.0) != -infinity;
    failures += lever::tanh(infinity) != 1.0;
    failures += lever::acosh(1.0) != 0.0 || lever::atanh(-1.0) != -infinity;
    return failures;
}
