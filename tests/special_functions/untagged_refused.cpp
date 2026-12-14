// Must NOT compile: erf has no correctly rounded version yet, so the call without lever::approximate
// (which asks for the reference) is refused, and the message names the rule (design/decisions.md S27).
#include <lever/special_functions>

int main() {
    double const y = lever::erf(0.5);
    return y > 0 ? 0 : 1;
}
