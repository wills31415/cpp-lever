// In an environment that flushes subnormal numbers to zero, the laws over double refuse to run and the
// program terminates with a message (charter §4.1; lever/notions/floating_point_arithmetic/environment.hpp): the check is made when
// a law over double is constructed. One case per kind of law (LEVER_TEST_CASE, tests/CMakeLists.txt),
// registered only on the processors whose mode the tests can switch (tests/support/flush.hpp).
#include <lever/probability>

#include "../support/flush.hpp"

#include <cstdint>

#ifndef LEVER_TEST_FLUSH
#    error "this test needs a processor whose flush mode tests/support/flush.hpp can switch"
#endif

int main() {
#if LEVER_TEST_CASE == 1
    volatile double const x = 38.0; // Φ(−38) is subnormal: flushed, it would be 0
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::probability::laws::normal({.mean = 0, .stddev = 1}).cdf(-double(x), lever::approximate);
#elif LEVER_TEST_CASE == 2
    volatile double const k = 1; // P(X = 1) = 2^−1060 · (1 − 2^−1060)
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::probability::laws::geometric({.p = 0x1p-1060}).pmf(static_cast<std::int64_t>(k), lever::approximate);
#elif LEVER_TEST_CASE == 3
    volatile double const x = 745.5; // Q(1, 745.5) = e^−745.5 is subnormal: flushed, it would be 0
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::probability::laws::gamma({.shape = 1, .rate = 1}).ccdf(double(x), lever::approximate);
#elif LEVER_TEST_CASE == 4
    volatile double const x = 0x1p-1060; // I_x(1, 2) ≈ 2x is subnormal: flushed, it would be 0
    lever::test::set_mode(lever::test::get_mode() | lever::test::flush_bits);
    volatile double const result = lever::probability::laws::beta({.alpha = 1, .beta = 2}).cdf(double(x), lever::approximate);
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result != 0 ? 0 : 1;
}
