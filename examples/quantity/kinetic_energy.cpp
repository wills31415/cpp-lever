// Physical quantities (docs/quantity/README.md): dimensions checked at compile time, values exact in
// the number type chosen (here ℚ).
// Built and run as the test example.quantity.kinetic_energy; it returns nonzero if a result differs.

#include <lever/quantity.hpp>
#include <lever/rational.hpp>

#include <cstdio>

int main() {
    using K = lever::rational;
    using namespace lever::si;
    int failures = 0;

    auto const m = K(3) * kilogram;
    auto const v = K(4) * metre / second;
    auto const e = K(1, 2) * m * pow<2>(v);             // ½ m v², a quantity of dimension energy
    failures += !(e == K(24) * joule);

    // Dimensions are values, compared at compile time.
    static_assert(lever::dimensions::force == lever::dimensions::mass * lever::dimensions::length /
                                                  lever::pow<2>(lever::dimensions::time));

    // A value is read only through a unit.
    K const in_kilojoules = (e / (K(1000) * joule)).value();
    failures += !(in_kilojoules == K(3, 125));
    std::printf("e = 24 J: %s\n", failures == 0 ? "yes" : "no");

    // Adding a length to a time does not compile: e + v would be refused, as would 3 * metre
    // (an int is no field: write K(3) * metre).
    return failures;
}
