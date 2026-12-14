// Decimal text of lever::integer: what reading accepts and refuses (the round trip over the
// reference vectors is in arithmetic.cpp).
#include <lever/notions/integer/text.hpp>

#include "../support/check.hpp"

#include <string>

namespace {

using lever::from_decimal;
using lever::integer;

} // namespace

int main() {
    LEVER_TEST_CHECK(from_decimal("0") == 0 && from_decimal("-0") == 0 && from_decimal("+0") == 0);
    LEVER_TEST_CHECK(from_decimal("-000000000000000000000000000042") == -42);
    LEVER_TEST_CHECK(from_decimal("-9223372036854775808") == integer(-9223372036854775807LL - 1));
    LEVER_TEST_CHECK(lever::to_decimal(-pow(integer(10), 40)) == "-1" + std::string(40, '0'));
    LEVER_TEST_CHECK(lever::to_decimal(-integer(0)) == "0");

    // Nothing but an optional sign and digits.
    for (char const* refused : {"", "+", "-", "+-1", "--1", " 1", "1 ", "1_000", "0x10", "1e3", "١"}) {
        LEVER_TEST_CHECK(!from_decimal(refused));
    }
    return LEVER_TEST_RESULT();
}
