// Must NOT compile: j is absent on the left and appears once on the right (guard 1 of the index
// notation: a forgotten axis is never summed silently), and the message names the rule
// (tests/CMakeLists.txt, design/decisions.md S21).
#include <lever/mdarray.hpp>

int main() {
    using namespace lever::axes;
    lever::mdarray<double, lever::dims<2>> const a(3, 4);
    lever::mdarray<double, lever::dims<1>> row_sums(3);
    row_sums[i] = a[i, j];
    return static_cast<int>(row_sums[0]);
}
