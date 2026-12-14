// lever::is_prime: whether a number below 2^64 is prime, decided exactly, at compile time as well as at
// run time (design/decisions.md S43).
//
//     static_assert(lever::is_prime(18446744073709551557u));   // 2^64 − 59, the largest below 2^64
//     static_assert(!lever::is_prime(3825123056546413051u));   // a strong pseudoprime to bases 2 to 23
//
// The Miller–Rabin test with the twelve prime bases 2 to 37 is a proof below 3.3 · 10^24, hence for
// every 64-bit number: no composite number below that bound is a strong pseudoprime to all twelve
// (J. Sorenson, J. Webster, "Strong pseudoprimes to twelve prime bases", Math. Comp. 86 (2017),
// 985–1003). Wide contract; cost: at most 12 modular exponentiations, O(12 · 64) products of words.
#pragma once

#include <lever/notions/big_integers/word.hpp>

#include <cstdint>

namespace lever {

namespace detail {
namespace bigint = big_integers;

// a · b mod n, for a, b < n: in one word when the product fits (n ≤ 2^32), on a double word
// otherwise (the quotient fits in a word: a · b < n² < n · 2^64).
constexpr std::uint64_t multiply_mod(std::uint64_t a, std::uint64_t b, std::uint64_t n) {
    if (n <= (std::uint64_t{1} << 32)) {
        return a * b % n;
    }
    return bigint::detail::divide(bigint::detail::multiply(a, b), n).remainder;
}

// a + b mod n, for a, b < n (the sum may wrap around 2^64 when n > 2^63).
constexpr std::uint64_t add_mod(std::uint64_t a, std::uint64_t b, std::uint64_t n) noexcept {
    std::uint64_t const s = a + b;
    return s < a || s >= n ? s - n : s;
}

// a − b mod n, for a, b < n.
constexpr std::uint64_t subtract_mod(std::uint64_t a, std::uint64_t b, std::uint64_t n) noexcept {
    return a >= b ? a - b : a - b + n; // wraps back into [0, n)
}

// a^e mod n, for a < n (0^0 = 1, reduced: 0 when n = 1).
constexpr std::uint64_t power_mod(std::uint64_t a, std::uint64_t e, std::uint64_t n) {
    std::uint64_t result = 1 % n;
    for (; e != 0; e >>= 1) {
        if ((e & 1) != 0) {
            result = multiply_mod(result, a, n);
        }
        if (e > 1) {
            a = multiply_mod(a, a, n);
        }
    }
    return result;
}

// n odd, n > 37: n is a strong probable prime to base a (n − 1 = d · 2^s, d odd: a^d ≡ 1, or
// a^(d · 2^r) ≡ −1 for some r < s).
constexpr bool strong_probable_prime(std::uint64_t n, std::uint64_t a, std::uint64_t d, int s) {
    std::uint64_t x = power_mod(a % n, d, n);
    if (x == 1 || x == n - 1) {
        return true;
    }
    for (int r = 1; r < s; ++r) {
        x = multiply_mod(x, x, n);
        if (x == n - 1) {
            return true;
        }
    }
    return false;
}

inline constexpr std::uint64_t small_primes[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};

} // namespace detail

// Whether n is prime (0 and 1 are not).
constexpr bool is_prime(std::uint64_t n) {
    for (std::uint64_t const p : detail::small_primes) {
        if (n % p == 0) {
            return n == p;
        }
    }
    if (n < 41) {
        return n > 1; // 0, 1, or a number below 41 with no prime factor up to 37: prime
    }
    std::uint64_t d = n - 1;
    int s = 0;
    for (; (d & 1) == 0; d >>= 1) {
        ++s;
    }
    for (std::uint64_t const a : detail::small_primes) {
        if (!detail::strong_probable_prime(n, a, d, s)) {
            return false;
        }
    }
    return true;
}

} // namespace lever
