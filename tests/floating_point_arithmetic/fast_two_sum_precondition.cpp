// fast_two_sum(a, b) requires |a| ≥ |b| or a = 0 (a narrow contract, charter §4.4): under the
// enforce semantic, a violation is reported and the program terminates.
#include <lever/floating_point_arithmetic>

int main() {
    volatile double const a = 1.0, b = 2.0;
    auto const [s, e] = lever::floating_point_arithmetic::fast_two_sum(double(a), double(b));
    return s == 3.0 && e == 0.0 ? 0 : 1;
}
