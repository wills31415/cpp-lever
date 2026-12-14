// Special functions (docs/special_functions/README.md): approximate within a published bound, asked for with
// lever::approximate.
// Built and run as the test example.special.normal_tail; it returns nonzero if a result differs.

#include <lever/special_functions>

#include <cstdio>

int main() {
    int failures = 0;
    constexpr auto approx = lever::approximate; // a local shorthand

    // P(Z > 3) for a standard normal Z: erfc(3/√2)/2, within 0.51 ulp.
    double const tail = lever::erfc(3.0 / 1.4142135623730951, approx) / 2;
    std::printf("P(Z > 3) = %.17g\n", tail);
    failures += !(tail > 0.00134 && tail < 0.00136);

    // Γ(5) = 4! = 24; the bound makes integer values exact here.
    failures += lever::tgamma(5.0, approx) != 24.0;
    // B(2, 3) = Γ(2)Γ(3)/Γ(5) = 1/12.
    double const b = lever::beta(2.0, 3.0, approx);
    failures += !(b > 0.08333 && b < 0.08334);

    // The regularized incomplete gamma functions sum to 1.
    double const p = lever::gamma_p(2.5, 1.5, approx), q = lever::gamma_q(2.5, 1.5, approx);
    failures += !(p + q > 1 - 0x1p-51 && p + q < 1 + 0x1p-51);

    // Without the tag the reference is asked for, and erf has none yet: `lever::erf(0.5)` does not
    // compile (tests/special_functions/untagged_refused.cpp).
    return failures;
}
