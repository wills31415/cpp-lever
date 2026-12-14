// The structures with types of a user (tests/support/foreign.hpp): a field with no order, a
// commutative ring that is no field, an ordered field. The concepts read their declarations, and
// the conformance suites check their axioms on samples.
#include <lever/algebra>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/foreign.hpp"

namespace {

using foreign::fraction;
using foreign::gf7;
using foreign::z6;

static_assert(lever::field<gf7> && lever::commutative_ring<gf7> && lever::ring<gf7>);
static_assert(lever::commutative_ring<z6> && !lever::field<z6>);
static_assert(lever::field<fraction>);
static_assert(lever::adheres_to<gf7, lever::structures::ring>);          // the most specific gives the others
static_assert(!lever::adheres_to<z6, lever::structures::field>);

} // namespace

int main() {
    namespace conformance = lever::conformance;
    LEVER_TEST_CHECK(lever::test::failure(conformance::check_field<gf7>(foreign::draw_gf7)).empty());
    LEVER_TEST_CHECK(lever::test::failure(conformance::check_commutative_ring<z6>(foreign::draw_z6)).empty());
    LEVER_TEST_CHECK(lever::test::failure(conformance::check_field<fraction>(foreign::draw_fraction)).empty());
    return LEVER_TEST_RESULT();
}
