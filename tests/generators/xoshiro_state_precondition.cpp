// The all-zero state lies outside the period of xoshiro256++: the narrow contract of its state
// constructor (charter §4.4) is reported under the enforce semantic, and the program terminates.
#include <lever/generators.hpp>

int main() {
    lever::generators::xoshiro256pp g(0, 0, 0, 0);
    return g() == 0 ? 0 : 1;
}
