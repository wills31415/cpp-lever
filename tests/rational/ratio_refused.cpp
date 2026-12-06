// Must NOT compile: a ratio leaving the range ±(2^63 − 1), or divided by zero, during constant
// evaluation is a compile error, never a wrong value; so is arithmetic at run time
// (tests/CMakeLists.txt chooses the case).
#include <lever/rational.hpp>

using namespace lever::literals;

#if LEVER_TEST_CASE == 1
constexpr lever::ratio refused = lever::ratio(0x7FFF'FFFF'FFFF'FFFF) + 1; // overflow of a sum
#elif LEVER_TEST_CASE == 2
constexpr lever::ratio refused = lever::ratio(1, 0x7FFF'FFFF'FFFF'FFFF) * (1/2_q); // of a product
#elif LEVER_TEST_CASE == 3
constexpr lever::ratio refused = 9'223'372'036'854'775'808_q; // 2^63: beyond the literal's range
#elif LEVER_TEST_CASE == 4
constexpr lever::ratio refused = 1/0_q; // division by zero
#elif LEVER_TEST_CASE == 5
constexpr lever::ratio refused = lever::ratio(1, 0); // zero denominator
#elif LEVER_TEST_CASE == 6
lever::ratio twice(lever::ratio a) { return a + a; } // arithmetic at run time: lever::rational's job
constexpr lever::ratio refused = twice(1/3_q);
#endif

int main() { return refused.num == 0 ? 0 : 1; }
