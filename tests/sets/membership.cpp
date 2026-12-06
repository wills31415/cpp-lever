// Membership is honest (charter §1, §2.1): for a number whose comparisons may not be decided
// (lever::real, lever::certified<F>), x ∈ I is a lever::tribool — decided when the comparisons with
// the bounds are, undecided otherwise — and reading an undecided membership as a bool throws
// lever::undecidable. The conformance suite of the operations on sets holds with these memberships
// (the verdict "certified": no law refuted).
#include <lever/certified.hpp>
#include <lever/integer.hpp>
#include <lever/rational.hpp>
#include <lever/real.hpp>
#include <lever/sets.hpp>

#include <lever/sets/conformance.hpp>

#include "../support/check.hpp"

#include <concepts>
#include <cstdint>

namespace {

namespace sets = lever::sets;
using sets::open;
using lever::certified;
using lever::rational;
using lever::real;
using lever::tribool;
using unit_interval = sets::interval<rational>;

static_assert(std::same_as<decltype(unit_interval(0, 1).contains(rational(1, 2))), bool>);
static_assert(std::same_as<decltype(unit_interval(0, 1).contains(std::declval<real const&>())), tribool>);
static_assert(std::same_as<decltype(sets::interval<int>(0, 1).contains(std::declval<certified<double> const&>())), tribool>);

template <class F>
bool throws_undecidable(F const& f) {
    try {
        static_cast<void>(f());
    } catch (lever::undecidable const&) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    unit_interval const closed(0, 1);
    unit_interval const half_open(0, open(1));
    real const root = sqrt(real(2));
    real const one_by_balls = root * root / 2; // exactly 1, known only by balls

    // Decided memberships: the comparisons with the bounds are decided.
    LEVER_TEST_CHECK(closed.contains(root / 2).is_true() && closed.contains(root).is_false());
    LEVER_TEST_CHECK(half_open.contains(real(1)).is_false() && closed.contains(real(1)).is_true());
    LEVER_TEST_CHECK(closed.contains(one_by_balls - pow(real(2), -1000)).is_true());
    // Undecided: 1 ≤ 1 and 1 < 1 cannot be decided on balls straddling 1.
    LEVER_TEST_CHECK(closed.contains(one_by_balls).is_undecided() && half_open.contains(one_by_balls).is_undecided());
    LEVER_TEST_CHECK(throws_undecidable([&] { return static_cast<bool>(closed.contains(one_by_balls)); }));
    // Kleene's logic keeps what is decided: x ∈ [0, 1] or x ∈ [1/2, 2] holds for x near 1.
    unit_interval const wide(rational(1, 2), 2);
    LEVER_TEST_CHECK((closed.contains(one_by_balls) || wide.contains(one_by_balls)).is_true());
    LEVER_TEST_CHECK((closed.contains(one_by_balls) && sets::interval<int>(3, 4).contains(one_by_balls)).is_false());
    // Unbounded sides and the empty set decide by themselves.
    LEVER_TEST_CHECK(unit_interval(0, sets::infinity).contains(one_by_balls).is_true());
    LEVER_TEST_CHECK(unit_interval::empty().contains(one_by_balls).is_false());

    // Certified numbers: the enclosure of 1/3 against the bound 1/3 is undecided, against 1/4 decided.
    certified<double> const third = rational(1, 3);
    LEVER_TEST_CHECK(unit_interval(rational(1, 3), 1).contains(third).is_undecided());
    LEVER_TEST_CHECK(unit_interval(rational(1, 4), 1).contains(third).is_true());
    LEVER_TEST_CHECK(unit_interval(rational(1, 2), 1).contains(third).is_false());
    // A point enclosure is decided against any bound: 1/2 is a double.
    certified<double> const half = rational(1, 2);
    LEVER_TEST_CHECK(unit_interval(rational(1, 2), 1).contains(half).is_true());
    LEVER_TEST_CHECK(unit_interval(open(rational(1, 2)), 1).contains(half).is_false());
    // Bounds of type int, an element certified.
    LEVER_TEST_CHECK(sets::interval<int>(0, 1).contains(third).is_true());

    // The suite of the operations on sets, with memberships of certified numbers: never refuted.
    rational const pool[6] = {0, rational(1, 3), rational(1, 2), 1, rational(-2, 3), 3};
    auto const draw_set = [&](std::uint64_t u) {
        rational const& low = pool[u % 6];
        rational const& high = pool[u / 6 % 6];
        return (u / 36 % 2) == 0 ? unit_interval(low, high) : unit_interval(open(low), high);
    };
    auto const draw_point = [&](std::uint64_t u) { return certified<double>(pool[u % 6] + rational(int(u / 6 % 3) - 1, 5)); };
    auto const report = lever::conformance::check_set_operations<unit_interval>(draw_set, draw_point, {.cases = 500});
    LEVER_TEST_CHECK(report.passed);
    return LEVER_TEST_RESULT();
}
