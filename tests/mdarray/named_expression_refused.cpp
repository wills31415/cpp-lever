// Must NOT compile: a named expression is refused, and the message says why (tests/CMakeLists.txt,
// design/decisions.md S19).
#include <lever/mdarray.hpp>

int main() {
    lever::mdarray<double, lever::dims<1>> const a(3), b(3);
    auto e = a + b;
    lever::mdarray<double, lever::dims<1>> const c = e;
    return static_cast<int>(c[0]);
}
