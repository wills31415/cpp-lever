// Positions beyond the exact integers of float (2²⁴): writing 10⁸ · i into floats violates the narrow
// contract of S38 (checked once per statement); under enforce, the program terminates.
#include <lever/mdarray.hpp>

int main() {
    auto [i] = lever::axis<1>();
    lever::mdarray<float, lever::dims<1>> w(3);
    w[i] = 100000000 * i;
    return static_cast<int>(w[0]);
}
