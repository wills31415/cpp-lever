// Named constants (docs/numbers/README.md): π in float and double with <lever/numbers.hpp> alone, as
// an enclosure with the header of certified numbers. Built and run as the test
// example.numbers.constants; it returns nonzero if a result differs.

#include <lever/certified.hpp>
#include <lever/numbers.hpp>

#include <cstdio>
#include <numbers>

int main() {
    int failures = 0;

    // The correct rounding of π, the value of <numbers>.
    failures += !(lever::numbers::pi_v<double> == std::numbers::pi && lever::numbers::pi_v<float> == std::numbers::pi_v<float>);
    std::printf("pi = %a\n", lever::numbers::pi_v<double>);

    // The tightest enclosure of π: two neighbouring doubles around it.
    auto const pi = lever::numbers::pi_v<lever::certified<double>>;
    failures += !(pi.lower() < pi.upper() && (pi.lower() == std::numbers::pi || pi.upper() == std::numbers::pi));
    std::printf("pi in [%a, %a]\n", pi.lower(), pi.upper());

    return failures;
}
