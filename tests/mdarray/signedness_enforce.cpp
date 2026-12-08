// A negative scalar does not fit in an array of unsigned integers: counts + (−1) violates the narrow
// contract of the adoption (design/decisions.md S26, F1); under enforce, the program terminates.
#include <lever/mdarray.hpp>

#include <cstddef>

int main() {
    lever::mdarray<std::size_t, lever::dims<1>> const counts(3);
    int const minus_one = -1;
    lever::mdarray<std::size_t, lever::dims<1>> const shifted = counts + minus_one;
    return static_cast<int>(shifted[0]);
}
