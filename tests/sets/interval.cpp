// lever::sets::interval<T>: bounds included, excluded and infinite; the normal form in ℤ (machine
// integers and lever::integer); the empty set; inclusion, equality, intersection, convex hull; the
// conversions of bounds that are refused; constant evaluation; and the conformance suite of the
// operations on sets, for intervals of doubles, ints, integers and rationals, and against a faulty type.
#include <lever/integer>
#include <lever/rational>
#include <lever/sets>

#include <lever/notions/sets/conformance.hpp>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <concepts>
#include <cstdint>
#include <limits>

namespace {

namespace sets = lever::sets;
using sets::open;
using reals = sets::interval<double>;
using integers = sets::interval<int>;
using lever::integer;
using lever::rational;

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr int int_max = std::numeric_limits<int>::max();
constexpr int int_min = std::numeric_limits<int>::min();

// Bounds and normal forms.
static_assert(reals(0, 1).contains(0) && !reals(open(0), 1).contains(0) && reals(open(0), 1).contains(1));
static_assert(integers(open(0), 3) == integers(1, 3) && integers(0, open(3)) == integers(0, 2));
static_assert(integers(open(0), open(1)).is_empty() && integers(open(0), open(2)) == integers(1, 1));
static_assert(reals(3, 1).is_empty() && reals(open(1), 1).is_empty() && reals(1, open(1)).is_empty());
static_assert(reals(1, 1).contains(1) && reals(1, 1) == reals(1.0) && !reals(open(0), open(0x1p-1074)).is_empty());
static_assert(reals(0, sets::infinity).upper_is_open() && !reals(0, sets::infinity).bounded_above());
static_assert(reals(0, inf) == reals(0, sets::infinity) && reals(-inf, inf) == reals::entire());
static_assert(reals(inf, inf).is_empty() && reals(-inf, -inf).is_empty() && reals(sets::infinity, 0).is_empty());
static_assert(reals(0, -sets::infinity).is_empty() && reals(open(-inf), 0) == reals(-sets::infinity, 0));
static_assert(!reals(0, inf).contains(inf) && !reals::entire().contains(inf) && !reals::entire().contains(-inf));
static_assert(reals(0, 1) == reals(-0.0, 1) && reals(-0.0, 0.0).contains(0.0) && reals(-0.0, 0.0).contains(-0.0));
static_assert(reals().is_empty() && reals() == reals::empty() && reals::empty() == reals(2, 1));
static_assert(reals::empty().bounded_below() && reals::empty().bounded_above() && reals::empty().lower_is_open());
// ℤ up to the limits of int: ]INT_MAX, +∞[ is a nonempty set of integers, none of them an int.
static_assert(integers(open(int_max), sets::infinity) != integers::empty());
static_assert(!integers(open(int_max), sets::infinity).contains(int_max));
static_assert(integers(open(int_max), int_max).is_empty() && integers(int_min, open(int_min)).is_empty());
static_assert(integers(open(int_max), sets::infinity).subset_of(integers(int_max, sets::infinity)));
static_assert(!integers(int_max, sets::infinity).subset_of(integers(open(int_max), sets::infinity)));
static_assert(integers(open(int_max - 1), sets::infinity) == integers(int_max, sets::infinity));
static_assert(integers(int_min, 0) != integers(-sets::infinity, 0) && integers(int_min, 0).contains(int_min));
// The limits of every integer type, and the infinities of every floating-point type.
static_assert(!sets::interval<unsigned>(open(4294967295u), sets::infinity).is_empty());
static_assert(sets::interval<unsigned>(open(4294967294u), sets::infinity) == sets::interval<unsigned>(4294967295u, sets::infinity));
static_assert(!sets::interval<short>(-sets::infinity, open(short(-32768))).is_empty());
static_assert(sets::interval<short>(-sets::infinity, open(short(-32767))) == sets::interval<short>(-sets::infinity, short(-32768)));
using bytes = sets::interval<unsigned char>;
static_assert(bytes(open(std::uint8_t(0)), std::uint8_t(3)) == bytes(std::uint8_t(1), std::uint8_t(3)));
static_assert(!std::constructible_from<bytes, int, int> && std::constructible_from<sets::interval<long long>, int, unsigned>);
static_assert(sets::interval<float>(0.0f, std::numeric_limits<float>::infinity()) == sets::interval<float>(0.0f, sets::infinity));
static_assert(sets::interval<float>(0.0f, sets::infinity).upper() == std::numeric_limits<float>::infinity());
static_assert(sets::interval<long double>(0.5L, std::numeric_limits<long double>::infinity()).upper() ==
              std::numeric_limits<long double>::infinity());
static_assert(!sets::interval<long double>::entire().contains(-std::numeric_limits<long double>::infinity()));
static_assert(std::constructible_from<sets::interval<long double>, double, float>);
static_assert(!std::constructible_from<sets::interval<double>, long double, double>);
// Inclusion, equality, intersection, convex hull.
static_assert(reals(open(0), 1).subset_of(reals(0, 1)) && !reals(0, 1).subset_of(reals(open(0), 1)));
static_assert(reals::empty().subset_of(reals(5, 6)) && !reals(5, 6).subset_of(reals::empty()));
static_assert(intersection(reals(0, 2), reals(open(1), 3)) == reals(open(1), 2));
static_assert(intersection(reals(0, 1), reals(2, 3)).is_empty() && intersection(reals(0, open(1)), reals(1, 2)).is_empty());
static_assert(intersection(reals(0, 1), reals(1, 2)) == reals(1, 1));
static_assert(convex_hull(reals(0, open(1)), reals(open(2), 3)) == reals(0, 3));
static_assert(convex_hull(reals(0, open(1)), reals(open(0), 1)) == reals(0, 1));
static_assert(convex_hull(reals::empty(), reals(1, 2)) == reals(1, 2) && convex_hull(reals(1, 2), reals()) == reals(1, 2));
static_assert(convex_hull(integers(0, 1), integers(5, 6)) == integers(0, 6));
static_assert(reals(open(0), 1).lower() == 0 && reals(open(0), 1).lower_is_open() && reals::entire().lower() == -inf);
static_assert(std::regular<reals> && std::regular<sets::interval<integer>> && std::regular<sets::interval<rational>>);

// Bounds that would change silently are refused: from a floating-point value into an int, into a
// narrower floating-point type; bool; NaN is a precondition (tests/sets/preconditions.cpp).
static_assert(std::constructible_from<reals, int, double> && std::constructible_from<sets::interval<float>, float, short>);
static_assert(!std::constructible_from<sets::interval<float>, float, int> && !std::constructible_from<reals, long long, int>);
static_assert(!std::constructible_from<integers, unsigned, int> && !std::constructible_from<integers, long long, int>);
static_assert(!std::constructible_from<integers, double, int> && !std::constructible_from<integers, int, double>);
static_assert(!std::constructible_from<sets::interval<float>, double, float>);
static_assert(!std::constructible_from<sets::interval<rational>, double, int>);
static_assert(!std::constructible_from<integers, bool, int>);
static_assert(!sets::interval_bound<bool> && sets::interval_bound<integer> && sets::interval_bound<rational>);
// A double does not mix with rational bounds: convert it, exactly.
template <class S, class X>
concept can_contain = requires(S const& set, X const& element) { set.contains(element); };
static_assert(!can_contain<sets::interval<rational>, double> && can_contain<sets::interval<rational>, int>);
static_assert(can_contain<sets::interval<rational>, integer> && can_contain<reals, int> && !can_contain<integers, char const*>);

// lever::integer declares its order discrete: its intervals are sets of integers.
static_assert(sets::discrete_order_v<integer> && sets::discrete_order_v<int> && !sets::discrete_order_v<bool>);
static_assert(!sets::discrete_order_v<rational> && !sets::discrete_order_v<double>);

constexpr bool integer_intervals() {
    using big = sets::interval<integer>;
    integer const huge = pow(integer(2), 100);
    return big(open(integer(0)), 3) == big(1, 3) && big(open(huge), sets::infinity) == big(huge + 1, sets::infinity) &&
           big(open(huge), open(huge + 1)).is_empty() && big(0, huge).contains(huge) && !big(0, open(huge)).contains(huge);
}
static_assert(integer_intervals());

constexpr bool rational_intervals() {
    using q = sets::interval<rational>;
    q const third(open(rational(1, 3)), rational(2, 3));
    return !third.contains(rational(1, 3)) && third.contains(rational(2, 3)) && third.contains(rational(1, 2)) &&
           q(open(0), 1) != q(0, 1) && intersection(third, q(rational(1, 2), 5)) == q(rational(1, 2), rational(2, 3));
}
static_assert(rational_intervals());

// Samples: bounds from a small pool, so that ties are frequent; each bound included, excluded or
// infinite. Doubles: dyadic values only (exact everywhere).
template <class T>
sets::interval<T> sample_interval(std::uint64_t u, T const (&pool)[8]) {
    T const& low = pool[u % 8];
    T const& high = pool[u / 8 % 8];
    switch (u / 64 % 6) {
    case 0:
        return sets::interval<T>(low, high);
    case 1:
        return sets::interval<T>(open(low), high);
    case 2:
        return sets::interval<T>(low, open(high));
    case 3:
        return sets::interval<T>(open(low), open(high));
    case 4:
        return (u / 384 % 2) == 0 ? sets::interval<T>(-sets::infinity, high) : sets::interval<T>(-sets::infinity, open(high));
    default:
        return sets::interval<T>(low, sets::infinity);
    }
}

constexpr double real_pool[8] = {-2, -0.5, 0, 0.25, 1, 1.5, 3, 0x1p-1074};
constexpr int int_pool[8] = {-3, -1, 0, 1, 2, 5, int_max, int_min};

// A faulty type: its "intersection" is the convex hull.
struct faulty {
    reals set;
    bool contains(double x) const { return set.contains(x); }
    bool subset_of(faulty const& other) const { return set.subset_of(other.set); }
    bool is_empty() const { return set.is_empty(); }
    friend faulty intersection(faulty const& first, faulty const& second) { return {convex_hull(first.set, second.set)}; }
    friend bool operator==(faulty const&, faulty const&) = default;
};

} // namespace

int main() {
    using lever::conformance::check_set_operations;
    auto const real_set = [](std::uint64_t u) { return sample_interval(u, real_pool); };
    auto const real_point = [](std::uint64_t u) { return real_pool[u % 8] + (u / 8 % 3 == 0 ? 0.125 : 0.0); };
    auto const doubles = check_set_operations<reals>(real_set, real_point, {.cases = 2000});
    LEVER_TEST_CHECK(doubles.passed && doubles.cases == 2000);

    auto const int_set = [](std::uint64_t u) { return sample_interval(u, int_pool); };
    auto const int_point = [](std::uint64_t u) { return int_pool[u % 8] + (u / 8 % 3 == 0 && u % 8 < 6 ? 1 : 0); };
    LEVER_TEST_CHECK(check_set_operations<integers>(int_set, int_point, {.cases = 2000}).passed);

    integer const big_pool[8] = {-3, -1, 0, 1, 2, 5, pow(integer(2), 80), -pow(integer(3), 50)};
    auto const big_set = [&](std::uint64_t u) { return sample_interval(u, big_pool); };
    auto const big_point = [&](std::uint64_t u) { return big_pool[u % 8] + integer(int(u / 8 % 3) - 1); };
    LEVER_TEST_CHECK(check_set_operations<sets::interval<integer>>(big_set, big_point, {.cases = 1000}).passed);

    rational const rational_pool[8] = {-2, rational(-1, 3), 0, rational(1, 3), rational(1, 2), 1, rational(7, 3), 4};
    auto const rational_set = [&](std::uint64_t u) { return sample_interval(u, rational_pool); };
    auto const rational_point = [&](std::uint64_t u) { return rational_pool[u % 8] + rational(int(u / 8 % 3) - 1, 7); };
    LEVER_TEST_CHECK(check_set_operations<sets::interval<rational>>(rational_set, rational_point, {.cases = 1000}).passed);

    // The suite refutes a type whose intersection is wrong, and names the law and the samples.
    auto const wrong = check_set_operations<faulty>([&](std::uint64_t u) { return faulty{real_set(u)}; }, real_point);
    LEVER_TEST_CHECK(!wrong.passed && lever::test::failure(wrong).find("x ∈ A ∩ B") != std::string::npos);

    // Run time agrees with constant evaluation; lower() and upper() on finite and infinite sides.
    reals const half(open(0.5), sets::infinity);
    LEVER_TEST_CHECK(half.lower() == 0.5 && half.upper() == inf && half.contains(1e300) && !half.contains(0.5));
    LEVER_TEST_CHECK(integer_intervals() && rational_intervals());
    return LEVER_TEST_RESULT();
}
