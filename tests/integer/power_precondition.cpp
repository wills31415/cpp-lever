// A negative exponent violates the narrow contract of pow (charter §4.4): 2^−1 is not in ℤ. Under
// the enforce semantic, the violation is reported and the program terminates.
#include <lever/integer.hpp>

int main() {
    int const exponent = -1;
    return pow(lever::integer(2), exponent).is_zero() ? 0 : 1;
}
