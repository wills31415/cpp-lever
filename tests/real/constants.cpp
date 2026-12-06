// The named constants (lever::numbers): in double and float, the correct rounding of the exact value
// (tools/references/real.py, mpmath, rank 1; and the values of <numbers>, rank 2); in certified<F>,
// the tightest enclosure, constexpr; in lever::real, the exact value: its reads are the same
// roundings, its certified enclosure the same bounds, and its comparisons with the convergents of
// its continued fraction (close rationals, up to 2^−124 apart) are decided.
#include <lever/elementary/constants.hpp>
#include <lever/elementary/real.hpp>
#include <lever/rational.hpp>
#include <lever/real.hpp>

#include "../support/check.hpp"
#include "check.hpp"
#include "vectors.hpp"

#include <numbers>

namespace {

using lever::certified;
using lever::rational;
using lever::real;
namespace numbers = lever::numbers;

// The tightest enclosure is constexpr: two consecutive floating-point numbers around π.
constexpr certified<double> pi_enclosure = numbers::pi_v<certified<double>>;
static_assert(pi_enclosure.lower() == std::numbers::pi && pi_enclosure.upper() > std::numbers::pi);
static_assert(numbers::pi_v<certified<float>>.upper() == std::numbers::pi_v<float>);
static_assert(numbers::e_v<double> == std::numbers::e && numbers::ln2_v<float> == std::numbers::ln2_v<float>);

template <class R>
bool agree(real const& x, double binary64, float binary32, certified<double> const& enclosure64,
           certified<float> const& enclosure32, R reference) {
    certified<double> const c64(x);
    certified<float> const c32(x);
    return static_cast<double>(x) == binary64 && static_cast<float>(x) == binary32 && binary64 == reference &&
           c64.lower() == enclosure64.lower() && c64.upper() == enclosure64.upper() &&
           c32.lower() == enclosure32.lower() && c32.upper() == enclosure32.upper() &&
           enclosure64.upper() == lever::fpa::successor(enclosure64.lower()) &&
           enclosure32.upper() == lever::fpa::successor(enclosure32.lower());
}

#define LEVER_TEST_CONSTANT(name)                                                                              \
    LEVER_TEST_CHECK(agree(numbers::name##_v<real>, numbers::name##_v<double>, numbers::name##_v<float>,       \
                           numbers::name##_v<certified<double>>, numbers::name##_v<certified<float>>,          \
                           std::numbers::name##_v<double>))

} // namespace

int main() {
    LEVER_TEST_CONSTANT(e);
    LEVER_TEST_CONSTANT(log2e);
    LEVER_TEST_CONSTANT(log10e);
    LEVER_TEST_CONSTANT(pi);
    LEVER_TEST_CONSTANT(inv_pi);
    LEVER_TEST_CONSTANT(inv_sqrtpi);
    LEVER_TEST_CONSTANT(ln2);
    LEVER_TEST_CONSTANT(ln10);
    LEVER_TEST_CONSTANT(sqrt2);
    LEVER_TEST_CONSTANT(sqrt3);
    LEVER_TEST_CONSTANT(inv_sqrt3);
    LEVER_TEST_CONSTANT(phi);

    // Comparisons with the convergents p/q (|q| < 2^62), in the order of the catalogue.
    real const reals[] = {numbers::e_v<real>,     numbers::log2e_v<real>, numbers::log10e_v<real>,
                          numbers::pi_v<real>,    numbers::inv_pi_v<real>, numbers::inv_sqrtpi_v<real>,
                          numbers::ln2_v<real>,   numbers::ln10_v<real>,  numbers::sqrt2_v<real>,
                          numbers::sqrt3_v<real>, numbers::inv_sqrt3_v<real>, numbers::phi_v<real>};
    for (auto const& c : lever::test::real_vectors::comparisons) {
        rational const q(c.p, c.q);
        LEVER_TEST_CHECK((reals[c.constant] < q).is_true() == c.less && (reals[c.constant] > q).is_true() == !c.less);
        LEVER_TEST_CHECK((reals[c.constant] == q).is_false());
    }

    // Relations between the constants: one rounding of the whole expression.
    real const pi = numbers::pi_v<real>;
    LEVER_TEST_CHECK(static_cast<double>(1 / pi) == numbers::inv_pi_v<double>);
    LEVER_TEST_CHECK(static_cast<double>(numbers::log2e_v<real> * numbers::ln2_v<real>) == 1.0);
    LEVER_TEST_CHECK(static_cast<double>(2 * pi / 3) == 0x1.0c152382d7366p+1); // 2π/3, correctly rounded
    LEVER_TEST_CHECK((numbers::phi_v<real> * numbers::phi_v<real> - numbers::phi_v<real> == 1).is_undecided());
    // A copy of a constant shares its immortal node: no allocation, no count.
    real const copy = numbers::e_v<real>;
    LEVER_TEST_CHECK(static_cast<double>(copy) == std::numbers::e);
    return LEVER_TEST_RESULT();
}
