// Decimal text of lever::rational: what reading accepts and refuses (the round trip over the
// reference vectors is in arithmetic.cpp).
#include <lever/notions/rational/text.hpp>

#include "../support/check.hpp"

#include <string>

namespace {

using lever::from_decimal;
using lever::integer;
using lever::rational;

} // namespace

int main() {
    LEVER_TEST_CHECK(from_decimal<rational>("0") == 0 && from_decimal<rational>("-0/7") == 0);
    LEVER_TEST_CHECK(from_decimal<rational>("-0042/0014") == -3 && from_decimal<rational>("+2/4") == rational(1, 2));
    LEVER_TEST_CHECK(from_decimal<rational>("1/18446744073709551616") == rational(1, pow(integer(2), 64)));
    LEVER_TEST_CHECK(lever::to_decimal(rational(-1, pow(integer(10), 40))) == "-1/1" + std::string(40, '0'));
    LEVER_TEST_CHECK(lever::to_decimal(-rational(0)) == "0" && lever::to_decimal(rational(10, -4)) == "-5/2");
    // Without a template argument, from_decimal still reads an integer.
    LEVER_TEST_CHECK(from_decimal("12") == integer(12) && !from_decimal("1/2"));

    // Nothing but an integer, then optionally a slash and a non-zero denominator of digits.
    for (char const* refused : {"", "/", "1/", "/2", "1/0", "1/00", "1/-2", "1/+2", "1//2", "1/2/3", " 1/2", "1 /2",
                                "1/ 2", "1/2 ", "0.5", "1e3", "--1/2"}) {
        LEVER_TEST_CHECK(!from_decimal<rational>(refused));
    }
    return LEVER_TEST_RESULT();
}
