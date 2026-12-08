// Must NOT compile: a name closes its axes (design/decisions.md S26), and `x[j]` alone cannot be closed
// (j appears once: guard 1), so using it is refused, and the message says why (tests/CMakeLists.txt).
#include <lever/mdarray.hpp>

int main() {
    auto [i, j] = lever::axis<2>();
    lever::mdarray<double, lever::dims<1>> const x(3);
    lever::mdarray<double, lever::dims<1>> r(3);
    auto e = x[j];
    r[i] = e * x[i];
    return static_cast<int>(r[0]);
}
