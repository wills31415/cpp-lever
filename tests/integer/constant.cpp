// lever::integer is usable in constant evaluation: every operation, checked by static_assert (an
// integer owns an allocation, so each check compares inside one constant expression).
#include <lever/integer>
#include <lever/notions/integer/text.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <limits>

namespace {

using lever::integer;
// Machine integers as arguments: no argument-dependent lookup, the names are brought in.
using lever::div_euclid;
using lever::gcd;
using lever::rem_euclid;

constexpr integer two_to(unsigned k) { return pow(integer(2), k); }

// Machine integers, exactly, the most negative ones included.
static_assert(integer(std::numeric_limits<std::int64_t>::min()) == -two_to(63));
static_assert(integer(std::numeric_limits<std::uint64_t>::max()) == two_to(64) - 1);
static_assert(integer(static_cast<signed char>(-128)) == -128 && integer(static_cast<short>(-1)) < 0);
static_assert(integer(0) == integer() && sign(integer(0)) == 0 && integer(0).is_zero());

// Ring operations, mixed with machine integers.
static_assert(two_to(64) - two_to(65) == -two_to(64));
static_assert(-two_to(64) * -two_to(64) == two_to(128) && -(-integer(5)) == 5 && +integer(-5) == -5);
static_assert((two_to(100) + 1) * (two_to(100) - 1) == two_to(200) - 1);
static_assert(3 - two_to(64) < 0 && two_to(64) > -two_to(65) && -two_to(64) < -two_to(63));
static_assert(abs(-two_to(70)) == two_to(70) && sign(-two_to(70)) == -1 && two_to(70).bit_length() == 71);

// Euclidean division, every sign: 0 ≤ r < |b|.
static_assert(div_euclid(7, 2) == 3 && rem_euclid(7, 2) == 1);
static_assert(div_euclid(-7, 2) == -4 && rem_euclid(-7, 2) == 1);
static_assert(div_euclid(7, -2) == -3 && rem_euclid(7, -2) == 1);
static_assert(div_euclid(-7, -2) == 4 && rem_euclid(-7, -2) == 1);
static_assert(div_euclid(-6, 3) == -2 && rem_euclid(-6, 3) == 0 && div_euclid(-6, -3) == 2);
static_assert(rem_euclid(-two_to(130), two_to(64) + 1) == two_to(64) - 3 && div_euclid(0, -5) == 0);

// gcd ≥ 0, pow with 0^0 = 1.
static_assert(gcd(-12, 18) == 6 && gcd(0, -5) == 5 && gcd(0, 0) == 0 && gcd(-two_to(100), two_to(64) * 3) == two_to(64));
static_assert(pow(integer(0), 0) == 1 && pow(integer(-2), 63) == -two_to(63) && pow(integer(-3), 4u) == 81);

// Floating point, both ways: correctly rounded, exact.
static_assert(static_cast<double>(two_to(53) + 1) == 0x1p53 && static_cast<double>(two_to(53) + 3) == 0x1.0000000000002p53);
static_assert(static_cast<float>(-(two_to(24) + 1)) == -0x1p24f && static_cast<double>(-two_to(1100)) == -std::numeric_limits<double>::infinity());
static_assert(std::bit_cast<std::uint64_t>(static_cast<double>(integer())) == 0);
static_assert(integer(-0x1p100) == -two_to(100) && integer(123.0f) == 123);

// Decimal text.
static_assert(lever::to_decimal(-two_to(64)) == "-18446744073709551616" && lever::to_decimal(integer()) == "0");
static_assert(lever::from_decimal("-18446744073709551616") == -two_to(64) && lever::from_decimal("+7") == 7);
static_assert(!lever::from_decimal("--1") && !lever::from_decimal("-") && !lever::from_decimal(""));

} // namespace

int main() { return LEVER_TEST_RESULT(); }
