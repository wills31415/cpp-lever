// In an environment that flushes subnormal numbers to zero, the special functions refuse to run and
// the program terminates with a message (charter §4.1; lever/fpa/environment.hpp): one case per
// family (LEVER_TEST_CASE, tests/CMakeLists.txt), registered only on the processors whose mode the
// tests can switch (tests/support/flush.hpp).
#include <lever/special.hpp>

#include "../support/flush.hpp"

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

int main() {
#if LEVER_TEST_CASE == 1
    volatile double const x = 27.0; // erfc(x) is subnormal: flushed, it would be 0
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::erfc(double(x));
#elif LEVER_TEST_CASE == 2
    volatile double const x = -176.5; // |Γ(x)| is subnormal
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::tgamma(double(x));
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result != 0 ? 0 : 1;
}
