// Every narrow contract of lever::random (charter §4.4): under the enforce semantic, a violation is
// reported and the program terminates. One case per contract (LEVER_TEST_CASE, tests/CMakeLists.txt).
#include <lever/random.hpp>
#include <lever/random/integer.hpp>
#include <lever/random/rational.hpp>

#include <cstdint>

int main() {
    namespace rnd = lever::random;
    lever::generators::philox4x64 g(1);
    [[maybe_unused]] volatile std::uint64_t zero = 0;
    [[maybe_unused]] volatile double above_one = 1.5;
#if LEVER_TEST_CASE == 1
    bool const result = rnd::uniform_below(std::uint64_t(zero), g) == 0;
#elif LEVER_TEST_CASE == 2
    bool const result = rnd::uniform_int(3, 2 + int(zero), g) == 0;
#elif LEVER_TEST_CASE == 3
    bool const result = rnd::bernoulli_trial(std::uint64_t(2), std::uint64_t(1) + zero, g);
#elif LEVER_TEST_CASE == 4
    bool const result = rnd::bernoulli_trial(double(above_one), g);
#elif LEVER_TEST_CASE == 5
    bool const result = rnd::uniform_below(lever::integer(zero), g).is_zero();
#elif LEVER_TEST_CASE == 6
    bool const result = rnd::bernoulli_trial(lever::rational(3, 2), g);
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result ? 0 : 1;
}
