// Every operation of lever::big_integers::natural against the reference vectors of Python's int
// (tools/references/bigint.py, charter §2.2): exact equality.
#include <lever/big_integers>
#include <lever/notions/big_integers/text.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstdio>
#include <string_view>

namespace {

using lever::big_integers::natural;
namespace vectors = lever::test::bigint_vectors;

natural parse(std::string_view hexadecimal) {
    auto const value = lever::big_integers::from_hex(hexadecimal);
    if (!value) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(hexadecimal.size()), hexadecimal.data());
        ++lever::test::failures;
        return natural();
    }
    return *value;
}

// The text of the vectors is also the reference of to_hex.
bool same(natural const& value, std::string_view hexadecimal) {
    return value == parse(hexadecimal) && lever::big_integers::to_hex(value) == hexadecimal;
}

} // namespace

int main() {
    for (auto const& c : vectors::additive_cases) {
        natural const a = parse(c.a), b = parse(c.b);
        LEVER_TEST_CHECK(same(a, c.a));
        LEVER_TEST_CHECK(same(a + b, c.sum));
        LEVER_TEST_CHECK(same(b + a, c.sum));
        LEVER_TEST_CHECK(same(a - b, c.difference));
        natural x = a;
        x += x; // aliasing
        LEVER_TEST_CHECK(x == a + a);
        x -= x;
        LEVER_TEST_CHECK(x.is_zero());
    }
    for (auto const& c : vectors::product_cases) {
        natural const a = parse(c.a), b = parse(c.b);
        LEVER_TEST_CHECK(same(a * b, c.product));
        LEVER_TEST_CHECK(same(b * a, c.product));
        natural x = a;
        x *= x; // aliasing
        LEVER_TEST_CHECK(x == a * a);
    }
    for (auto const& c : vectors::ordering_cases) {
        natural const a = parse(c.a), b = parse(c.b);
        auto const order = a <=> b;
        LEVER_TEST_CHECK((order < 0) == (c.order < 0) && (order == 0) == (c.order == 0) && (order > 0) == (c.order > 0));
        LEVER_TEST_CHECK((a == b) == (c.order == 0));
    }
    for (auto const& c : vectors::division_cases) {
        natural const a = parse(c.a), b = parse(c.b);
        auto const [quotient, remainder] = divide(a, b);
        LEVER_TEST_CHECK(same(quotient, c.quotient));
        LEVER_TEST_CHECK(same(remainder, c.remainder));
        LEVER_TEST_CHECK(same(a / b, c.quotient) && same(a % b, c.remainder));
    }
    for (auto const& c : vectors::word_division_cases) {
        auto const [quotient, remainder] = divide(parse(c.a), c.b);
        LEVER_TEST_CHECK(same(quotient, c.quotient));
        LEVER_TEST_CHECK(remainder == c.remainder);
    }
    for (auto const& c : vectors::shift_cases) {
        natural const a = parse(c.a);
        LEVER_TEST_CHECK(same(a << c.n, c.left));
        LEVER_TEST_CHECK(same(a >> c.n, c.right));
        LEVER_TEST_CHECK(a.is_zero() || (a << c.n).bit_length() == a.bit_length() + c.n);
    }
    for (auto const& c : vectors::decimal_cases) {
        natural const a = parse(c.hexadecimal);
        LEVER_TEST_CHECK(lever::big_integers::to_decimal(a) == c.decimal);
        LEVER_TEST_CHECK(lever::big_integers::from_decimal(c.decimal) == a);
    }
    for (auto const& c : vectors::gcd_cases) {
        LEVER_TEST_CHECK(same(gcd(parse(c.a), parse(c.b)), c.gcd));
    }

    // Reading refuses what is not a number; leading zeros and upper case are read.
    LEVER_TEST_CHECK(!lever::big_integers::from_hex(""));
    LEVER_TEST_CHECK(!lever::big_integers::from_hex("0x1"));
    LEVER_TEST_CHECK(!lever::big_integers::from_hex("12g"));
    LEVER_TEST_CHECK(!lever::big_integers::from_decimal(""));
    LEVER_TEST_CHECK(!lever::big_integers::from_decimal("-1"));
    LEVER_TEST_CHECK(!lever::big_integers::from_decimal("1 000"));
    LEVER_TEST_CHECK(lever::big_integers::from_hex("00FFffFFffFFffFFff") == natural(~0ULL));
    LEVER_TEST_CHECK(lever::big_integers::from_decimal("000000000000000000000000000000000000042") == natural(42));
    return LEVER_TEST_RESULT();
}
