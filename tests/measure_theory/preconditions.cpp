// Every narrow contract of lever::measure_theory (charter §4.4): under the enforce semantic, a violation
// is reported and the program terminates. One case per contract (LEVER_TEST_CASE, tests/CMakeLists.txt).
#include <lever/measure_theory.hpp>
#include <lever/rational.hpp>

#include <limits>

int main() {
    namespace meas = lever::measure_theory;
    using lever::rational;
    [[maybe_unused]] volatile int one = 1;
    [[maybe_unused]] volatile double nan = std::numeric_limits<double>::quiet_NaN();
#if LEVER_TEST_CASE == 1
    bool const result = meas::extended_nonnegative<rational>(rational(-int(one), 2)).is_finite();
#elif LEVER_TEST_CASE == 2
    bool const result = (rational(-int(one)) * meas::lebesgue<rational>).factor().is_finite();
#elif LEVER_TEST_CASE == 3
    bool const result = meas::affine_map<rational>(rational(int(one) - 1), 1).slope() == 0;
#elif LEVER_TEST_CASE == 4
    bool const result = meas::total_mass(meas::lebesgue<rational>).value() == int(one);
#elif LEVER_TEST_CASE == 5
    bool const result = meas::dirac_measure<double, rational>(double(nan)).point() == 0;
#else
#    error "unknown LEVER_TEST_CASE"
#endif
    return result ? 0 : 1;
}
