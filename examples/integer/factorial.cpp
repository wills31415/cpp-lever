// The integers ℤ, closed and exact (docs/integer/README.md): every operation returns the true value.
// Built and run as the test example.integer.factorial; it returns nonzero if a result differs.

#include <lever/integer.hpp>
#include <lever/integer/text.hpp>

#include <cstdio>

int main() {
    using lever::integer;
    int failures = 0;

    integer factorial = 1;
    for (int k = 2; k <= 30; ++k) {
        factorial = factorial * k; // machine integers mix in, exactly
    }
    std::printf("30! = %s\n", lever::to_decimal(factorial).c_str());
    failures += lever::to_decimal(factorial) != "265252859812191058636308480000000";

    // The Euclidean division, with a remainder that is never negative.
    failures += !(div_euclid(integer(-7), integer(2)) == -4 && rem_euclid(integer(-7), integer(2)) == 1);

    // gcd and powers.
    failures += !(gcd(integer(84), integer(-36)) == 12);
    failures += !(pow(integer(2), 100) - 1 == lever::from_decimal("1267650600228229401496703205375").value());

    // A double that is an integer converts exactly; one that is not throws.
    failures += !(integer(1e20) == pow(integer(10), 20));
    try {
        integer const bad(0.5);
        failures += bad == 0 ? 1 : 2; // not reached
    } catch (lever::outside_domain const& e) {
        std::printf("integer(0.5): %s\n", e.what());
    }
    // The correct rounding to double.
    failures += static_cast<double>(pow(integer(3), 40)) != 12157665459056928801.0;
    return failures;
}
