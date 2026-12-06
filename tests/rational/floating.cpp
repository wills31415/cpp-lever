// Floating-point values and lever::rational: an explicit, exact conversion in each direction, no
// mixing in arithmetic (refused at compile time), and the results absent from ℚ signaled by
// std::domain_error (charter §4.4, case 3; design/decisions.md S7). The correctly rounded values
// are in arithmetic.cpp.
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace {

using lever::integer;
using lever::rational;

template <class A, class B>
concept addable = requires(A a, B b) { a + b; };
template <class A, class B>
concept subtractable = requires(A a, B b) { a - b; };
template <class A, class B>
concept multipliable = requires(A a, B b) { a * b; };
template <class A, class B>
concept divisible = requires(A a, B b) { a / b; };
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

// Floating-point values never mix with rationals, whatever the operation or the order.
static_assert(!mixes<rational, double> && !mixes<rational, float> && !mixes<rational, long double>);
static_assert(!std::convertible_to<double, rational> && !std::convertible_to<rational, double>);
static_assert(std::constructible_from<rational, double> && std::constructible_from<rational, long double>);
static_assert(std::constructible_from<double, rational> && std::constructible_from<float, rational>);
static_assert(!std::constructible_from<long double, rational>); // no correctly rounded conversion yet

// Machine integers and integers mix, both ways; integer / integer is a rational.
static_assert(addable<rational, int> && addable<unsigned long long, rational> && multipliable<rational, short>);
static_assert(divisible<integer, rational> && divisible<rational, integer> && accumulable<rational, integer>);
static_assert(equality<rational, long> && ordered<std::int64_t, rational> && ordered<integer, rational>);
static_assert(std::same_as<decltype(integer(1) / integer(2)), rational> && std::same_as<decltype(integer(1) / 2), rational>);
static_assert(std::same_as<decltype(2u / integer(1)), rational>);
static_assert(!std::convertible_to<bool, rational> && !std::convertible_to<char, rational>);
static_assert(!std::convertible_to<rational, integer>); // floor, ceil or trunc say how

template <class F>
bool refused(F value) {
    try {
        static_cast<void>(rational(value));
        return false;
    } catch (std::domain_error const&) {
        return true;
    }
}

template <class Operation>
bool signals(Operation const& operation) {
    try {
        static_cast<void>(operation());
        return false;
    } catch (std::domain_error const&) {
        return true;
    }
}

} // namespace

int main() {
    // Every finite floating-point value is a rational, read exactly.
    LEVER_TEST_CHECK(rational(0.0) == 0 && rational(-0.0) == 0 && sign(rational(-0.0)) == 0);
    LEVER_TEST_CHECK(rational(-2.5) == rational(-5, 2) && rational(0x1p-1074) == rational(1, pow(integer(2), 1074)));
    LEVER_TEST_CHECK(rational(0x1p100f) == pow(integer(2), 100) && rational(0x1.8p-148f) * pow(integer(2), 149) == 3);
    LEVER_TEST_CHECK(rational(std::numeric_limits<double>::max()) == pow(integer(2), 1024) - pow(integer(2), 971));
    LEVER_TEST_CHECK(rational(std::numeric_limits<long double>::denorm_min()) > 0);
    LEVER_TEST_CHECK(rational(static_cast<long double>(0.1)) == rational(0.1));

    // ±∞ and NaN are not rationals.
    double const infinity = std::numeric_limits<double>::infinity();
    LEVER_TEST_CHECK(refused(infinity) && refused(-infinity) && refused(std::numeric_limits<double>::quiet_NaN()));
    LEVER_TEST_CHECK(refused(std::numeric_limits<float>::infinity()) && refused(std::numeric_limits<long double>::quiet_NaN()));

    // A result absent from ℚ is signaled: a zero denominator, division by zero, 1/0 in every form.
    rational const zero, one(1);
    LEVER_TEST_CHECK(signals([] { return rational(1, 0); }) && signals([] { return rational(0, 0); }));
    LEVER_TEST_CHECK(signals([&] { return one / zero; }) && signals([&] { return zero / zero; }));
    LEVER_TEST_CHECK(signals([] { return integer(1) / integer(0); }) && signals([] { return 5 / integer(); }));
    LEVER_TEST_CHECK(signals([&] { return inverse(zero); }) && signals([&] { return pow(zero, -1); }));
    LEVER_TEST_CHECK(signals([&] {
        rational x = one;
        x /= 0;
        return x;
    }));
    LEVER_TEST_CHECK(!signals([&] { return pow(zero, 0); }) && pow(zero, 0) == 1);

    // Zero is +0; the largest values round to infinity with their sign, the smallest to signed zeros.
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(static_cast<double>(zero)) == 0);
    LEVER_TEST_CHECK(static_cast<double>(rational(pow(integer(2), 1024))) == infinity);
    LEVER_TEST_CHECK(static_cast<float>(rational(-pow(integer(3), 100), 7)) == -std::numeric_limits<float>::infinity());
    LEVER_TEST_CHECK(std::bit_cast<std::uint32_t>(static_cast<float>(rational(-1, pow(integer(10), 50)))) == 0x8000'0000u);
    return LEVER_TEST_RESULT();
}
