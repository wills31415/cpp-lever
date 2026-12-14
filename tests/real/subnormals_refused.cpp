// In an environment that flushes subnormal numbers to zero, real numbers refuse to be read and the
// program terminates with a message (charter §4.1; lever/notions/floating_point_arithmetic/environment.hpp): one case per kind of
// entry point (LEVER_TEST_CASE, tests/CMakeLists.txt), each the first call that checks (the
// environment is examined once, at the first one), registered only on the processors whose mode the
// tests can switch (tests/support/flush.hpp).
#include <lever/real>

#include "../support/flush.hpp"

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

int main() {
#if LEVER_TEST_CASE == 1
    lever::real const third = lever::rational(1, 3); // no floating-point value: no check
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = static_cast<double>(third); // a read
#elif LEVER_TEST_CASE == 2
    volatile double const x = 0x1p-1074;
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::real(double(x)) < 1 ? 1.0 : 0.0; // a birth from a double
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result != 0 ? 0 : 1;
}
