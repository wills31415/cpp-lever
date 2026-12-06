// Floating-point values and lever::integer: an explicit, exact conversion in each direction that
// says when the result is absent (charter §4.4), and no mixing in arithmetic (refused at compile
// time, design/decisions.md S6). The correctly rounded values are in arithmetic.cpp.
#include <lever/integer.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace {

using lever::integer;

template <class A, class B>
concept addable = requires(A a, B b) { a + b; };
template <class A, class B>
concept subtractable = requires(A a, B b) { a - b; };
template <class A, class B>
concept multipliable = requires(A a, B b) { a * b; };
template <class A, class B>
concept divisible = requires(A a, B b) { a / b; };
template <class A, class B>
concept remaindered = requires(A a, B b) { a % b; };
template <class A, class B>
concept equality = requires(A a, B b) { a == b; };
template <class A, class B>
concept ordered = requires(A a, B b) { a < b; };
template <class A, class B>
concept accumulable = requires(A& a, B b) { a += b; };
template <class A, class B>
concept mixes = addable<A, B> || addable<B, A> || subtractable<A, B> || subtractable<B, A> || multipliable<A, B> ||
                multipliable<B, A> || divisible<A, B> || divisible<B, A> || equality<A, B> || equality<B, A> ||
                ordered<A, B> || ordered<B, A> || accumulable<A, B>;

// Floating-point values never mix with integers, whatever the operation or the order.
static_assert(!mixes<integer, double>);
static_assert(!mixes<integer, float>);
static_assert(!mixes<integer, long double>);
static_assert(!std::convertible_to<double, integer>);
static_assert(!std::convertible_to<integer, double>);
static_assert(std::constructible_from<integer, double>); // explicit, checked
static_assert(std::constructible_from<double, integer>); // explicit, correctly rounded
static_assert(!std::constructible_from<long double, integer>); // no correctly rounded conversion yet

// Machine integers mix; ℤ has no division (a / b will be a rational), no remainder operator.
static_assert(addable<integer, int> && addable<unsigned long long, integer> && multipliable<integer, short>);
static_assert(equality<integer, long> && ordered<std::int64_t, integer> && accumulable<integer, unsigned>);
static_assert(!divisible<integer, integer> && !divisible<integer, int> && !remaindered<integer, integer>);
static_assert(!std::convertible_to<bool, integer> && !std::convertible_to<char, integer>);

bool refused(auto x) {
    try {
        static_cast<void>(integer(x));
        return false;
    } catch (std::domain_error const&) {
        return true;
    }
}

} // namespace

int main() {
    double const infinity = std::numeric_limits<double>::infinity();
    double const nan = std::numeric_limits<double>::quiet_NaN();

    // Exact integers are read exactly, at every magnitude.
    LEVER_TEST_CHECK(integer(0.0) == 0 && integer(-0.0) == 0 && sign(integer(-0.0)) == 0);
    LEVER_TEST_CHECK(integer(-3.0) == -3 && integer(1e15) == 1'000'000'000'000'000);
    LEVER_TEST_CHECK(integer(9007199254740993.0) == 9007199254740992); // the literal rounds first
    LEVER_TEST_CHECK(integer(0x1p64) == integer(1) * integer(0x1p32) * integer(0x1p32));
    LEVER_TEST_CHECK(integer(-0x1.fffffffffffffp1023) == -(pow(integer(2), 1024) - pow(integer(2), 971)));
    LEVER_TEST_CHECK(integer(0x1p127f) == pow(integer(2), 127));
    LEVER_TEST_CHECK(integer(static_cast<long double>(0x1p200)) == pow(integer(2), 200));
    LEVER_TEST_CHECK(integer(std::numeric_limits<long double>::max()) > pow(integer(2), 1000));

    // Everything else is absent from ℤ.
    LEVER_TEST_CHECK(refused(0.5) && refused(-2.5) && refused(1e-300) && refused(0x1.8p51 + 0.5));
    LEVER_TEST_CHECK(refused(std::numeric_limits<double>::denorm_min()) && refused(0.1f));
    LEVER_TEST_CHECK(refused(infinity) && refused(-infinity) && refused(nan));
    LEVER_TEST_CHECK(refused(std::numeric_limits<float>::infinity()) && refused(static_cast<long double>(nan)));
    LEVER_TEST_CHECK(refused(1.0L + std::numeric_limits<long double>::epsilon()));

    // Zero is +0; the largest values round to infinity with their sign.
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(static_cast<double>(integer())) == 0);
    LEVER_TEST_CHECK(static_cast<double>(pow(integer(2), 1024)) == infinity);
    LEVER_TEST_CHECK(static_cast<double>(-pow(integer(3), 1000)) == -infinity);
    LEVER_TEST_CHECK(static_cast<float>(pow(integer(2), 128)) == std::numeric_limits<float>::infinity());
    return LEVER_TEST_RESULT();
}
