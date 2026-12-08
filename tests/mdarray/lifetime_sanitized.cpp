// The hole the net N1 leaves (design/decisions.md S39, S40): an expression named, then returned by
// value, borrows a local array that dies with the function; no compiler warns. AddressSanitizer
// reports the read. Registered only in builds under AddressSanitizer (the Verification variant).
#include <lever/mdarray.hpp>

using vector = lever::mdarray<double, lever::dims<1>>;

auto escaped() {
    vector x(1000); // its elements on the heap
    auto e = x + 1.0;
    return e; // e borrows x
}

int main() {
    auto const e = escaped();
    vector const y = e; // reads x, freed: heap-use-after-free
    return static_cast<int>(y[0]);
}
