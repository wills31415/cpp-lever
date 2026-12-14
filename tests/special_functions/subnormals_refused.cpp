// In an environment that flushes subnormal numbers to zero, the special functions refuse to run and
// the program terminates with a message (charter §4.1; lever/notions/floating_point_arithmetic/environment.hpp): one case per
// family (LEVER_TEST_CASE, tests/CMakeLists.txt), registered only on the processors whose mode the
// tests can switch (tests/support/flush.hpp).
#include <lever/special_functions>

#include "../support/flush.hpp"

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

int main() {
#if LEVER_TEST_CASE == 1
    volatile double const x = 27.0; // erfc(x) is subnormal: flushed, it would be 0
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::erfc(double(x), lever::approximate);
#elif LEVER_TEST_CASE == 2
    volatile double const x = -176.5; // |Γ(x)| is subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::tgamma(double(x), lever::approximate);
#elif LEVER_TEST_CASE == 3
    volatile double const a = 1.0, x = 740.0; // Q(1, x) = e^(−x) is subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::gamma_q(double(a), double(x), lever::approximate);
#elif LEVER_TEST_CASE == 4
    volatile double const a = 1.0, b = 1.0, x = 0x1p-1070; // I_x(1, 1) = x is subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::ibeta(double(a), double(b), double(x), lever::approximate);
#elif LEVER_TEST_CASE == 5
    volatile double const nu = 2.0, x = 0x1p-512; // I_2(x) ≈ x²/8 is subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::cyl_bessel_i(double(nu), double(x), lever::approximate);
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result != 0 ? 0 : 1;
}
