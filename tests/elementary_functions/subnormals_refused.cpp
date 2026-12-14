// In an environment that flushes subnormal numbers to zero, the elementary functions refuse to run
// and the program terminates with a message (charter §4.1; lever/notions/floating_point_arithmetic/environment.hpp): one case per
// family (LEVER_TEST_CASE, tests/CMakeLists.txt), registered only on the processors whose mode the
// tests can switch (tests/support/flush.hpp).
#include <lever/elementary_functions>

#include "../support/flush.hpp"

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

int main() {
#if LEVER_TEST_CASE == 1
    volatile double const x = -745.0; // exp(x) is subnormal: flushed, it would be 0
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::exp(double(x));
#elif LEVER_TEST_CASE == 2
    volatile double const x = -0x1.8p-1060; // sin(x) = x, a subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::sin(double(x));
#elif LEVER_TEST_CASE == 3
    volatile double const x = -1074.0; // pow(2, x) is the least subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::pow(2.0, double(x));
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result != 0 ? 0 : 1;
}
