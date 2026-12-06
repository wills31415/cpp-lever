// Must NOT compile (tests/CMakeLists.txt): a floating-point value never mixes with a real number (0.1
// is not 1/10); the message names the reason.
#include <lever/real.hpp>

int main() {
    lever::real const x = 1;
    auto const y = x * 0.1;
    return (y < 1).is_true() ? 0 : 1;
}
