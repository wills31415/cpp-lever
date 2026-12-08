// The rational numbers ℚ, closed and exact (docs/rational/README.md), and the compile-time ratio.
// Built and run as the test example.rational.exact_fractions; it returns nonzero if a result differs.

#include <lever/rational.hpp>
#include <lever/rational/text.hpp>

#include <cstdio>

int main() {
    using lever::integer;
    using lever::rational;
    using namespace lever::literals;
    int failures = 0;

    // Σ 1/k for k = 1..10, exactly.
    rational h = 0;
    for (int k = 1; k <= 10; ++k) {
        h = h + rational(1, k);
    }
    std::printf("H(10) = %s\n", lever::to_decimal(h).c_str());
    failures += !(h == rational(7381, 2520));

    // ℤ is not closed under division: the quotient of two integers is a rational.
    failures += !(integer(1) / 3 == rational(1, 3));

    // 0.1 is not 1/10: rational(0.1) is the exact value of the double nearest it.
    failures += rational(0.1) == rational(1, 10);
    failures += static_cast<double>(rational(1, 10)) != 0.1; // correctly rounded

    // The compile-time ratio: exact fractions as template arguments.
    static_assert(1/3_q + 1/6_q == 1/2_q);
    failures += !(rational(1/3_q) == rational(1, 3));

    // A division by zero has no value in ℚ.
    try {
        rational const bad = rational(1) / rational(0);
        failures += !(bad == 0); // not reached
    } catch (lever::outside_domain const&) {
        std::printf("1/0: outside the domain\n");
    }
    return failures;
}
