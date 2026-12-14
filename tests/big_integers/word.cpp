// The double-word primitives against the reference vectors (tools/references/bigint.py), in
// constant evaluation and at run time: the selected implementation (128-bit integer, MSVC
// intrinsics or portable) and the portable one, so that the fallback is tested on every platform.
#include <lever/notions/big_integers/word.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

namespace {

namespace detail = lever::big_integers::detail;
namespace vectors = lever::test::bigint_vectors;

constexpr bool products_hold() {
    for (auto const& c : vectors::word_product_cases) {
        detail::double_word const expected{c.low, c.high};
        if (detail::multiply(c.a, c.b) != expected || detail::multiply_portable(c.a, c.b) != expected) {
            return false;
        }
    }
    return true;
}

constexpr bool quotients_hold() {
    for (auto const& c : vectors::word_quotient_cases) {
        detail::word_division const expected{c.quotient, c.remainder};
        if (detail::divide({c.low, c.high}, c.d) != expected ||
            detail::divide_portable({c.low, c.high}, c.d) != expected) {
            return false;
        }
    }
    return true;
}

constexpr bool carries_hold() {
    detail::word const all = ~detail::word{0};
    detail::word carry = 1, borrow = 1;
    bool ok = detail::add_carry(all, 0, carry) == 0 && carry == 1;
    ok = ok && detail::add_carry(all, all, carry) == all && carry == 1;
    ok = ok && detail::subtract_borrow(0, 0, borrow) == all && borrow == 1;
    ok = ok && detail::subtract_borrow(0, all, borrow) == 0 && borrow == 1;
    borrow = 0;
    ok = ok && detail::subtract_borrow(5, 5, borrow) == 0 && borrow == 0;
    return ok;
}

static_assert(products_hold());
static_assert(quotients_hold());
static_assert(carries_hold());

} // namespace

int main() {
    // The same at run time: another code path under MSVC (intrinsics).
    for (auto const& c : vectors::word_product_cases) {
        detail::double_word const expected{c.low, c.high};
        LEVER_TEST_CHECK(detail::multiply(c.a, c.b) == expected);
        LEVER_TEST_CHECK(detail::multiply_portable(c.a, c.b) == expected);
    }
    for (auto const& c : vectors::word_quotient_cases) {
        detail::word_division const expected{c.quotient, c.remainder};
        LEVER_TEST_CHECK(detail::divide({c.low, c.high}, c.d) == expected);
        LEVER_TEST_CHECK(detail::divide_portable({c.low, c.high}, c.d) == expected);
    }
    LEVER_TEST_CHECK(carries_hold());
    return LEVER_TEST_RESULT();
}
