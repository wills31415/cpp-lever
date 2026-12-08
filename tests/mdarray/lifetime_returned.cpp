// The net N1 (design/decisions.md S26, S39): an expression returned from a function borrows a local
// array that dies with it. Clang says so (LEVER_LIFETIMEBOUND); a temporary moved into an expression
// is owned and passes. Built with Clang only (GCC sees nothing): the build must fail.
#include <lever/mdarray.hpp>

using vector = lever::mdarray<double, lever::dims<1>>;

auto owned() { return vector(3) + 1.0; } // owns its temporary: no warning

auto dangling() {
    vector x(3);
    return x + 1.0; // borrows x, which dies here
}

int main() {
    vector const a = owned();
    vector const b = dangling();
    return static_cast<int>(a[0] + b[0]);
}
