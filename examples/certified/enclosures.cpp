// Certified numbers (docs/certified/README.md): a real number known by an enclosure rounded outward;
// comparisons that may not be decided say so.
// Built and run as the test example.certified.enclosures; it returns nonzero if a result differs.

#include <lever/certified.hpp>
#include <lever/rational.hpp>

#include <cstdio>

int main() {
    using lever::certified;
    using lever::rational;
    int failures = 0;

    certified<double> const two = 2;                     // exact values only
    certified<double> const third = rational(1, 3);      // its tightest enclosure
    auto const z = sqrt(two) * third;                    // √2 / 3, enclosed
    std::printf("sqrt(2)/3 in [%.17g, %.17g]\n", z.lower(), z.upper());
    failures += !(z.lower() <= z.upper());

    // Decided when the enclosures decide it.
    failures += !(z < 1).is_true();

    // x − x contains 0 without being the point 0: the dependency is not tracked, so x == x is
    // undecided for a non-point enclosure.
    failures += !(third == third).is_undecided();

    // The correct rounding of the number, when every point of the enclosure rounds alike...
    failures += static_cast<double>(two * two + 1) != 5.0;
    // ...otherwise lever::undecidable: 1/3 is enclosed by two neighbouring doubles, and the
    // enclosure cannot say which one is the correct rounding.
    try {
        failures += static_cast<double>(third) != 0.0; // not reached
    } catch (lever::undecidable const&) {
        std::printf("the rounding of the enclosure of 1/3 is not decided\n");
    }
    return failures;
}
