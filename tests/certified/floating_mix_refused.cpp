// Must NOT compile (tests/CMakeLists.txt): a floating-point value never mixes with a certified
// number (0.1 is not 1/10, and a double carries no enclosure); the message names the reason.
#include <lever/certified.hpp>

int main() {
    lever::certified<double> const x = 1;
    auto const y = x + 0.5;
    return y.lower() > 0 ? 0 : 1;
}
