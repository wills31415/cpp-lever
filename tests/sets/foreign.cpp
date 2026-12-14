// Intervals whose bounds are of a type of a user (tests/support/foreign.hpp): an ordered field of
// exact fractions, which the library has never seen. Membership, emptiness, inclusion, intersection
// and convex hull need only its total order.
#include <lever/sets>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/foreign.hpp"

namespace {

namespace sets = lever::sets;
using foreign::fraction;
using interval = sets::interval<fraction>;

static_assert(sets::interval_bound<fraction>);
static_assert(!sets::interval_bound<foreign::gf7>);       // a field with no order bounds no interval
static_assert(!sets::discrete_order_v<fraction>);          // its points are not the integers

} // namespace

int main() {
    interval const unit(fraction(0), fraction(1));
    LEVER_TEST_CHECK(unit.contains(fraction(1, 2)) && unit.contains(fraction(0)) && !unit.contains(fraction(3, 2)));
    LEVER_TEST_CHECK(!interval(sets::open(fraction(0)), fraction(1)).contains(fraction(0)));
    LEVER_TEST_CHECK(interval(fraction(1), fraction(0)).is_empty() && interval().is_empty());
    LEVER_TEST_CHECK(interval(fraction(0), sets::infinity).contains(fraction(1000)) && !interval(fraction(0), sets::infinity).bounded_above());
    interval const third(fraction(1, 3), fraction(2));
    LEVER_TEST_CHECK(intersection(unit, third) == interval(fraction(1, 3), fraction(1)));
    LEVER_TEST_CHECK(convex_hull(unit, third) == interval(fraction(0), fraction(2)));
    LEVER_TEST_CHECK(intersection(unit, third).subset_of(unit) && !unit.subset_of(third));
    LEVER_TEST_CHECK(unit.lower() == fraction(0) && unit.upper() == fraction(1) && !unit.lower_is_open());

    auto const draw_point = foreign::draw_fraction;
    auto const draw_set = [](std::uint64_t u) {
        fraction const a = foreign::draw_fraction(u), b = foreign::draw_fraction(lever::mix(u, 1));
        return (u >> 20) % 2 == 0 ? interval(a, b) : interval(sets::open(a), b);
    };
    LEVER_TEST_CHECK(lever::test::failure(lever::conformance::check_set_operations<interval>(draw_set, draw_point)).empty());
    return LEVER_TEST_RESULT();
}
