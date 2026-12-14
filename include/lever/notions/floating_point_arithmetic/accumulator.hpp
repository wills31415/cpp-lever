// Long accumulators (Kulisch): the exact sum of binary64 values and of products of two of them,
// rounded once at the end. A means of floating_point_arithmetic::sum and of the directed operations near the subnormals,
// not a notion: in namespace detail.
//
//   detail::long_accumulator s;
//   s.add(x); s.add_product(a, b);
//   double r = s.rounded();                 // the exact sum correctly rounded (to nearest, ties to even)
//   float f = s.rounded<float>();           // one rounding, to binary32
//
// Bit 0 weighs 2^−2148: the accumulator holds every product a·b of finite binary64 values without
// loss (|a·b| between 2^−2148 and 2^2048). A product is computed exactly on the integer
// significands (106 bits), with no floating-point operation, hence neither overflow nor
// subnormal on the way. Representation of Neal's "small superaccumulator" (Neal, Fast exact
// summation using small and large superaccumulators, 2015): 32-bit chunks, each in a signed 64-bit
// integer, so that a term adds to three chunks without propagating a carry; carries are
// propagated every 2^30 terms and when rounding.
//
// Special values as IEEE 754: a NaN, or +∞ and −∞ together, give NaN; an infinity wins over every
// finite term; ∞ × 0 gives NaN. An exactly zero sum gives +0 (as x + (−x) to nearest), unless every
// term is −0. The result does not depend on the order of the terms. Everything is read on bit
// patterns and integers, exact under any compiler option (the products of the large accumulator
// with a hardware fma excepted, which only tests use). No check of the environment here: the
// public functions that use the accumulators make it.
#pragma once

#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/error_free.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>

#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic::detail {

class long_accumulator {
public:
    static constexpr int words = 67;
    static constexpr int offset = 2148; // bit 0 weighs 2^−offset

    constexpr long_accumulator() noexcept = default;

    constexpr void add(double x) noexcept {
        has_term_ = true;
        std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
        bool const negative = (b >> 63) != 0;
        int const biased = static_cast<int>((b >> 52) & 0x7ff);
        std::uint64_t significand = b & ((std::uint64_t{1} << 52) - 1);
        if (biased == 0x7ff) {
            special(significand != 0, negative);
            return;
        }
        if (biased == 0 && significand == 0) {
            all_negative_zero_ = all_negative_zero_ && negative;
            return;
        }
        all_negative_zero_ = false;
        int position = biased - 1075; // x = significand · 2^position
        if (biased == 0) {
            position = -1074;
        } else {
            significand |= std::uint64_t{1} << 52;
        }
        add_at(significand, position + offset, negative);
    }

    constexpr void add_product(double a, double b) noexcept {
        has_term_ = true;
        std::uint64_t const ab = std::bit_cast<std::uint64_t>(a), bb = std::bit_cast<std::uint64_t>(b);
        int const ea = static_cast<int>((ab >> 52) & 0x7ff), eb = static_cast<int>((bb >> 52) & 0x7ff);
        std::uint64_t ma = ab & ((std::uint64_t{1} << 52) - 1), mb = bb & ((std::uint64_t{1} << 52) - 1);
        bool const negative = ((ab ^ bb) >> 63) != 0;
        bool const a_zero = ea == 0 && ma == 0, b_zero = eb == 0 && mb == 0;
        if (ea == 0x7ff || eb == 0x7ff) {
            // NaN for a NaN factor or ∞ × 0, as IEEE 754; ±∞ otherwise.
            special((ea == 0x7ff && ma != 0) || (eb == 0x7ff && mb != 0) || a_zero || b_zero, negative);
            return;
        }
        if (a_zero || b_zero) {
            all_negative_zero_ = all_negative_zero_ && negative;
            return;
        }
        all_negative_zero_ = false;
        int xa = ea - 1075, xb = eb - 1075;
        if (ea == 0) {
            xa = -1074;
        } else {
            ma |= std::uint64_t{1} << 52;
        }
        if (eb == 0) {
            xb = -1074;
        } else {
            mb |= std::uint64_t{1} << 52;
        }
        auto const p = ::lever::big_integers::detail::multiply(ma, mb); // exact, 106 bits
        int const position = xa + xb + offset;                     // ≥ 0: xa + xb ≥ −2148
        add_at(p.low, position, negative);
        add_at(p.high, position + 64, negative);
        count_ += 1; // two terms
    }

    // ± v · 2^e, v < 2^64 an integer, e ≥ −2148 (for the large accumulator).
    constexpr void add_scaled(std::uint64_t v, int e, bool negative) noexcept {
        has_term_ = true;
        all_negative_zero_ = false;
        add_at(v, e + offset, negative);
    }

    constexpr void add(long_accumulator const& other) noexcept {
        normalize();
        long_accumulator o = other;
        o.normalize();
        for (int i = 0; i < chunks; ++i) {
            c_[i] += o.c_[i];
        }
        count_ = 1;
        nan_ = nan_ || other.nan_;
        plus_infinity_ = plus_infinity_ || other.plus_infinity_;
        minus_infinity_ = minus_infinity_ || other.minus_infinity_;
        all_negative_zero_ = all_negative_zero_ && other.all_negative_zero_;
        has_term_ = has_term_ || other.has_term_;
    }

    // The sign of the exact sum of the finite terms (−1, 0 or 1), without rounding: valid even for a
    // sum below the least subnormal. Infinite and NaN terms are ignored.
    constexpr int sign() const noexcept {
        long_accumulator s = *this;
        s.normalize();
        if (s.c_[chunks - 1] < 0) {
            return -1;
        }
        for (int i = chunks - 1; i >= 0; --i) {
            if (s.c_[i] != 0) {
                return 1;
            }
        }
        return 0;
    }

    // The exact sum correctly rounded to nearest (ties to even) in T (float or double).
    template <class T = double>
        requires std::is_same_v<T, double> || std::is_same_v<T, float>
    constexpr T rounded() const noexcept {
        using limits = std::numeric_limits<T>;
        if (nan_ || (plus_infinity_ && minus_infinity_)) {
            return limits::quiet_NaN();
        }
        if (plus_infinity_) {
            return limits::infinity();
        }
        if (minus_infinity_) {
            return -limits::infinity();
        }
        // The value in two's complement on 64-bit words, carries propagated.
        std::uint64_t w[words]{};
        std::int64_t carry = 0;
        for (int i = 0; i < chunks; ++i) {
            std::int64_t const v = c_[i] + carry;
            std::uint64_t const piece = static_cast<std::uint64_t>(v) & 0xffff'ffffu;
            carry = v >> 32; // arithmetic shift
            w[i / 2] |= piece << (32 * (i % 2));
        }
        bool const negative = carry < 0;
        std::uint64_t m[words]{};
        for (int i = 0; i < words; ++i) {
            m[i] = negative ? ~w[i] : w[i];
        }
        if (negative) { // absolute value: −w = ~w + 1
            for (int i = 0; i < words && ++m[i] == 0; ++i) {
            }
        }
        int top = -1;
        for (int i = words - 1; i >= 0 && top < 0; --i) {
            if (m[i] != 0) {
                top = 64 * i + 63 - std::countl_zero(m[i]);
            }
        }
        if (top < 0) {
            return has_term_ && all_negative_zero_ ? -T(0) : T(0);
        }
        constexpr int digits = limits::digits;                 // 53, 24
        constexpr int lowest = limits::min_exponent - digits;  // −1074, −149: exponent of the least subnormal
        constexpr int highest = limits::max_exponent;          // 1024, 128
        int const value_top = top - offset;                    // 2^value_top ≤ |s| < 2^(value_top + 1)
        if (value_top >= highest) {
            return negative ? -limits::infinity() : limits::infinity();
        }
        int low = top - (digits - 1); // the least significant bit kept
        if (low - offset < lowest) {
            low = lowest + offset;
        }
        std::uint64_t kept = 0;
        for (int b = top; b >= low; --b) {
            kept = (kept << 1) | bit(m, b);
        }
        bool const round_bit = low >= 1 && bit(m, low - 1) != 0;
        bool sticky = false;
        if (low >= 2) {
            int const b = low - 2; // bits 0..b
            std::uint64_t const mask = (b % 64 == 63) ? ~std::uint64_t{0} : ((std::uint64_t{1} << (b % 64 + 1)) - 1);
            sticky = (m[b / 64] & mask) != 0;
            for (int i = b / 64 - 1; i >= 0 && !sticky; --i) {
                sticky = m[i] != 0;
            }
        }
        if (round_bit && (sticky || (kept & 1) != 0)) {
            ++kept;
        }
        int e = low - offset; // |r| = kept · 2^e
        if (kept >> digits) { // carry: 2^digits
            kept >>= 1;
            ++e;
        }
        if (e + digits - 1 >= highest) {
            return negative ? -limits::infinity() : limits::infinity();
        }
        T const r = compose<T>(kept, e);
        return negative ? -r : r;
    }

private:
    static constexpr std::uint64_t bit(std::uint64_t const* m, int b) noexcept {
        return (m[b / 64] >> (b % 64)) & 1;
    }

    // kept · 2^e, exactly (kept < 2^precision; normal or subnormal).
    template <class T>
    static constexpr T compose(std::uint64_t kept, int e) noexcept {
        using U = bits_of<T>;
        constexpr int digits = std::numeric_limits<T>::digits;
        if (kept < (std::uint64_t{1} << (digits - 1))) { // subnormal (e is the lowest)
            return std::bit_cast<T>(static_cast<U>(kept));
        }
        int const biased = e + digits - 1 + bias<T>;
        U const pattern = static_cast<U>((static_cast<U>(biased) << (digits - 1)) |
                                         static_cast<U>(kept & ((std::uint64_t{1} << (digits - 1)) - 1)));
        return std::bit_cast<T>(pattern);
    }

    constexpr void special(bool not_a_number, bool negative) noexcept {
        all_negative_zero_ = false;
        if (not_a_number) {
            nan_ = true;
        } else if (negative) {
            minus_infinity_ = true;
        } else {
            plus_infinity_ = true;
        }
    }

    // ± v · 2^position, v < 2^64: three 32-bit chunks, without carry.
    constexpr void add_at(std::uint64_t v, int position, bool negative) noexcept {
        if (v == 0) {
            return;
        }
        int const i = position / 32, s = position % 32;
        // u = v · 2^s < 2^96, in three 32-bit pieces.
        std::uint64_t const low = v << s;
        std::uint64_t const high = s == 0 ? 0 : v >> (64 - s);
        auto const p0 = static_cast<std::int64_t>(low & 0xffff'ffffu);
        auto const p1 = static_cast<std::int64_t>(low >> 32);
        auto const p2 = static_cast<std::int64_t>(high);
        std::int64_t const flip = -static_cast<std::int64_t>(negative); // branch-free: random signs
        c_[i] += (p0 ^ flip) - flip;
        c_[i + 1] += (p1 ^ flip) - flip;
        c_[i + 2] += (p2 ^ flip) - flip;
        if (++count_ >= (std::int64_t{1} << 30)) {
            normalize();
        }
    }

    // Carries propagated: every chunk brought into [0, 2^32), the last one signed. Out of line: rare,
    // it must not prevent the inlining of add.
    LEVER_FPA_NOINLINE constexpr void normalize() noexcept {
        std::int64_t carry = 0;
        for (int i = 0; i < chunks - 1; ++i) {
            std::int64_t const v = c_[i] + carry;
            c_[i] = v & 0xffff'ffff;
            carry = v >> 32;
        }
        c_[chunks - 1] += carry;
        count_ = 0;
    }

    static constexpr int chunks = 2 * words;
    std::int64_t c_[chunks]{};
    std::int64_t count_ = 0;
    bool nan_ = false, plus_infinity_ = false, minus_infinity_ = false, all_negative_zero_ = true, has_term_ = false;
};

// Neal's large superaccumulator (2015): one 64-bit bin per sign and exponent, where significands
// add without shifting; a bin is flushed into the small accumulator every 2^11 terms, and all of
// them when rounding. Faster on long sums; the same result as long_accumulator (48 KiB: for sums of
// thousands of terms).
class large_long_accumulator {
public:
    constexpr large_long_accumulator() noexcept {
        for (int& r : remaining_) {
            r = capacity;
        }
    }

    constexpr void add(double x) noexcept {
        std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
        int const index = static_cast<int>(b >> 52); // sign and exponent
        int const biased = index & 0x7ff;
        std::uint64_t significand = b & ((std::uint64_t{1} << 52) - 1);
        if (biased == 0x7ff || (biased == 0 && significand == 0)) {
            small_.add(x); // special values and signed zeros
            return;
        }
        if (biased != 0) {
            significand |= std::uint64_t{1} << 52;
        }
        sum_[index] += significand;
        if (--remaining_[index] == 0) {
            flush(index);
        }
    }

    // a · b: with a hardware fma, and when the product is far from the bounds (exponents from
    // 2^−968 to 2^1021, neither subnormal nor overflow), the exact product and error of
    // dekker_product, two binary64 added to the bins; otherwise by the integer significands.
    constexpr void add_product(double a, double b) noexcept {
#if LEVER_FPA_HARDWARE_FMA
        if (!std::is_constant_evaluated()) {
            int const ea = static_cast<int>((std::bit_cast<std::uint64_t>(a) >> 52) & 0x7ff);
            int const eb = static_cast<int>((std::bit_cast<std::uint64_t>(b) >> 52) & 0x7ff);
            int const e = ea + eb - 2046;
            if (ea != 0 && eb != 0 && ea != 0x7ff && eb != 0x7ff && e >= -968 && e <= 1021) {
                auto const [product, error] = dekker_product(a, b);
                add(product);
                add(error);
                return;
            }
        }
#endif
        small_.add_product(a, b);
    }

    constexpr double rounded() const noexcept {
        return merged().rounded();
    }

    template <class T>
    constexpr T rounded() const noexcept {
        return merged().template rounded<T>();
    }

    // The equivalent small accumulator (every bin flushed).
    constexpr long_accumulator merged() const noexcept {
        long_accumulator s = small_;
        for (int i = 0; i < bins; ++i) {
            if (sum_[i] != 0) {
                s.add_scaled(sum_[i], exponent_of(i), (i & 0x800) != 0);
            }
        }
        return s;
    }

private:
    static constexpr int bins = 4096;
    static constexpr int capacity = 1 << 11; // 2^11 significands < 2^53: < 2^64

    static constexpr int exponent_of(int index) noexcept {
        int const biased = index & 0x7ff;
        return biased == 0 ? -1074 : biased - 1075;
    }

    constexpr void flush(int index) noexcept {
        small_.add_scaled(sum_[index], exponent_of(index), (index & 0x800) != 0);
        sum_[index] = 0;
        remaining_[index] = capacity;
    }

    long_accumulator small_;
    std::uint64_t sum_[bins]{};
    int remaining_[bins]{};
};

} // namespace lever::floating_point_arithmetic::detail

LEVER_FPA_PROTECTED_END
