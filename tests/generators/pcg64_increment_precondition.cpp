// An even increment is not one of pcg64's streams: the narrow contract of from_state (charter
// §4.4) is reported under the enforce semantic, and the program terminates.
#include <lever/generators.hpp>

int main() {
    auto g = lever::generators::pcg64::from_state({0, 1}, {0, 2});
    return g() == 0 ? 0 : 1;
}
