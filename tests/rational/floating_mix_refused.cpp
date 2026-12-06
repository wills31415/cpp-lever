// Must NOT compile: a floating-point value does not mix with an exact rational (tests/CMakeLists.txt).
#include <lever/rational.hpp>

int main() {
    lever::rational const x(1, 3);
    auto const y = x * 0.5;
    return y.is_zero() ? 0 : 1;
}
