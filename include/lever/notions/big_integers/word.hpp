// Double-word arithmetic on 64-bit words: the primitives of the big integers, portable and usable
// in constant evaluation.
//
// Strategy (design/decisions.md, S5): where the compiler has a 128-bit integer (GCC, Clang:
// `__SIZEOF_INT128__`), it is used through `__uint128_t`, which -Wpedantic accepts, unlike
// `unsigned __int128`; with MSVC on x86-64, the intrinsics `_umul128` and `_udiv128`, at run time
// only since they are not constexpr (std::is_constant_evaluated); everywhere else, and in constant
// evaluation under MSVC, the portable versions on 32-bit halves, tested on every platform.
#pragma once

#include <lever/notions/core/contract.hpp>

#include <bit>
#include <cstdint>
#include <type_traits>

#if defined(__SIZEOF_INT128__) && !defined(_MSC_VER)
#    define LEVER_BIGINT_INT128 1
#elif defined(_MSC_VER) && defined(_M_X64) && !defined(__clang__)
#    include <intrin.h>
#    define LEVER_BIGINT_MSVC_X64 1
#endif

namespace lever::big_integers::detail {

using word = std::uint64_t;

// high · 2^64 + low.
struct double_word {
    word low;
    word high;

    friend constexpr bool operator==(double_word const&, double_word const&) = default;
};

struct word_division {
    word quotient;
    word remainder;

    friend constexpr bool operator==(word_division const&, word_division const&) = default;
};

// a + b + carry, with carry in {0, 1}; the carry out replaces carry.
constexpr word add_carry(word a, word b, word& carry) noexcept {
    word const partial = a + b;
    word const first = partial < a ? 1 : 0;
    word const result = partial + carry;
    carry = first + (result < partial ? 1 : 0);
    return result;
}

// a − b − borrow, with borrow in {0, 1}; the borrow out replaces borrow.
constexpr word subtract_borrow(word a, word b, word& borrow) noexcept {
    word const difference = a - b;
    word const first = a < b ? 1 : 0;
    word const result = difference - borrow;
    borrow = first + (difference < borrow ? 1 : 0);
    return result;
}

// a · b on 32-bit halves.
constexpr double_word multiply_portable(word a, word b) noexcept {
    word const mask = 0xffff'ffff;
    word const a0 = a & mask, a1 = a >> 32, b0 = b & mask, b1 = b >> 32;
    word const p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
    word const middle = (p00 >> 32) + (p01 & mask) + (p10 & mask); // < 3 · 2^32: no overflow
    return {(middle << 32) | (p00 & mask), p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32)};
}

// (n.high · 2^64 + n.low) / d, for n.high < d (the quotient fits in one word): normalized long
// division with 32-bit digits (Knuth, TAOCP vol. 2, §4.3.1, algorithm D; Warren, Hacker's Delight,
// 2nd ed., §9-4, divlu).
constexpr word_division divide_portable(double_word n, word d) {
    LEVER_PRE(n.high < d);
    word const base = word{1} << 32;
    int const s = std::countl_zero(d);
    d <<= s;
    word const vn1 = d >> 32, vn0 = d & (base - 1);
    word const un32 = s == 0 ? n.high : (n.high << s) | (n.low >> (64 - s));
    word const un10 = n.low << s;
    word const un1 = un10 >> 32, un0 = un10 & (base - 1);

    word q1 = un32 / vn1;
    word rhat = un32 - q1 * vn1;
    while (q1 >= base || q1 * vn0 > base * rhat + un1) {
        --q1;
        rhat += vn1;
        if (rhat >= base) {
            break;
        }
    }
    word const un21 = un32 * base + un1 - q1 * d; // exact modulo 2^64: the true value is < d
    word q0 = un21 / vn1;
    rhat = un21 - q0 * vn1;
    while (q0 >= base || q0 * vn0 > base * rhat + un0) {
        --q0;
        rhat += vn1;
        if (rhat >= base) {
            break;
        }
    }
    return {q1 * base + q0, (un21 * base + un0 - q0 * d) >> s};
}

// a · b.
constexpr double_word multiply(word a, word b) noexcept {
#if defined(LEVER_BIGINT_INT128)
    __uint128_t const p = static_cast<__uint128_t>(a) * b;
    return {static_cast<word>(p), static_cast<word>(p >> 64)};
#elif defined(LEVER_BIGINT_MSVC_X64)
    if (std::is_constant_evaluated()) {
        return multiply_portable(a, b);
    }
    word high = 0;
    word const low = _umul128(a, b, &high);
    return {low, high};
#else
    return multiply_portable(a, b);
#endif
}

// (n.high · 2^64 + n.low) / d, for n.high < d.
constexpr word_division divide(double_word n, word d) {
    LEVER_PRE(n.high < d);
#if defined(LEVER_BIGINT_INT128)
    __uint128_t const numerator = (static_cast<__uint128_t>(n.high) << 64) | n.low;
    return {static_cast<word>(numerator / d), static_cast<word>(numerator % d)};
#elif defined(LEVER_BIGINT_MSVC_X64)
    if (std::is_constant_evaluated()) {
        return divide_portable(n, d);
    }
    word remainder = 0;
    word const quotient = _udiv128(n.high, n.low, d, &remainder);
    return {quotient, remainder};
#else
    return divide_portable(n, d);
#endif
}

} // namespace lever::big_integers::detail
