// A tour of C++ LEVER (README.md): each result carries its guarantee in its type. The block between
// the markers is the one README.md shows, word for word (ci/project/documentation.py checks it).
// Built and run as the test example.tour; it returns nonzero if a result differs.

#include <lever/certified.hpp>
#include <lever/complex.hpp>
#include <lever/elementary.hpp>
#include <lever/quantity.hpp>
#include <lever/rational.hpp>
#include <lever/real.hpp>

#include <cstdio>

int main() {
    using namespace lever::literals;
    using namespace lever::si;
    int failures = 0;

    // tour: begin
    lever::rational const third = 1/3_q;                       // ℚ, exact
    bool const whole = third + third + third == 1;              // true, not 0.999…

    double const e = lever::exp(1.0);                           // correctly rounded: the same bits
    static_assert(lever::exp(1.0) == 0x1.5bf0a8b145769p+1);     // everywhere, at compile time too

    lever::real const root = lever::sqrt(lever::real(2));       // √2 itself, a computable real
    double const read = static_cast<double>(root * root);       // read: exactly 2.0

    auto const sine = lever::sin(lever::certified<double>(1));  // an enclosure of sin 1

    lever::complex<double> const i{0.0, 1.0};
    auto const square = lever::pow(i, 2);                       // −1 + 0i, exactly

    auto const speed = lever::rational(90) * kilometre / hour;  // the unit in the type
    lever::rational const v = speed.in(metre / second);         // 25, an exact conversion
    // tour: end

    failures += !whole;
    failures += !(e == 0x1.5bf0a8b145769p+1 && read == 2.0);
    failures += !(sine.lower() <= 0.8414709848078965 && 0.8414709848078965 <= sine.upper());
    failures += !(square.real() == -1.0 && square.imag() == 0.0);
    failures += !(v == 25);
    std::printf("1/3 × 3 = 1: %d; e = %.17g; √2·√2 = %g; sin 1 in [%.17g, %.17g]; i² = %g%+gi; 90 km/h = %g m/s\n",
                whole, e, read, sine.lower(), sine.upper(), square.real(), square.imag(), static_cast<double>(v));
    return failures;
}
