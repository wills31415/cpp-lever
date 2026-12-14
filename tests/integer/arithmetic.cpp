// Every operation of lever::integer against the reference vectors of Python's int
// (tools/references/integer.py, charter §2.2): exact equality, bit for bit for floating point.
#include <lever/notions/big_integers/text.hpp>
#include <lever/integer>
#include <lever/notions/integer/text.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using lever::integer;
namespace vectors = lever::test::integer_vectors;

// A signed hexadecimal vector ("-1f").
integer parse(std::string_view text) {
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

// The order of a and b agrees with the sign `order` of a − b.
bool ordered(integer const& a, integer const& b, int order) {
    auto const c = a <=> b;
    return (c < 0) == (order < 0) && (c == 0) == (order == 0) && (c > 0) == (order > 0) && (a == b) == (order == 0);
}

// integer(x) is `back`, or throws lever::outside_domain when `back` is empty (x infinite).
template <class F>
bool reads_back(F x, std::string_view back) {
    try {
        integer const n(x);
        return !back.empty() && n == parse(back);
    } catch (lever::outside_domain const&) {
        return back.empty();
    }
}

} // namespace

int main() {
    for (auto const& c : vectors::additive_cases) {
        integer const a = parse(c.a), b = parse(c.b), sum = parse(c.sum), difference = parse(c.difference);
        LEVER_TEST_CHECK(a + b == sum && b + a == sum);
        LEVER_TEST_CHECK(a - b == difference && b - a == -difference);
        integer x = a;
        x += b;
        LEVER_TEST_CHECK(x == sum);
        x -= b;
        LEVER_TEST_CHECK(x == a);
        x += x; // aliasing
        LEVER_TEST_CHECK(x == a + a);
        x -= x;
        LEVER_TEST_CHECK(x.is_zero() && sign(x) == 0 && x == integer());
    }
    for (auto const& c : vectors::product_cases) {
        integer const a = parse(c.a), b = parse(c.b), product = parse(c.product);
        LEVER_TEST_CHECK(a * b == product && b * a == product);
        LEVER_TEST_CHECK((-a) * b == -product && (-a) * (-b) == product);
        integer x = a;
        x *= x; // aliasing
        LEVER_TEST_CHECK(x == a * a);
    }
    for (auto const& c : vectors::ordering_cases) {
        integer const a = parse(c.a), b = parse(c.b);
        LEVER_TEST_CHECK(ordered(a, b, c.order));
        LEVER_TEST_CHECK(ordered(b, a, -c.order));
        LEVER_TEST_CHECK(sign(a) == (a > 0 ? 1 : a < 0 ? -1 : 0));
    }
    for (auto const& c : vectors::euclidean_cases) {
        integer const a = parse(c.a), b = parse(c.b);
        LEVER_TEST_CHECK(div_euclid(a, b) == parse(c.quotient));
        LEVER_TEST_CHECK(rem_euclid(a, b) == parse(c.remainder));
    }
    for (auto const& c : vectors::gcd_cases) {
        LEVER_TEST_CHECK(gcd(parse(c.a), parse(c.b)) == parse(c.gcd));
        LEVER_TEST_CHECK(gcd(parse(c.b), parse(c.a)) == parse(c.gcd));
    }
    for (auto const& c : vectors::power_cases) {
        LEVER_TEST_CHECK(pow(parse(c.n), c.k) == parse(c.power));
    }
    for (auto const& c : vectors::floating_cases) {
        integer const n = parse(c.n);
        auto const x = static_cast<double>(n);
        auto const y = static_cast<float>(n);
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(x) == c.binary64);
        LEVER_TEST_CHECK(std::bit_cast<std::uint32_t>(y) == c.binary32);
        LEVER_TEST_CHECK(reads_back(x, c.back64));
        LEVER_TEST_CHECK(reads_back(y, c.back32));
        LEVER_TEST_CHECK(reads_back(static_cast<long double>(x), c.back64)); // exact, whatever its format
    }
    for (auto const& c : vectors::decimal_cases) {
        integer const n = parse(c.hexadecimal);
        LEVER_TEST_CHECK(lever::to_decimal(n) == c.decimal);
        LEVER_TEST_CHECK(lever::from_decimal(c.decimal) == n);
        LEVER_TEST_CHECK(abs(n) == (sign(n) < 0 ? -n : n));
        LEVER_TEST_CHECK(abs(n).magnitude() == n.magnitude() && n.bit_length() == n.magnitude().bit_length());
    }
    return LEVER_TEST_RESULT();
}
