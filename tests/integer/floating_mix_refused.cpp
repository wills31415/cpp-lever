// Must NOT compile: a floating-point value does not mix with an exact integer (tests/CMakeLists.txt).
#include <lever/integer.hpp>

int main() {
    lever::integer const n(1);
    auto const m = n + 0.5;
    return m.is_zero() ? 0 : 1;
}
