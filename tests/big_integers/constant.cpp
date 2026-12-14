// lever::big_integers is usable in constant evaluation: every operation, checked by static_assert (on
// MSVC, this is also the portable path of the double-word primitives).
#include <lever/big_integers>
#include <lever/notions/big_integers/text.hpp>

#include "../support/check.hpp"

namespace {

using lever::big_integers::natural;

constexpr natural hex(char const* text) { return *lever::big_integers::from_hex(text); }

// (2^128 − 1)² = 2^256 − 2^129 + 1.
static_assert(hex("ffffffffffffffffffffffffffffffff") * hex("ffffffffffffffffffffffffffffffff") ==
              hex("fffffffffffffffffffffffffffffffe00000000000000000000000000000001"));
static_assert(to_hex(natural(~0ULL) + natural(1)) == "10000000000000000");
static_assert((natural(1) << 64) - natural(1) == natural(~0ULL));
static_assert((hex("123456789abcdef0123456789abcdef") >> 68) == hex("123456789abcde"));
static_assert(hex("10000000000000000") > natural(~0ULL));

// The identity of Euclidean division, with a single-word divisor 3^40 + 7 (a constexpr variable
// cannot hold an allocation: the check is a function).
constexpr bool euclid_holds() {
    natural const a = natural(1) << 200, b = hex("a8b8b452291fe828");
    auto const [quotient, remainder] = divide(a, b);
    return quotient * b + remainder == a && remainder < b;
}
static_assert(euclid_holds());

// Multi-word divisor: (2^256 − 1) / (2^128 + 1) = 2^128 − 1, remainder 0.
static_assert(divide(hex("ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"),
                     hex("100000000000000000000000000000001")) ==
              lever::big_integers::division{hex("ffffffffffffffffffffffffffffffff"), natural()});

static_assert(to_decimal(natural(1) << 64) == "18446744073709551616");
static_assert(lever::big_integers::from_decimal("340282366920938463463374607431768211456") == (natural(1) << 128));
static_assert(gcd(natural(1) << 100, hex("c0000000000000000000")) == (natural(1) << 78));
static_assert((natural(1) << 130).bit_length() == 131 && (natural(1) << 130).trailing_zeros() == 130);

} // namespace

int main() { return LEVER_TEST_RESULT(); }
