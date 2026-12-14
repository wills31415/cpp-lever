// lever::big_integers::natural: the natural numbers without bound, as 64-bit words, least significant
// first, with no leading zero word (zero has no word). Substrate (charter §5.1): public but
// without the guarantees of the number types, which are built on it. Everything is constexpr.
//
// Contracts: subtraction requires a ≥ b, division a non-zero divisor (narrow contracts, checked
// by LEVER_PRE according to the build, charter §4.4); every other operation has a wide contract.
// Costs, for operands of m and n words: addition, subtraction and comparison O(m + n),
// multiplication and division O(m · n) (schoolbook; Knuth's algorithm D), shifts O(m + n / 64).
#pragma once

#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/big_integers/word_array.hpp>
#include <lever/notions/core/contract.hpp>

#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace lever::big_integers {

class natural {
public:
    using word = std::uint64_t;

    // Zero.
    constexpr natural() noexcept = default;

    constexpr explicit natural(word value) {
        if (value != 0) {
            words_.push_back(value);
        }
    }

    // The natural number whose digits in base 2^64 are `words`, least significant first; leading
    // zero words are allowed and removed.
    static constexpr natural from_words(word_array words) {
        natural result;
        result.words_ = static_cast<word_array&&>(words);
        result.trim();
        return result;
    }

    // The digits in base 2^64, least significant first, without leading zero (empty for zero).
    // An array of the library rather than a span or a vector: <span> and <algorithm> added half to
    // the cost of the domain (S5), <vector> half of rational's (S27).
    constexpr word_array const& words() const noexcept { return words_; }

    constexpr bool is_zero() const noexcept { return words_.empty(); }

    // Number of bits: the least k with n < 2^k (0 for zero).
    constexpr std::size_t bit_length() const noexcept {
        if (words_.empty()) {
            return 0;
        }
        return 64 * (words_.size() - 1) + static_cast<std::size_t>(std::bit_width(words_.back()));
    }

    // Bit of weight 2^i.
    constexpr bool bit(std::size_t i) const noexcept {
        std::size_t const index = i / 64;
        return index < words_.size() && ((words_[index] >> (i % 64)) & 1) != 0;
    }

    // Exponent of the largest power of two dividing a non-zero natural number.
    constexpr std::size_t trailing_zeros() const {
        LEVER_PRE(!is_zero());
        std::size_t index = 0;
        while (words_[index] == 0) {
            ++index;
        }
        return 64 * index + static_cast<std::size_t>(std::countr_zero(words_[index]));
    }

    constexpr natural& operator+=(natural const& b) {
        std::size_t const n = b.words_.size();
        if (words_.size() < n) {
            words_.resize(n, 0); // also when b is *this: then the size does not change
        }
        word carry = 0;
        std::size_t i = 0;
        for (; i < n; ++i) {
            words_[i] = detail::add_carry(words_[i], b.words_[i], carry);
        }
        for (; carry != 0 && i < words_.size(); ++i) {
            words_[i] = detail::add_carry(words_[i], 0, carry);
        }
        if (carry != 0) {
            words_.push_back(carry);
        }
        return *this;
    }

    // Narrow contract: b ≤ *this.
    constexpr natural& operator-=(natural const& b) {
        LEVER_PRE(b <= *this);
        word borrow = 0;
        std::size_t i = 0;
        for (; i < b.words_.size(); ++i) {
            words_[i] = detail::subtract_borrow(words_[i], b.words_[i], borrow);
        }
        for (; borrow != 0 && i < words_.size(); ++i) {
            words_[i] = detail::subtract_borrow(words_[i], 0, borrow);
        }
        trim();
        return *this;
    }

    constexpr natural& operator*=(natural const& b) {
        *this = *this * b;
        return *this;
    }

    // GCC turns the loops of the shifts into memmove and, at -O2, loses that the array holds at least
    // one word (it is not zero): a false -Wstringop-overflow, silenced here only (as reduce.hpp does for
    // -Warray-bounds).
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wstringop-overflow"
#endif
    constexpr natural& operator<<=(std::size_t n) {
        if (is_zero() || n == 0) {
            return *this;
        }
        std::size_t const whole = n / 64;
        auto const shift = static_cast<unsigned>(n % 64);
        std::size_t const size = words_.size();
        words_.resize(size + whole + (shift != 0 ? 1 : 0), 0);
        if (shift == 0) {
            for (std::size_t i = size; i-- > 0;) {
                words_[i + whole] = words_[i];
            }
        } else {
            words_[size + whole] = words_[size - 1] >> (64 - shift);
            for (std::size_t i = size; i-- > 1;) {
                words_[i + whole] = (words_[i] << shift) | (words_[i - 1] >> (64 - shift));
            }
            words_[whole] = words_[0] << shift;
        }
        for (std::size_t i = 0; i < whole; ++i) {
            words_[i] = 0;
        }
        trim();
        return *this;
    }

    constexpr natural& operator>>=(std::size_t n) {
        std::size_t const whole = n / 64;
        std::size_t const size = words_.size();
        if (whole >= size) {
            words_.clear();
            return *this;
        }
        auto const shift = static_cast<unsigned>(n % 64);
        for (std::size_t i = 0; i + whole < size; ++i) {
            word value = words_[i + whole] >> shift;
            if (shift != 0 && i + whole + 1 < size) {
                value |= words_[i + whole + 1] << (64 - shift);
            }
            words_[i] = value;
        }
        words_.resize(size - whole);
        trim();
        return *this;
    }
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic pop
#endif

    friend constexpr natural operator+(natural a, natural const& b) {
        a += b;
        return a;
    }

    // Narrow contract: b ≤ a.
    friend constexpr natural operator-(natural a, natural const& b) {
        a -= b;
        return a;
    }

    friend constexpr natural operator*(natural const& a, natural const& b) {
        natural result;
        if (a.is_zero() || b.is_zero()) {
            return result;
        }
        std::size_t const m = a.words_.size(), n = b.words_.size();
        result.words_.assign(m + n, 0);
        for (std::size_t i = 0; i < m; ++i) {
            word carry = 0;
            for (std::size_t j = 0; j < n; ++j) {
                // a_i · b_j + r + carry < 2^128: never overflows.
                auto const p = detail::multiply(a.words_[i], b.words_[j]);
                word high = p.high, add = 0;
                word const low = detail::add_carry(p.low, result.words_[i + j], add);
                high += add;
                add = 0;
                result.words_[i + j] = detail::add_carry(low, carry, add);
                carry = high + add;
            }
            result.words_[i + n] = carry;
        }
        result.trim();
        return result;
    }

    friend constexpr natural operator<<(natural a, std::size_t n) {
        a <<= n;
        return a;
    }
    friend constexpr natural operator>>(natural a, std::size_t n) {
        a >>= n;
        return a;
    }

    friend constexpr std::strong_ordering operator<=>(natural const& a, natural const& b) noexcept {
        if (a.words_.size() != b.words_.size()) {
            return a.words_.size() <=> b.words_.size();
        }
        for (std::size_t i = a.words_.size(); i-- > 0;) {
            if (a.words_[i] != b.words_[i]) {
                return a.words_[i] <=> b.words_[i];
            }
        }
        return std::strong_ordering::equal;
    }

    friend constexpr bool operator==(natural const&, natural const&) = default;

private:
    constexpr void trim() noexcept {
        while (!words_.empty() && words_.back() == 0) {
            words_.pop_back();
        }
    }

    word_array words_;
};

// Euclidean division: a = quotient · b + remainder, remainder < b.
struct division {
    natural quotient;
    natural remainder;

    friend constexpr bool operator==(division const&, division const&) = default;
};

// Division by one word: a = quotient · b + remainder, remainder < b.
struct word_division {
    natural quotient;
    natural::word remainder;

    friend constexpr bool operator==(word_division const&, word_division const&) = default;
};

namespace detail {

// Divides the digits (least significant first) by d ≠ 0 in place; returns the remainder.
constexpr word divide_in_place(word_array& digits, word d) {
    word remainder = 0;
    for (std::size_t i = digits.size(); i-- > 0;) {
        auto const step = divide({digits[i], remainder}, d); // remainder < d
        digits[i] = step.quotient;
        remainder = step.remainder;
    }
    return remainder;
}

// digits · m + a in place (least significant first).
constexpr void multiply_add_in_place(word_array& digits, word m, word a) {
    word carry = a;
    for (auto& digit : digits) {
        auto const p = multiply(digit, m);
        word add = 0;
        digit = add_carry(p.low, carry, add);
        carry = p.high + add; // p ≤ (2^64 − 1)^2 leaves room for the carry
    }
    if (carry != 0) {
        digits.push_back(carry);
    }
}

} // namespace detail

// Narrow contract: b ≠ 0.
constexpr word_division divide(natural const& a, natural::word b) {
    LEVER_PRE(b != 0);
    word_array digits = a.words();
    natural::word const remainder = detail::divide_in_place(digits, b);
    return {natural::from_words(std::move(digits)), remainder};
}

// Narrow contract: b ≠ 0. Knuth, TAOCP vol. 2, §4.3.1, algorithm D, with 64-bit digits.
constexpr division divide(natural const& a, natural const& b) {
    LEVER_PRE(!b.is_zero());
    using word = natural::word;
    if (a < b) {
        return {natural(), a};
    }
    auto const& aw = a.words();
    auto const& bw = b.words();
    std::size_t const n = bw.size();
    if (n == 1) {
        auto result = divide(a, bw[0]);
        return {std::move(result.quotient), natural(result.remainder)};
    }
    std::size_t const m = aw.size() - n;

    // D1. Normalization: the leading digit of the divisor gets its most significant bit set.
    auto const s = static_cast<unsigned>(std::countl_zero(bw[n - 1]));
    word_array v(n), u(m + n + 1);
    for (std::size_t i = n; i-- > 0;) {
        v[i] = (bw[i] << s) | (s != 0 && i > 0 ? bw[i - 1] >> (64 - s) : 0);
    }
    u[m + n] = s != 0 ? aw[m + n - 1] >> (64 - s) : 0;
    for (std::size_t i = m + n; i-- > 0;) {
        u[i] = (aw[i] << s) | (s != 0 && i > 0 ? aw[i - 1] >> (64 - s) : 0);
    }

    word_array q(m + 1);
    word const top = v[n - 1], next = v[n - 2];
    for (std::size_t j = m + 1; j-- > 0;) {
        // D3. Estimate q̂ = ⌊(u[j+n] · 2^64 + u[j+n−1]) / v[n−1]⌋, capped at 2^64 − 1; the
        // invariant u[j+n] ≤ v[n−1] makes the cap the case u[j+n] = v[n−1].
        word qhat = 0, rhat = 0;
        bool rhat_overflow = false; // r̂ ≥ 2^64: the test below cannot hold
        if (u[j + n] >= top) {
            qhat = ~word{0};
            rhat = u[j + n - 1] + top; // = numerator − q̂ · v[n−1]
            rhat_overflow = rhat < top;
        } else {
            auto const step = detail::divide({u[j + n - 1], u[j + n]}, top);
            qhat = step.quotient;
            rhat = step.remainder;
        }
        // While q̂ · v[n−2] > r̂ · 2^64 + u[j+n−2], q̂ is too large (at most two corrections).
        while (!rhat_overflow) {
            auto const p = detail::multiply(qhat, next);
            if (p.high < rhat || (p.high == rhat && p.low <= u[j + n - 2])) {
                break;
            }
            --qhat;
            rhat += top;
            rhat_overflow = rhat < top;
        }

        // D4. u[j .. j+n] −= q̂ · v.
        word borrow = 0, carry = 0;
        for (std::size_t i = 0; i < n; ++i) {
            auto const p = detail::multiply(qhat, v[i]);
            word add = 0;
            word const low = detail::add_carry(p.low, carry, add);
            carry = p.high + add;
            u[i + j] = detail::subtract_borrow(u[i + j], low, borrow);
        }
        u[j + n] = detail::subtract_borrow(u[j + n], carry, borrow);

        // D6. Negative: q̂ was one too large; add v back (the carry out cancels the borrow).
        if (borrow != 0) {
            --qhat;
            word add = 0;
            for (std::size_t i = 0; i < n; ++i) {
                u[i + j] = detail::add_carry(u[i + j], v[i], add);
            }
            u[j + n] += add;
        }
        q[j] = qhat;
    }

    // D8. Unnormalize the remainder.
    word_array r(n);
    for (std::size_t i = 0; i < n; ++i) {
        r[i] = (u[i] >> s) | (s != 0 ? u[i + 1] << (64 - s) : 0);
    }
    return {natural::from_words(std::move(q)), natural::from_words(std::move(r))};
}

// Narrow contract: b ≠ 0.
constexpr natural operator/(natural const& a, natural const& b) { return divide(a, b).quotient; }
constexpr natural operator%(natural const& a, natural const& b) { return divide(a, b).remainder; }

// Greatest common divisor (gcd(0, 0) = 0): binary algorithm (Stein), in place.
constexpr natural gcd(natural a, natural b) {
    if (a.is_zero()) {
        return b;
    }
    if (b.is_zero()) {
        return a;
    }
    std::size_t const za = a.trailing_zeros(), zb = b.trailing_zeros();
    a >>= za;
    b >>= zb;
    for (;;) { // a and b odd
        auto const order = a <=> b;
        if (order == 0) {
            break;
        }
        if (order < 0) {
            std::swap(a, b);
        }
        a -= b; // even and non-zero
        a >>= a.trailing_zeros();
    }
    a <<= za < zb ? za : zb;
    return a;
}

} // namespace lever::big_integers
