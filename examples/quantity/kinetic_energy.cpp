// Physical quantities (docs/quantity/README.md): the number type first, the unit in the type;
// dimensions checked and exact conversions applied at compile time.
// Built and run as the test example.quantity.kinetic_energy; it returns nonzero if a result differs.

#include <lever/quantity.hpp>
#include <lever/rational.hpp>

#include <cstdio>

int main() {
    using namespace lever::si;
    using lever::quantity;
    using lever::rational;
    int failures = 0;

    // Over int: 3 km is 3000 m, exactly; km + m is in metres, the common unit.
    quantity<int, kilometre> const a = 3 * kilometre;
    quantity<int, metre> const b = a;
    auto const d = a + 500 * metre;
    failures += !(b.value() == 3000 && d.value() == 3500);
    // m → km is not exact over int: refused implicitly, truncated by an explicit cast.
    failures += !(lever::cast<kilometre>(d).value() == 3);

    // Over ℚ: ½ m v², exact, in joules and in kilojoules (a rational factor is exact over a field).
    auto const m = rational(3) * kilogram;
    auto const v = rational(4) * metre / second;
    auto const e = rational(1, 2) * m * lever::pow<2>(v);
    failures += !(e == rational(24) * joule && e.in(kilojoule) == rational(3, 125));

    // Over double: 90 minutes in hours, one correctly rounded division; degrees in radians ask for
    // lever::approximate (π is in no exact type).
    quantity<double, hour> const h = 90.0 * minute;
    double const right_angle = lever::cast<radian>(90.0 * degree, lever::approximate).value();
    std::printf("90 min = %g h; 90 degrees = %.17g rad\n", h.value(), right_angle);
    failures += !(h.value() == 1.5 && right_angle == 0x1.921fb54442d18p+0);

    // Adding a length to a time does not compile, nor converting degrees to radians implicitly.
    return failures;
}
