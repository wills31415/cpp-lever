// In an environment that flushes subnormal numbers to zero, the first function of floating_point_arithmetic to run refuses,
// and the program terminates with a message (charter §4.1; lever/notions/floating_point_arithmetic/environment.hpp): an
// error-free transformation, a directed operation, and also the functions written on bit patterns
// (representation, sums), whose bit tests the compiler may turn into floating-point comparisons.
// One case per entry point (LEVER_TEST_CASE, tests/CMakeLists.txt); registered only on the
// processors whose mode the tests can switch (tests/support/flush.hpp).
#include <lever/floating_point_arithmetic>

#include "../support/flush.hpp"

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

namespace fpa = lever::floating_point_arithmetic;

int main() {
    volatile double const a = 0x1.8p-1022, b = -0x1p-1022; // a + b = 2^−1023 would be flushed
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
#if LEVER_TEST_CASE == 1
    auto const [s, e] = fpa::two_sum(double(a), double(b));
    volatile double const result = s + e;
#elif LEVER_TEST_CASE == 2
    volatile double const result = fpa::add(double(a), double(b), fpa::toward_positive);
#elif LEVER_TEST_CASE == 3
    volatile double const result = fpa::successor(double(a) + double(b));
#elif LEVER_TEST_CASE == 4
    volatile double const result = fpa::sum({double(a), double(b)});
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result == 0x1p-1023 ? 0 : 1;
}
