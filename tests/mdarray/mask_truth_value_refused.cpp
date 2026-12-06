// Must NOT compile: a mask is not one truth value (if (a < b) does not say whether every element
// or some element holds: lever::all, lever::any), and the message names the rule
// (tests/CMakeLists.txt, design/decisions.md S22).
#include <lever/mdarray.hpp>

int main() {
    lever::mdarray<double, lever::dims<1>> const a(3), b(3);
    if (a < b) return 1;
    return 0;
}
