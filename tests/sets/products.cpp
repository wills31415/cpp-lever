// The difference of two intervals and sets::finite_union; the cartesian product and the power — one
// notion: the power is a product, the product is associative, a point is whatever has n coordinates —,
// its membership (honest: a tribool when a coordinate may not be decided), inclusion, equality,
// intersection, difference; the semiring of sets, by its conformance suite, on intervals of doubles,
// ints, integers and rationals, on products and powers, and against a faulty type; constant
// evaluation.
#include <lever/integer>
#include <lever/rational>
#include <lever/real>
#include <lever/sets>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <tuple>
#include <utility>

namespace {

namespace sets = lever::sets;
using sets::open;
using lever::integer;
using lever::rational;
using Z = sets::interval<int>;
using Q = sets::interval<rational>;
using R = sets::interval<double>;

template <class S>
constexpr std::size_t pieces(sets::finite_union<S> const& u) {
    return static_cast<std::size_t>(u.end() - u.begin());
}

// The families on which a measure is given.
static_assert(sets::semiring_of_sets<Z> && sets::semiring_of_sets<Q> && sets::semiring_of_sets<R>);
static_assert(sets::semiring_of_sets<sets::interval<integer>>);
static_assert(sets::semiring_of_sets<decltype(sets::product(Z(), Q()))> && sets::semiring_of_sets<decltype(sets::power<3>(R()))>);
static_assert(!sets::semiring_of_sets<int> && !sets::semiring_of_sets<sets::finite_union<Z>>);

// I ∖ J: the points of I below J and those above it.
constexpr bool differences_of_intervals() {
    auto const rest = difference(Z(0, 10), Z(3, 4));
    auto const q = difference(Q(0, 10), Q(3, 4));
    auto const around = difference(Q(0, 1), Q(open(0), open(1)));                 // the two ends
    sets::finite_union<Z> const one = Z(2, 5), none = Z();
    return pieces(rest) == 2 && rest.begin()[0] == Z(0, 2) && rest.begin()[1] == Z(5, 10) && rest.contains(7) && !rest.contains(3) &&
           !rest.contains(11) && !rest.is_empty() &&
           pieces(q) == 2 && q.begin()[0] == Q(0, open(3)) && q.begin()[1] == Q(open(4), 10) && q.contains(rational(5, 2)) && !q.contains(3) &&
           pieces(around) == 2 && around.begin()[0] == Q(0, 0) && around.begin()[1] == Q(1, 1) &&
           difference(Z(0, 10), Z(0, 10)).is_empty() && difference(Z(), Z(0, 1)).is_empty() && pieces(difference(Z(0, 10), Z())) == 1 &&
           pieces(difference(Z(0, 10), Z(20, 30))) == 1 && difference(Z(0, 10), Z(-5, 3)).begin()[0] == Z(4, 10) &&
           pieces(difference(Z(0, 10), Z(-5, 3))) == 1 && difference(Z(0, 10), Z::entire()).is_empty() &&
           pieces(difference(Z::entire(), Z(0, 0))) == 2 && difference(Z::entire(), Z(0, 0)).contains(-7) &&
           pieces(difference(Z(0, 10), Z(-sets::infinity, 4))) == 1 && pieces(difference(Z(0, 10), Z(4, sets::infinity))) == 1 &&
           // a set of the family is the union of one piece, of none when it is empty
           pieces(one) == 1 && one.contains(3) && none.is_empty() && pieces(none) == 0 && !none.contains(0);
}
static_assert(differences_of_intervals());

// One notion: the power is a product, the product is associative, a point is whatever has n coordinates.
constexpr bool one_notion() {
    auto const r = sets::product(Z(0, 2), Z(0, 3));
    auto const cube = sets::power<3>(Z(0, 1));
    auto const mixed = sets::product(Q(0, 1), Z(0, 5));                           // a part of ℚ × ℤ
    auto const [first, second] = r;                                               // its factors, as those of a tuple
    return sets::power<2>(Z(0, 1)) == sets::product(Z(0, 1), Z(0, 1)) && cube == sets::product(Z(0, 1), Z(0, 1), Z(0, 1)) &&
           sets::product(sets::product(Z(0, 1), Z(2, 3)), Z(4, 5)) == sets::product(Z(0, 1), Z(2, 3), Z(4, 5)) &&
           sets::product(Z(0, 1), sets::product(Z(2, 3), Z(4, 5))) == sets::product(Z(0, 1), Z(2, 3), Z(4, 5)) &&
           sets::power<2>(sets::product(Z(0, 1), Z(2, 3))) == sets::product(Z(0, 1), Z(2, 3), Z(0, 1), Z(2, 3)) &&
           sets::product(sets::power<2>(Z(0, 1)), Z(4, 5)) == sets::product(Z(0, 1), Z(0, 1), Z(4, 5)) &&
           sets::product(Z(0, 1)) == Z(0, 1) && sets::power<1>(Z(0, 1)) == Z(0, 1) &&
           r.contains(1, 2) && r.contains(std::array{1, 2}) && r.contains(std::tuple{1, 2}) && r.contains(std::pair{2, 3}) &&
           r.contains(std::tuple{1L, short(2)}) && !r.contains(3, 0) && !r.contains(std::array{0, 4}) &&
           cube.contains(0, 1, 1) && !cube.contains(0, 2, 1) && cube.contains(std::array{1, 1, 1}) &&
           mixed.contains(rational(1, 2), 3) && !mixed.contains(rational(3, 2), 3) && !mixed.contains(rational(1, 2), 6) &&
           first == Z(0, 2) && second == Z(0, 3) && get<1>(r) == Z(0, 3);
}
static_assert(one_notion());
static_assert(std::same_as<decltype(sets::product(sets::product(Z(), Q()), R())), decltype(sets::product(Z(), Q(), R()))>);
static_assert(std::same_as<decltype(sets::product(Z())), Z> && std::same_as<decltype(sets::power<1>(Z())), Z>);
static_assert(std::tuple_size_v<decltype(sets::power<4>(Z()))> == 4);
// The whole space of a product: the product of the whole lines.
static_assert(decltype(sets::product(Z(), Q()))::entire() == sets::product(Z::entire(), Q::entire()));
static_assert(decltype(sets::power<3>(R()))::entire().contains(1e300, -1e300, 0.0) && !decltype(sets::power<3>(R()))::entire().is_empty());

constexpr bool operations_on_products() {
    auto const r = sets::product(Z(0, 2), Z(0, 3));
    auto const hole = sets::product(Z(1, 1), Z(1, 2));
    auto const rest = difference(r, hole);
    std::size_t in_r = 0, in_rest = 0;
    for (int x = -1; x <= 3; ++x) {
        for (int y = -1; y <= 4; ++y) {
            in_r += r.contains(x, y) ? 1 : 0;
            in_rest += rest.contains(x, y) ? 1 : 0;
            if (rest.contains(x, y) != (r.contains(x, y) && !hole.contains(x, y))) {
                return false;
            }
        }
    }
    return in_r == 12 && in_rest == 10 && pieces(rest) == 4 &&
           // an empty factor empties the product: one empty set
           sets::product(Z(0, 2), Z()).is_empty() && sets::product(Z(0, 2), Z()) == sets::product(Z(), Z(5, 6)) &&
           sets::product(Z(0, 2), Z()) == decltype(r)() && !r.is_empty() &&
           hole.subset_of(r) && !r.subset_of(hole) && decltype(r)().subset_of(hole) && r.subset_of(r) &&
           intersection(r, sets::product(Z(1, 5), Z(-2, 1))) == sets::product(Z(1, 2), Z(0, 1)) &&
           intersection(r, sets::product(Z(5, 6), Z(0, 1))).is_empty() &&
           difference(r, r).is_empty() && pieces(difference(r, sets::product(Z(7, 8), Z(0, 3)))) == 1 &&
           pieces(difference(r, decltype(r)())) == 1 && difference(decltype(r)(), r).is_empty() &&
           // in ℝ × ℝ: a rectangle less a smaller one inside it, four rectangles
           pieces(difference(sets::product(Q(0, 3), Q(0, 3)), sets::product(Q(1, 2), Q(1, 2)))) == 4 &&
           // in three factors: at most two pieces for each
           pieces(difference(sets::power<3>(Q(0, 3)), sets::power<3>(Q(1, 2)))) == 6;
}
static_assert(operations_on_products());

// A faulty semiring: its difference forgets the points above.
struct faulty {
    Z set;
    bool contains(int x) const { return set.contains(x); }
    bool subset_of(faulty const& other) const { return set.subset_of(other.set); }
    bool is_empty() const { return set.is_empty(); }
    friend faulty intersection(faulty const& first, faulty const& second) { return {intersection(first.set, second.set)}; }
    friend sets::finite_union<faulty> difference(faulty const& first, faulty const& second) {
        auto const rest = difference(first.set, second.set);
        return rest.is_empty() ? sets::finite_union<faulty>() : sets::finite_union<faulty>(faulty{*rest.begin()});
    }
    friend bool operator==(faulty const&, faulty const&) = default;
};
static_assert(sets::semiring_of_sets<faulty>);

constexpr double real_pool[8] = {-2, -0.5, 0, 0.25, 1, 1.5, 3, 0x1p-1074};
constexpr int int_pool[8] = {-3, -1, 0, 1, 2, 5, std::numeric_limits<int>::max(), std::numeric_limits<int>::min()};

// An interval by index: bounds from a pool, each side included, excluded or infinite.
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

} // namespace

int main() {
    using lever::conformance::check_semiring_of_sets;
    using lever::conformance::check_set_operations;
    using lever::test::failure;

    // The intervals are a semiring of sets.
    auto const real_set = [](std::uint64_t u) { return sample_interval(u, real_pool); };
    auto const real_point = [](std::uint64_t u) { return real_pool[u % 8] + (u / 8 % 3 == 0 ? 0.125 : 0.0); };
    LEVER_TEST_CHECK(failure(check_semiring_of_sets<R>(real_set, real_point, {.cases = 3000})).empty());
    auto const int_set = [](std::uint64_t u) { return sample_interval(u, int_pool); };
    auto const int_point = [](std::uint64_t u) { return int_pool[u % 8] + (u / 8 % 3 == 0 && u % 8 < 6 ? 1 : 0); };
    LEVER_TEST_CHECK(failure(check_semiring_of_sets<Z>(int_set, int_point, {.cases = 3000})).empty());
    integer const big_pool[8] = {-3, -1, 0, 1, 2, 5, pow(integer(2), 80), -pow(integer(3), 50)};
    auto const big_set = [&](std::uint64_t u) { return sample_interval(u, big_pool); };
    auto const big_point = [&](std::uint64_t u) { return big_pool[u % 8] + integer(int(u / 8 % 3) - 1); };
    LEVER_TEST_CHECK(failure(check_semiring_of_sets<sets::interval<integer>>(big_set, big_point, {.cases = 1500})).empty());
    rational const rational_pool[8] = {-2, rational(-1, 3), 0, rational(1, 3), rational(1, 2), 1, rational(7, 3), 4};
    auto const rational_set = [&](std::uint64_t u) { return sample_interval(u, rational_pool); };
    auto const rational_point = [&](std::uint64_t u) { return rational_pool[u % 8] + rational(int(u / 8 % 3) - 1, 7); };
    LEVER_TEST_CHECK(failure(check_semiring_of_sets<Q>(rational_set, rational_point, {.cases = 1500})).empty());

    // The products of sets of semirings are sets, and a semiring: in ℚ × ℤ (points as tuples), in ℝ³
    // (points as arrays), and for a product written out against a power.
    using mixed = decltype(sets::product(Q(), Z()));
    auto const mixed_set = [&](std::uint64_t u) { return sets::product(rational_set(lever::mix(u, 1)), int_set(lever::mix(u, 2))); };
    auto const mixed_point = [&](std::uint64_t u) { return std::tuple(rational_point(lever::mix(u, 3)), int_point(lever::mix(u, 4))); };
    LEVER_TEST_CHECK(failure(check_set_operations<mixed>(mixed_set, mixed_point, {.cases = 2000})).empty());
    LEVER_TEST_CHECK(failure(check_semiring_of_sets<mixed>(mixed_set, mixed_point, {.cases = 2000})).empty());
    using cube = decltype(sets::power<3>(R()));
    auto const cube_set = [&](std::uint64_t u) {
        return cube(std::array{real_set(lever::mix(u, 1)), real_set(lever::mix(u, 2)), real_set(lever::mix(u, 3))});
    };
    auto const cube_point = [&](std::uint64_t u) {
        return std::array{real_point(lever::mix(u, 4)), real_point(lever::mix(u, 5)), real_point(lever::mix(u, 6))};
    };
    LEVER_TEST_CHECK(failure(check_set_operations<cube>(cube_set, cube_point, {.cases = 2000})).empty());
    LEVER_TEST_CHECK(failure(check_semiring_of_sets<cube>(cube_set, cube_point, {.cases = 2000})).empty());
    for (std::uint64_t u = 0; u < 500; ++u) {
        auto const as_power = cube_set(u);
        auto const [a, b, c] = as_power;
        auto const written_out = sets::product(a, b, c);
        auto const point = cube_point(u);
        LEVER_TEST_CHECK(as_power == written_out && written_out == as_power);
        LEVER_TEST_CHECK(as_power.contains(point) == written_out.contains(point[0], point[1], point[2]));
        LEVER_TEST_CHECK(as_power.contains(point) == written_out.contains(std::tuple(point[0], point[1], point[2])));
    }

    // Membership is honest: a coordinate that may not be decided makes the answer a tribool.
    auto const square = sets::product(Q(0, 1), Q(0, 1));
    lever::real const root = sqrt(lever::real(2));
    lever::tribool const inside = square.contains(rational(1, 2), root * root / lever::real(2));   // x = 1 exactly, not decided
    LEVER_TEST_CHECK(inside.is_undecided() && square.contains(rational(1, 2), root - lever::real(1)).is_true());
    LEVER_TEST_CHECK(square.contains(rational(3, 2), root * root / lever::real(2)).is_false());    // the first coordinate decides
    LEVER_TEST_CHECK(difference(square, sets::product(Q(2, 3), Q(2, 3))).contains(rational(1, 2), root - lever::real(1)).is_true());

    // The suite refutes a type whose difference is wrong, by a law of the difference or of the unions
    // made from it, and names the law.
    auto const wrong = check_semiring_of_sets<faulty>([&](std::uint64_t u) { return faulty{int_set(u)}; }, int_point);
    std::string const why = failure(wrong);
    LEVER_TEST_CHECK(!wrong.passed && (why.find("x ∈ A ∖ B") != std::string::npos || why.find("x ∈ A ∪ B") != std::string::npos));
    return LEVER_TEST_RESULT();
}
