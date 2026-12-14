// In an environment that flushes subnormal numbers to zero, certified numbers refuse to run and the
// program terminates with a message (charter §4.1; lever/notions/floating_point_arithmetic/environment.hpp): one case per kind of
// entry point (LEVER_TEST_CASE, tests/CMakeLists.txt), each the first call that checks (the
// environment is examined once, at the first one), registered only on the processors whose mode the
// tests can switch (tests/support/flush.hpp).
#include <lever/certified>

#include "../support/flush.hpp"

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

int main() {
#if LEVER_TEST_CASE == 1
    lever::certified<double> const zero; // the point 0: no computation, no check
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = (zero + zero).upper(); // an operation
#elif LEVER_TEST_CASE == 2
    lever::certified<double> const zero;
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile bool const result = (zero < zero).is_false(); // a comparison
#elif LEVER_TEST_CASE == 3
    volatile int const n = 3;
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::certified<double>(lever::rational(1, int(n))).lower(); // a birth
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result != 0 ? 0 : 1;
}
