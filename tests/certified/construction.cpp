// lever::certified<F> is born from exact values only: machine integers, lever::integer,
// lever::rational and lever::ratio implicitly (their tightest enclosure, a point when the value is a
// floating-point number), a float or a double explicitly (the point; outward in a narrower format),
// never from given bounds; ±∞ and NaN are refused, floating-point values never mix. Conversions
// between formats, and to float and double (the correct rounding when decided).
#include <lever/certified>
#include <lever/rational>

#include "../support/check.hpp"
#include "check.hpp"

#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace {

using lever::certified;
using lever::integer;
using lever::rational;
using lever::test::enclosure;
using lever::test::same_bounds;
using namespace lever::literals;
using C = certified<double>;
using Cf = certified<float>;

template <class A, class B>
concept addable = requires(A a, B b) { a + b; };
template <class A, class B>
concept multipliable = requires(A a, B b) { a * b; };
template <class A, class B>
concept divisible = requires(A a, B b) { a / b; };
template <class A, class B>
concept subtractable = requires(A a, B b) { a - b; };
template <class A, class B>
concept ordered = requires(A a, B b) { a < b; };
template <class A, class B>
concept equality = requires(A a, B b) { a == b; };
template <class A, class B>
concept accumulable = requires(A& a, B b) { a += b; };
template <class A, class B>
concept mixes = addable<A, B> || addable<B, A> || subtractable<A, B> || subtractable<B, A> || multipliable<A, B> ||
                multipliable<B, A> || divisible<A, B> || divisible<B, A> || equality<A, B> || equality<B, A> ||
                ordered<A, B> || ordered<B, A> || accumulable<A, B>;

// Floating-point values never mix; exact values do, on both sides.
static_assert(!mixes<C, double> && !mixes<C, float> && !mixes<Cf, double> && !mixes<C, long double>);
static_assert(addable<C, int> && multipliable<std::uint64_t, C> && divisible<C, integer> && ordered<rational, C>);
static_assert(equality<C, lever::ratio> && accumulable<C, rational> && addable<Cf, C> && ordered<Cf, C>);
static_assert(std::same_as<decltype(Cf() + C()), C> && std::same_as<decltype(C() * Cf()), C>);
static_assert(std::same_as<decltype(C() < C()), lever::tribool> && std::same_as<decltype(C() == 1), lever::tribool>);

// Born from exact values: implicitly from the exact numbers, explicitly from a floating-point value;
// never from bounds (no constructor takes two floating-point values).
static_assert(std::convertible_to<int, C> && std::convertible_to<integer, C> && std::convertible_to<rational, C>);
static_assert(std::convertible_to<lever::ratio, C> && std::convertible_to<Cf, C> && !std::convertible_to<C, Cf>);
static_assert(std::constructible_from<C, double> && !std::convertible_to<double, C> && std::constructible_from<Cf, C>);
static_assert(!std::constructible_from<C, double, double> && !std::constructible_from<C, int, int>);
static_assert(!std::constructible_from<C, long double> && !std::convertible_to<bool, C> && !std::convertible_to<char, C>);
static_assert(std::constructible_from<double, C> && std::constructible_from<float, C> && !std::convertible_to<C, double>);
static_assert(!std::constructible_from<long double, C>);
static_assert(std::copyable<C> && std::default_initializable<C> && std::is_trivially_copyable_v<C>);

// Contracts (Lakos rule, charter §4.4): the narrow one is not noexcept; the ones that throw are not.
static_assert(!noexcept(lever::detail::certified_access::from_bounds(1.0, 2.0)));
static_assert(noexcept(C() + C()) && noexcept(C() * C()) && noexcept(C() < C()) && noexcept(abs(C())));
static_assert(!noexcept(C() / C()) && !noexcept(sqrt(C())) && !noexcept(static_cast<double>(C())) && !noexcept(C(0.5)));

// A machine integer: the point up to 2^p, beyond it the tightest enclosure.
static_assert(same_bounds(C(), 0.0, 0.0) && same_bounds(C(-7), -7.0, -7.0) && same_bounds(Cf(16777216), 0x1p24f, 0x1p24f));
static_assert(same_bounds(Cf(16777217), 0x1p24f, 0x1.000002p24f) && same_bounds(Cf(-16777217), -0x1.000002p24f, -0x1p24f));
static_assert(same_bounds(C(std::int64_t{1} << 62), 0x1p62, 0x1p62));
static_assert(same_bounds(C(std::numeric_limits<std::int64_t>::min()), -0x1p63, -0x1p63));
static_assert(same_bounds(C(std::numeric_limits<std::uint64_t>::max()), 0x1.fffffffffffffp63, 0x1p64));
static_assert(same_bounds(C((std::int64_t{1} << 53) + 1), 0x1p53, 0x1.0000000000001p53));

// A floating-point value: the point (−0 is +0); in float, a double is enclosed outward.
static_assert(same_bounds(C(0.1), 0.1, 0.1) && same_bounds(C(0.1f), static_cast<double>(0.1f), static_cast<double>(0.1f)));
static_assert(same_bounds(C(-0.0), 0.0, 0.0) && lever::test::clean(C(-0.0)));
static_assert(same_bounds(Cf(0.1), 0x1.999998p-4f, 0x1.99999ap-4f) && same_bounds(Cf(0.5), 0.5f, 0.5f));
static_assert(same_bounds(Cf(1e300), std::numeric_limits<float>::max(), std::numeric_limits<float>::infinity()));
static_assert(same_bounds(Cf(-1e300), -std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::max()));
static_assert(same_bounds(Cf(1e-300), 0.0f, std::numeric_limits<float>::denorm_min()));
static_assert(same_bounds(Cf(-1e-300), -std::numeric_limits<float>::denorm_min(), 0.0f));

// Between formats: exactly to the wider, outward to the narrower.
static_assert(same_bounds(C(Cf(0.1)), static_cast<double>(0x1.999998p-4f), static_cast<double>(0x1.99999ap-4f)));
static_assert(same_bounds(Cf(C(1) / C(3)), 0x1.555554p-2f, 0x1.555556p-2f));
static_assert(same_bounds(Cf(C(std::numeric_limits<double>::max())), std::numeric_limits<float>::max(),
                          std::numeric_limits<float>::infinity()));

// The correct rounding, when decided; points and bounds that round alike.
static_assert(static_cast<double>(C(0.5)) == 0.5 && static_cast<float>(C(0.1)) == 0.1f);
static_assert(static_cast<float>(C(1) / C(3)) == 0x1.555556p-2f && static_cast<double>(Cf(0.25)) == 0.25);
static_assert(lever::floating_point_arithmetic::detail::sign_bit(static_cast<float>(-C(1e-300))) && !lever::floating_point_arithmetic::detail::sign_bit(static_cast<float>(C(1e-300))));

// The literal: 1/10_q is the tenth, enclosed (0.1, a double, would be refused in an operation).
static_assert(same_bounds(C(1/10_q), 0x1.9999999999999p-4, 0x1.999999999999ap-4));
static_assert(same_bounds(C(3/4_q), 0.75, 0.75) && same_bounds(C(-1/3_q), -0x1.5555555555556p-2, -0x1.5555555555555p-2));

template <class E, class Function>
bool throws(Function f) {
    try {
        static_cast<void>(f());
    } catch (E const&) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    double const inf = std::numeric_limits<double>::infinity();
    double const largest = std::numeric_limits<double>::max();
    // Integers and rationals: the tightest enclosure, a point when exact.
    LEVER_TEST_CHECK(same_bounds(C(integer(3)), 3.0, 3.0));
    LEVER_TEST_CHECK(same_bounds(C(pow(integer(2), 1023)), 0x1p1023, 0x1p1023));
    LEVER_TEST_CHECK(same_bounds(C(pow(integer(2), 1024)), largest, inf));
    LEVER_TEST_CHECK(same_bounds(C(-pow(integer(2), 1024)), -inf, -largest));
    LEVER_TEST_CHECK(same_bounds(C(pow(integer(2), 1023) * 3 - 1), largest, inf)); // beyond max + ulp/2: ∞ to nearest
    LEVER_TEST_CHECK(same_bounds(C(pow(integer(2), 100) + 1), 0x1p100, 0x1.0000000000001p100));
    LEVER_TEST_CHECK(same_bounds(C(rational(1, 3)), 0x1.5555555555555p-2, 0x1.5555555555556p-2));
    LEVER_TEST_CHECK(same_bounds(C(rational(1, pow(integer(2), 1074))), 0x1p-1074, 0x1p-1074));
    LEVER_TEST_CHECK(same_bounds(C(rational(1, pow(integer(2), 1075))), 0.0, 0x1p-1074));
    LEVER_TEST_CHECK(same_bounds(C(rational(-1, pow(integer(2), 1080))), -0x1p-1074, 0.0));
    LEVER_TEST_CHECK(same_bounds(C(rational(largest)), largest, largest));
    LEVER_TEST_CHECK(lever::test::clean(C(rational(-1, pow(integer(2), 1080)))));

    // ±∞ and NaN are no real numbers.
    LEVER_TEST_CHECK(throws<lever::outside_domain>([&] { return C(inf); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([&] { return Cf(-inf); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return C(std::numeric_limits<double>::quiet_NaN()); }));

    // The correct rounding undecided: lever::undecidable, never a guess.
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return static_cast<double>(C(1) / C(3)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([] { return static_cast<double>(enclosure(1.0, 0x1.0000000000001p0)); }));
    LEVER_TEST_CHECK(static_cast<float>(enclosure(1.5, 0x1.8000000000001p0)) == 1.5f);
    LEVER_TEST_CHECK(throws<lever::undecidable>([&] { return static_cast<double>(C(largest) + C(largest)); }));
    LEVER_TEST_CHECK(static_cast<float>(enclosure(-0x1p-200, 0x1p-200)) == 0.0f &&
                     !lever::floating_point_arithmetic::detail::sign_bit(static_cast<float>(enclosure(-0x1p-200, 0x1p-200))));

    // Midpoint and width.
    LEVER_TEST_CHECK(enclosure(1.0, 3.0).midpoint() == 2.0 && enclosure(1.0, 3.0).width() == 2.0);
    LEVER_TEST_CHECK(enclosure(-largest, largest).midpoint() == 0.0 && enclosure(-largest, largest).width() == inf);
    LEVER_TEST_CHECK(C(5).width() == 0.0 && !lever::floating_point_arithmetic::detail::sign_bit(C(5).width()));
    LEVER_TEST_CHECK(enclosure(0x1p-1074, 0x1p-1073).midpoint() >= 0x1p-1074);
    return LEVER_TEST_RESULT();
}
