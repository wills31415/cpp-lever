// Must terminate (tests/CMakeLists.txt): the library's access to computed bounds has a narrow
// contract, low ≤ high, checked under `enforce` (charter §4.4).
#include <lever/certified.hpp>

int main() {
    volatile double const low = 2.0;
    volatile double const high = 1.0;
    auto const x = lever::detail::certified_access::from_bounds(double(low), double(high));
    return x.lower() <= x.upper() ? 0 : 1;
}
