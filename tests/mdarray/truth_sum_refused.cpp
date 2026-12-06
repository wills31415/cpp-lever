// Must NOT compile: i is absent on the left and summed, and its terms are truth values (a sum of
// booleans, the sixth rule of the index notation: lever::all(i)(…), any or count say what is meant),
// and the message names the rule (tests/CMakeLists.txt, design/decisions.md S22).
#include <lever/mdarray.hpp>

int main() {
    auto [i, j] = lever::axis<2>();
    lever::mdarray<double, lever::dims<1>> const x(3);
    lever::mdarray<double, lever::dims<2>> const a(3, 4);
    lever::mdarray<bool, lever::dims<1>> below(4);
    below[j] = x[i] < a[i, j];
    return below[0] ? 1 : 0;
}
