// two_product(a, b) requires an error that is a floating-point number (a narrow contract, charter
// §4.4): here exponent(a) + exponent(b) = −1200 < −969, the error would lie below the least
// subnormal. Under the enforce semantic, the violation is reported and the program terminates.
#include <lever/floating_point_arithmetic>

int main() {
    volatile double const a = 0x1.0000001p-600, b = 0x1.0000001p-600;
    auto const [p, e] = lever::floating_point_arithmetic::two_product(double(a), double(b));
    return p == 0 && e == 0 ? 0 : 1;
}
