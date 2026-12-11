// The named constants (<lever/numbers.hpp>, design/decisions.md S53): in float and double with this
// header alone, the values of <numbers>; refused in an integer type (compile-time check of the
// variable template's use, through a concept).
#include <lever/numbers.hpp>

#include "../support/check.hpp"

#include <numbers>

static_assert(lever::numbers::pi_v<double> == std::numbers::pi && lever::numbers::e_v<double> == std::numbers::e);
static_assert(lever::numbers::ln2_v<float> == std::numbers::ln2_v<float> && lever::numbers::phi_v<double> == std::numbers::phi);
static_assert(lever::numbers::sqrt2_v<double> == std::numbers::sqrt2 && lever::numbers::inv_sqrt3_v<float> == std::numbers::inv_sqrt3_v<float>);

int main() {
    LEVER_TEST_CHECK(lever::numbers::log10e_v<double> == std::numbers::log10e && lever::numbers::inv_pi_v<double> == std::numbers::inv_pi);
    return LEVER_TEST_RESULT();
}
