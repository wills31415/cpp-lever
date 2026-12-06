// Division by zero violates the narrow contract of divide (charter §4.4): under the enforce
// semantic, the violation is reported and the program terminates.
#include <lever/bigint.hpp>

int main() {
    lever::bigint::natural const one(1), zero;
    auto const quotient = one / zero;
    return quotient.is_zero() ? 0 : 1;
}
