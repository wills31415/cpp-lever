// The Euclidean division by zero violates the narrow contract of div_euclid (charter §4.4): under
// the enforce semantic, the violation is reported and the program terminates.
#include <lever/integer.hpp>

int main() {
    lever::integer const one(1), zero;
    return lever::div_euclid(one, zero).is_zero() ? 0 : 1;
}
