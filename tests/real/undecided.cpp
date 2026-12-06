// What a real cannot decide (Richardson, 1968), and says so (charter §1, §2.1): identities of equal
// reals known only by balls stay undecided up to the precision ceiling, and their use as a bool, the
// read of a quotient by a number that is 0 without proof, and the read of a value exactly halfway
// between two floating-point numbers but not known exactly, throw lever::undecidable. And the
// comparisons that must be decided are: distinct reals, however close.
#include <lever/elementary/real.hpp>
#include <lever/real.hpp>

#include "../support/check.hpp"
#include "check.hpp"

#include <stdexcept>

namespace {

using lever::real;
using lever::undecidable;
using lever::test::throws;
using namespace lever::literals;

} // namespace

int main() {
    real const two = 2;
    real const root = sqrt(two);
    real const pi = lever::numbers::pi_v<real>;

    // Identities that hold but are not decided.
    LEVER_TEST_CHECK((root * root == two).is_undecided());
    LEVER_TEST_CHECK((root * root < two).is_undecided() && (root * root >= two).is_undecided());
    LEVER_TEST_CHECK((lever::sin(pi) == 0).is_undecided());
    LEVER_TEST_CHECK((lever::exp(lever::log(real(7))) == 7).is_undecided());
    LEVER_TEST_CHECK((root == root).is_undecided()); // a real with itself: only its balls are known
    // Their use as a bool, and the reads they make undecidable.
    LEVER_TEST_CHECK(throws<undecidable>([&] { return static_cast<bool>(root * root == two); }));
    LEVER_TEST_CHECK(throws<undecidable>([&] { return static_cast<double>(1 / (root * root - 2)); }));
    LEVER_TEST_CHECK(throws<undecidable>([&] { return static_cast<double>(sqrt(root * root - 2)); }));
    LEVER_TEST_CHECK(throws<undecidable>([&] { return lever::certified<double>(1 / (root * root - 2)); }));
    // A midpoint of two doubles known only by balls: 1 + 2^-53 as (√2)² / 2 + 2^-53.
    real const midpoint = root * root / 2 + real(0x1p-53);
    LEVER_TEST_CHECK(throws<undecidable>([&] { return static_cast<double>(midpoint); }));
    LEVER_TEST_CHECK(static_cast<float>(midpoint) == 1.0f); // far from a midpoint of floats: decided
    // The same midpoint known exactly is decided (ties to even).
    LEVER_TEST_CHECK(static_cast<double>(1 + real(0x1p-53)) == 1.0);
    // ... and a value straddling 0 below the least subnormal reads +0 (the sign of a zero is not decided).
    LEVER_TEST_CHECK(static_cast<double>(root * root - 2) == 0.0);

    // Distinct reals, however close, are decided (at the level that separates them).
    real const tiny = pow(real(2), -10000);
    LEVER_TEST_CHECK((root * root + tiny > two).is_true() && (root * root - tiny < two).is_true());
    LEVER_TEST_CHECK((root * root + tiny == two).is_false());
    LEVER_TEST_CHECK((pi > 355/113_q).is_false() && (pi < 355/113_q).is_true());
    LEVER_TEST_CHECK((root != (14142135623730951/10000000000000000_q)).is_true());
    // Beyond the ceiling (16 384 bits), a difference is not seen.
    real const smaller = pow(real(2), -20000);
    LEVER_TEST_CHECK((root * root + smaller == two).is_undecided());
    // Kleene's connectives keep what is decided.
    LEVER_TEST_CHECK(((root * root == two) || (root < 2)).is_true());
    LEVER_TEST_CHECK(((root * root == two) && (root > 2)).is_false());
    return LEVER_TEST_RESULT();
}
