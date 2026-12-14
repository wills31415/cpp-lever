// Every operation of lever::rational against the reference vectors of Python's fractions.Fraction
// (tools/references/rational.py, charter §2.2): exact equality, bit for bit for floating point.
#include <lever/notions/big_integers/text.hpp>
#include <lever/rational>
#include <lever/notions/rational/text.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using lever::integer;
using lever::rational;
namespace vectors = lever::test::rational_vectors;

// A signed hexadecimal integer ("-1f").
integer parse_integer(std::string_view text) {
    bool const negative = !text.empty() && text.front() == '-';
    if (negative) {
        text.remove_prefix(1);
    }
    auto const magnitude = lever::big_integers::from_hex(text);
    if (!magnitude) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(text.size()), text.data());
        ++lever::test::failures;
        return integer();
    }
    integer const n(*magnitude);
    return negative ? -n : n;
}

// A signed hexadecimal rational in lowest terms ("-1f/3"); its members are checked to be exactly
// the vector's, so that normalization is tested too.
rational parse(std::string_view text) {
    std::size_t const slash = text.find('/');
    integer const p = parse_integer(text.substr(0, slash));
    integer const q = parse_integer(text.substr(slash + 1));
    rational const result(p, q);
    LEVER_TEST_CHECK(result.numerator() == p && result.denominator() == q);
    return result;
}

// The order of a and b agrees with the sign `order` of a − b.
bool ordered(rational const& a, rational const& b, int order) {
    auto const c = a <=> b;
    return (c < 0) == (order < 0) && (c == 0) == (order == 0) && (c > 0) == (order > 0) && (a == b) == (order == 0) &&
           (a < b) == (order < 0) && (a >= b) == (order >= 0);
}

// a / b throws lever::outside_domain exactly when b = 0.
bool divides_to(rational const& a, rational const& b, std::string_view quotient) {
    try {
        rational const q = a / b;
        return !quotient.empty() && q == parse(quotient);
    } catch (lever::outside_domain const&) {
        return quotient.empty();
    }
}

} // namespace

int main() {
    for (auto const& c : vectors::field_cases) {
        rational const a = parse(c.a), b = parse(c.b), sum = parse(c.sum), difference = parse(c.difference),
                       product = parse(c.product);
        LEVER_TEST_CHECK(a + b == sum && b + a == sum);
        LEVER_TEST_CHECK(a - b == difference && b - a == -difference);
        LEVER_TEST_CHECK(a * b == product && b * a == product && (-a) * b == -product);
        LEVER_TEST_CHECK(divides_to(a, b, c.quotient));
        rational x = a;
        x += b;
        LEVER_TEST_CHECK(x == sum);
        x -= b;
        LEVER_TEST_CHECK(x == a);
        x *= b;
        LEVER_TEST_CHECK(x == product);
        if (!b.is_zero()) {
            x /= b;
            LEVER_TEST_CHECK(x == a);
        }
        x = a;
        x += x; // aliasing
        LEVER_TEST_CHECK(x == a + a);
        x *= x;
        LEVER_TEST_CHECK(x == (a + a) * (a + a));
        x -= x;
        LEVER_TEST_CHECK(x.is_zero() && sign(x) == 0 && x == rational() && x.denominator() == 1);
    }
    for (auto const& c : vectors::ordering_cases) {
        rational const a = parse(c.a), b = parse(c.b);
        LEVER_TEST_CHECK(ordered(a, b, c.order));
        LEVER_TEST_CHECK(ordered(b, a, -c.order));
        LEVER_TEST_CHECK(sign(a) == (a > 0 ? 1 : a < 0 ? -1 : 0));
    }
    for (auto const& c : vectors::rounding_cases) {
        rational const x = parse(c.x);
        LEVER_TEST_CHECK(floor(x) == parse_integer(c.floor));
        LEVER_TEST_CHECK(ceil(x) == parse_integer(c.ceil));
        LEVER_TEST_CHECK(trunc(x) == parse_integer(c.trunc));
        LEVER_TEST_CHECK(abs(x) == (sign(x) < 0 ? -x : x));
    }
    for (auto const& c : vectors::floating_cases) {
        rational const x = parse(c.x);
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(static_cast<double>(x)) == c.binary64);
        LEVER_TEST_CHECK(std::bit_cast<std::uint32_t>(static_cast<float>(x)) == c.binary32);
    }
    for (auto const& c : vectors::from_floating_cases) {
        auto const y = std::bit_cast<double>(c.binary64);
        rational const x(y);
        LEVER_TEST_CHECK(x == parse(c.x));
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(static_cast<double>(x)) == (x.is_zero() ? 0 : c.binary64));
        LEVER_TEST_CHECK(rational(static_cast<long double>(y)) == x); // exact, whatever its format
    }
    for (auto const& c : vectors::power_cases) {
        LEVER_TEST_CHECK(pow(parse(c.x), c.k) == parse(c.power));
    }
    for (auto const& c : vectors::decimal_cases) {
        rational const x = parse(c.hexadecimal);
        LEVER_TEST_CHECK(lever::to_decimal(x) == c.decimal);
        LEVER_TEST_CHECK(lever::from_decimal<rational>(c.decimal) == x);
    }
    return LEVER_TEST_RESULT();
}
