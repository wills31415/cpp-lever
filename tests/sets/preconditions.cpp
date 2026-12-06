// Every narrow contract of lever::sets (charter §4.4): under the enforce semantic, a violation is
// reported and the program terminates. One case per contract (LEVER_TEST_CASE, tests/CMakeLists.txt).
#include <lever/sets.hpp>

#include <limits>

int main() {
    namespace sets = lever::sets;
    [[maybe_unused]] volatile double nan = std::numeric_limits<double>::quiet_NaN();
    [[maybe_unused]] volatile int zero = 0;
#if LEVER_TEST_CASE == 1
    bool const result = sets::interval<double>(0, double(nan)).is_empty();
#elif LEVER_TEST_CASE == 2
    bool const result = sets::interval<int>(-sets::infinity, int(zero)).lower() == 0;
#elif LEVER_TEST_CASE == 3
    bool const result = sets::interval<int>(1, int(zero)).upper() == 0;
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result ? 0 : 1;
}
