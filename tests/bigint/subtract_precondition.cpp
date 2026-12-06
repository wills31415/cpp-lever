// Subtraction below zero violates the narrow contract of natural::operator-= (charter §4.4): under
// the enforce semantic, the violation is reported and the program terminates.
#include <lever/bigint.hpp>

int main() {
    lever::bigint::natural const one(1), two(2);
    auto const difference = one - two;
    return difference.is_zero() ? 0 : 1;
}
