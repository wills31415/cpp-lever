// lever::rational is usable in constant evaluation: every operation, checked by static_assert (a
// rational owns allocations, so each check compares inside one constant expression).
#include <lever/rational>
#include <lever/notions/rational/text.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <limits>

namespace {

using lever::integer;
using lever::rational;
using namespace lever::literals;

constexpr integer two_to(unsigned exponent) { return pow(integer(2), exponent); }

// Normalized on construction: gcd 1, positive denominator; equal values have equal members.
static_assert(rational(2, 4).numerator() == 1 && rational(2, 4).denominator() == 2);
static_assert(rational(3, -6).numerator() == -1 && rational(3, -6).denominator() == 2);
static_assert(rational(0, -5) == rational() && rational(0, -5).denominator() == 1 && rational().is_zero());
static_assert(rational(-two_to(70), -two_to(68) * 3) == rational(4, 3));

// Machine integers, integers and compile-time ratios convert implicitly and exactly.
static_assert(rational(std::numeric_limits<std::int64_t>::min()) == -two_to(63));
static_assert(rational(two_to(64)).denominator() == 1 && rational(two_to(64)) == two_to(64));
static_assert(rational(1/3_q) == rational(1, 3) && rational(-7/14_q) == rational(-1, 2));
static_assert([] {
    rational x = 2/3_q;
    x += 1/3_q;
    return x == 1;
}());

// ℤ is not closed under division: integer / integer is a rational, machine integers on either side.
static_assert(integer(1) / 3 == rational(1, 3) && 6 / integer(4) == rational(3, 2) && -two_to(64) / two_to(66) == rational(-1, 4));

// Field operations, mixed with machine integers and integers.
static_assert(rational(1, 3) + rational(1, 6) == rational(1, 2) && rational(1, 2) - rational(1, 3) == rational(1, 6));
static_assert(rational(2, 3) * rational(9, 4) == rational(3, 2) && rational(2, 3) / rational(4, 9) == rational(3, 2));
static_assert(rational(1, 3) * 3 == 1 && 5 - rational(1, 2) == rational(9, 2) && rational(1, 3) * 0 == 0);
static_assert(-rational(1, 3) == rational(-1, 3) && +rational(1, 3) == rational(1, 3) && -rational() == 0);
static_assert(rational(1, 6) + rational(-1, 6) == 0 && (rational(1, 6) + rational(-1, 6)).denominator() == 1);
static_assert(rational(1, two_to(64) - 1) + rational(1, two_to(64) + 1) == rational(two_to(65), two_to(128) - 1));

// Exact total order.
static_assert(rational(1, 3) < rational(1, 2) && rational(-1, 2) < rational(-1, 3) && rational(-1, 3) < 0);
static_assert(rational(two_to(64) + 1, two_to(64)) > 1 && rational(two_to(64) - 1, two_to(64)) < 1);
static_assert(rational(1, 2) <= rational(2, 4) && rational(1, 2) >= rational(2, 4) && rational(3) > integer(2));

// abs, sign, inverse, pow (every integer exponent), floor, ceil, trunc.
static_assert(abs(rational(-3, 4)) == rational(3, 4) && sign(rational(-3, 4)) == -1 && sign(rational()) == 0);
static_assert(inverse(rational(-3, 4)) == rational(-4, 3) && inverse(rational(5)) == rational(1, 5));
static_assert(pow(rational(-2, 3), 3) == rational(-8, 27) && pow(rational(-2, 3), -3) == rational(-27, 8));
static_assert(pow(rational(), 0) == 1 && pow(rational(7, 5), 0u) == 1 && pow(rational(1, 2), -64) == two_to(64));
static_assert(pow(rational(1), std::numeric_limits<std::int64_t>::min()) == 1);
static_assert(floor(rational(-7, 2)) == -4 && ceil(rational(-7, 2)) == -3 && trunc(rational(-7, 2)) == -3);
static_assert(floor(rational(7, 2)) == 3 && ceil(rational(7, 2)) == 4 && trunc(rational(7, 2)) == 3);
static_assert(floor(rational(-4)) == -4 && ceil(rational(-4)) == -4 && trunc(rational()) == 0);

// Floating point, both ways: exact, correctly rounded.
static_assert(rational(0.5) == rational(1, 2) && rational(-0.75f) == rational(-3, 4) && rational(-0.0).is_zero());
static_assert(rational(0.1) == rational(3602879701896397, two_to(55)));
static_assert(rational(std::numeric_limits<double>::denorm_min()) == rational(1, two_to(1074)));
static_assert(static_cast<double>(rational(1, 3)) == 1.0 / 3.0 && static_cast<float>(rational(2, 3)) == 2.0f / 3.0f);
static_assert(static_cast<double>(rational(1, two_to(1075))) == 0.0); // a tie, to the even zero
static_assert(std::bit_cast<std::uint64_t>(static_cast<double>(rational(-1, two_to(1076)))) == 0x8000'0000'0000'0000u);
static_assert(static_cast<double>(rational(3, two_to(1076))) == std::numeric_limits<double>::denorm_min());
static_assert(static_cast<double>(-rational(two_to(1024))) == -std::numeric_limits<double>::infinity());

// Decimal text.
static_assert(lever::to_decimal(rational(-6, 4)) == "-3/2" && lever::to_decimal(rational(4, 2)) == "2");
static_assert(lever::from_decimal<rational>("-6/4") == rational(-3, 2) && lever::from_decimal<rational>("+7") == 7);
static_assert(!lever::from_decimal<rational>("1/0") && !lever::from_decimal<rational>("1/-2"));

} // namespace

int main() { return LEVER_TEST_RESULT(); }
