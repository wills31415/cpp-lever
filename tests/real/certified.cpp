// A real enclosed by a certified number: certified<F>(x) is the tightest enclosure that the ceiling
// proves (two consecutive floating-point numbers around the value, the point when the value is a
// floating-point number known exactly), checked against lever::rational (exact, rank 1) on the
// arithmetic vectors; and a certified number mixed with a real gives a certified result.
#include <lever/certified>
#include <lever/rational>
#include <lever/real>

#include "../certified/check.hpp"
#include "../support/check.hpp"
#include "check.hpp"
#include "vectors.hpp"

#include <type_traits>

namespace {

using lever::certified;
using lever::rational;
using lever::real;
using lever::test::as_double;
using lever::test::tightest;
using namespace lever::literals;

template <class F>
void enclosures() {
    for (auto const& c : lever::test::real_vectors::arithmetic) {
        double const x = as_double(c.x);
        double const y = as_double(c.y);
        rational const a(x);
        rational const b(y);
        real const u(x);
        real const v(y);
        rational const values[] = {a + b, a - b, a * b, a / b, (a + b) / 3 - a * b / 7};
        real const reals[] = {u + v, u - v, u * v, u / v, (u + v) / 3 - u * v / 7};
        for (int i = 0; i < 5; ++i) {
            certified<F> const enclosure(reals[i]);
            LEVER_TEST_CHECK(tightest(enclosure, values[i], values[i]));
        }
    }
}

} // namespace

int main() {
    enclosures<double>();
    enclosures<float>();
    // An exact floating-point value known exactly: the point.
    certified<double> const two(sqrt(real(4)));
    LEVER_TEST_CHECK(two.lower() == 2.0 && two.upper() == 2.0);
    // A floating-point value known only by balls: two ulps around it at the ceiling.
    real const root = sqrt(real(2));
    certified<double> const almost_two(root * root);
    LEVER_TEST_CHECK(almost_two.lower() == lever::floating_point_arithmetic::predecessor(2.0) &&
                     almost_two.upper() == lever::floating_point_arithmetic::successor(2.0));
    // Irrational: the two neighbours.
    certified<double> const enclosure(root);
    LEVER_TEST_CHECK(enclosure.lower() == 0x1.6a09e667f3bccp+0 && enclosure.upper() == 0x1.6a09e667f3bcdp+0);
    // Mixed: certified (the real enclosed, then the certified operation).
    certified<double> const one = 1;
    auto const sum = one + root;
    static_assert(std::is_same_v<decltype(sum), certified<double> const>);
    LEVER_TEST_CHECK(sum.lower() <= 0x1.3504f333f9de6p+1 && 0x1.3504f333f9de6p+1 <= sum.upper());
    auto const quotient = root / certified<float>(2);
    static_assert(std::is_same_v<decltype(quotient), certified<float> const>);
    LEVER_TEST_CHECK((quotient < 1/2_q).is_false() && (quotient < 1).is_true());
    LEVER_TEST_CHECK((root * one - one == certified<double>(root) - 1).is_undecided());
    return LEVER_TEST_RESULT();
}
