// lever::real, + − × ÷ √ and integer powers: the read in binary64 and binary32 is the correct
// rounding of the exact value of the whole expression, against tools/references/real.py (Python's
// Fraction and an integer square root, rank 1), ties and overflow included; then the comparisons of
// exact values (decided), exact graphs (their equalities decided), the mixing with exact numbers,
// signed zeros, the domains (lever::outside_domain) and the regular copies.
#include <lever/rational.hpp>
#include <lever/real.hpp>

#include "../support/check.hpp"
#include "check.hpp"
#include "vectors.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <utility>

namespace {

using lever::integer;
using lever::rational;
using lever::real;
using lever::test::as_double;
using lever::test::bits_of;
using lever::test::read32;
using lever::test::read64;
using lever::test::throws;
using namespace lever::literals;

void vectors() {
    int failures = 0;
    for (auto const& c : lever::test::real_vectors::arithmetic) {
        double const x = as_double(c.x);
        double const y = as_double(c.y);
        real const u(x);
        real const v(y);
        real const results[] = {u + v, u - v, u * v, u / v, sqrt(abs(u)), (u + v) / 3 - u * v / 7};
        for (int i = 0; i < 6; ++i) {
            bool const ok = read64(results[i]) == c.binary64[i] && read32(results[i]) == c.binary32[i];
            if (!ok && ++failures <= 10) {
                std::fprintf(stderr, "operation %d of (%a, %a): %a, expected %a\n", i, x, y,
                             as_double(read64(results[i])), as_double(c.binary64[i]));
            }
        }
        // Comparisons of exact values: decided, as those of the doubles.
        LEVER_TEST_CHECK((u < v).is_true() == (x < y) && (u < v).is_false() == !(x < y));
        LEVER_TEST_CHECK((u == v).is_true() == (x == y) && (u == v).is_false() == !(x == y));
        LEVER_TEST_CHECK((u >= v).is_true() == !(x < y) && (u != v).is_true() == !(x == y));
        // Sums, differences and products of exact values are exact balls: their identities are decided.
        LEVER_TEST_CHECK(((u + v) - v == u).is_true() && (u * v == v * u).is_true());
    }
    LEVER_TEST_CHECK(failures == 0);
}

void exactness() {
    real const two = 2;
    // Exact square roots, quotients and powers give exact balls: decided equalities.
    LEVER_TEST_CHECK((sqrt(real(4)) == 2).is_true() && (sqrt(1/4_q) == 1/2_q).is_true());
    LEVER_TEST_CHECK((real(3) / 4 == 3/4_q).is_true() && (pow(real(3), 5) == 243).is_true());
    LEVER_TEST_CHECK((pow(two, -2) == 1/4_q).is_true() && (pow(real(-3), 3) == -27).is_true());
    LEVER_TEST_CHECK((pow(two, 0) == 1).is_true() && (pow(real(0), 0) == 1).is_true());
    LEVER_TEST_CHECK(lever::test::exact_at(sqrt(real(9)) * 2 - 6, 0));
    // A quotient that is not dyadic is rounded at each level: its read is decided, its equality not.
    real const third = rational(1, 3);
    LEVER_TEST_CHECK(static_cast<double>(third * 3) == 1.0 && (third * 3 == 1).is_undecided());
    LEVER_TEST_CHECK(static_cast<double>(third) == 1.0 / 3.0); // IEEE division: correctly rounded
    // Large integers: exact quotients, overflow to ±∞ (IEEE 754), the least subnormals.
    real const big = pow(integer(10), 400);
    LEVER_TEST_CHECK((big / pow(integer(10), 399) == 10).is_true());
    LEVER_TEST_CHECK(static_cast<double>(big) == std::numeric_limits<double>::infinity());
    LEVER_TEST_CHECK(static_cast<double>(-big) == -std::numeric_limits<double>::infinity());
    LEVER_TEST_CHECK(static_cast<float>(real(1e39)) == std::numeric_limits<float>::infinity());
    real const least = real(0x1p-1074);
    LEVER_TEST_CHECK(static_cast<double>(least * 3 / 2) == 0x1p-1073);   // a tie: to even
    LEVER_TEST_CHECK(bits_of(static_cast<double>(least / 2)) == 0);      // a tie between 0 and 2^-1074
    LEVER_TEST_CHECK(bits_of(static_cast<double>(-least / 2)) == bits_of(-0.0)); // certainly negative: −0
    // A value exactly zero reads +0; a value that straddles 0 below the least subnormal reads +0.
    LEVER_TEST_CHECK(bits_of(static_cast<double>(two - 2)) == 0 && bits_of(static_cast<double>(-(two - 2))) == 0);
    LEVER_TEST_CHECK(bits_of(static_cast<double>(sqrt(two) * sqrt(two) - 2)) == 0);
    // Integer powers of any sign of x: by squaring; a negative power of 0 has no value.
    LEVER_TEST_CHECK(static_cast<double>(pow(sqrt(two), 4)) == 4.0 && static_cast<double>(pow(-sqrt(two), 3)) < 0);
    LEVER_TEST_CHECK(static_cast<double>(pow(real(1/10_q), 300)) == 1e-300);
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(pow(real(0), -1)); }));
    // Beyond the scale of the balls (exponents of 2^60 bits and more): undecidable, never a wrong value.
    LEVER_TEST_CHECK(throws<lever::undecidable>(
        [] { return static_cast<double>(pow(real(2), std::numeric_limits<std::int64_t>::min())); }));
    LEVER_TEST_CHECK(
        throws<lever::undecidable>([] { return static_cast<double>(pow(real(3), std::uint64_t{1} << 62)); }));
    real square = 3;
    for (int i = 0; i < 70; ++i) {
        square = square * square; // 3^(2^70)
    }
    LEVER_TEST_CHECK(throws<lever::undecidable>([&] { return static_cast<double>(square); }));
}

void mixing() {
    real const x = sqrt(real(2));
    // Machine integers, integer, rational and ratio convert exactly, on either side.
    LEVER_TEST_CHECK((x > 141/100_q).is_true() && (142/100_q > x).is_true() && (x * 2 + integer(1) > 3).is_true());
    LEVER_TEST_CHECK((1 + x - 1 == x).is_undecided() && (rational(7, 5) < x).is_true() && (x < 2).is_true());
    LEVER_TEST_CHECK(static_cast<double>(real((1/10_q))) == 0.1 && static_cast<double>(real(0.1)) == 0.1);
    LEVER_TEST_CHECK((real(0.1) == (1/10_q)).is_false()); // the double 0.1 is not 1/10
    // Compound assignment and the unary operators.
    real y = 1;
    y += x;
    y -= 1;
    y *= x;
    y /= 2;
    LEVER_TEST_CHECK(static_cast<double>(y) == 1.0 && static_cast<double>(-y) == -1.0 && (+y == y).is_undecided());
    // A floating-point value is not a real number when it is not finite.
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return real(std::numeric_limits<double>::infinity()); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return real(std::numeric_limits<float>::quiet_NaN()); }));
    LEVER_TEST_CHECK(static_cast<double>(real(-0.0)) == 0.0 && bits_of(static_cast<double>(real(-0.0))) == 0);
}

void domains() {
    real const two = 2;
    real const zero = two - 2; // exactly 0
    // Certainly outside the domain: lever::outside_domain when read (and in a comparison).
    LEVER_TEST_CHECK(throws<lever::outside_domain>([&] { return static_cast<double>(1 / zero); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([&] { return static_cast<double>(sqrt(-two)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([&] { return (sqrt(-two) < 1); }));
    // The square root of an exact 0 is 0; of a ball [0, h], [0, √h].
    LEVER_TEST_CHECK((sqrt(zero) == 0).is_true());
}

void regular_copies() {
    real a = sqrt(real(3));
    real b = a;                 // shares the node
    real c = std::move(a);      // a is now 0
    LEVER_TEST_CHECK((a == 0).is_true() && static_cast<double>(b) == static_cast<double>(c));
    a = c;
    real const& alias = a;
    a = alias;                  // self-assignment
    c = real();
    LEVER_TEST_CHECK((c == 0).is_true() && static_cast<double>(a) == static_cast<double>(b));
    std::swap(a, c);
    LEVER_TEST_CHECK((a == 0).is_true() && static_cast<double>(c) == static_cast<double>(b));
    // A long chain is destroyed without recursion.
    real sum = 0;
    for (int i = 0; i < 200000; ++i) {
        sum = sum + 1;
    }
    sum = real();
}

} // namespace

int main() {
    vectors();
    exactness();
    mixing();
    domains();
    regular_copies();
    return LEVER_TEST_RESULT();
}
