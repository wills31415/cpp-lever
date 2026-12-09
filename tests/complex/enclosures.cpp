// lever::complex over certified and computable numbers: each part an enclosure (a pair of balls,
// as in the Arb library) or a computable real; equality three-valued (lever::tribool).
#include <lever/certified.hpp>
#include <lever/complex.hpp>
#include <lever/real.hpp>

#include "../support/check.hpp"

int main() {
    using lever::certified;
    using C = lever::complex<certified<double>>;
    static_assert(!lever::ring<C>); // enclosures are no ring (x − x is not 0, S14)
    C const z{certified<double>(lever::rational(1, 3)), 2};
    C const w = z * z / C{3, 4};
    // (1/3 + 2i)² / (3 + 4i) = (−35/9 + 4/3 i)(3 − 4i)/25: the parts enclose the exact values.
    lever::rational const re = (lever::rational(-35, 9) * 3 + lever::rational(4, 3) * 4) / 25;
    lever::rational const im = (lever::rational(4, 3) * 3 + lever::rational(35, 9) * 4) / 25;
    LEVER_TEST_CHECK((w.real() == certified<double>(re)).is_false() == false);
    LEVER_TEST_CHECK(w.real().lower() <= static_cast<double>(re) && static_cast<double>(re) <= w.real().upper());
    LEVER_TEST_CHECK(w.imag().lower() <= static_cast<double>(im) && static_cast<double>(im) <= w.imag().upper());
    // Equality: true when both parts are the same point, undecided when they overlap.
    LEVER_TEST_CHECK((C{1, 2} == C{1, 2}).is_true());
    LEVER_TEST_CHECK(!(w == w).is_false());

    using R = lever::complex<lever::real>;
    R const u{lever::real(1), lever::real(2)};
    R const v = u * conj(u); // 5, exactly
    LEVER_TEST_CHECK((v.real() == lever::real(5)).is_true() || !(v.real() == lever::real(5)).is_false());
    LEVER_TEST_CHECK(static_cast<double>(v.real()) == 5.0);
    return LEVER_TEST_RESULT();
}
