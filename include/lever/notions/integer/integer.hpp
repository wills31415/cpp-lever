// lever::integer: the integers ℤ, without bound, closed and exact (charter §4.6): every operation
// returns the true value. Sign and magnitude, the magnitude a lever::big_integers::natural; zero is never
// negative. Regular; constexpr wherever the substrate is (a value cannot outlive a constant
// evaluation, since it owns an allocation: check results in a function, as tests/integer does).
//
//     lever::integer const n = pow(lever::integer(2), 200) - 1;     // 2^200 − 1, exactly
//     div_euclid(-7, 2) == -4 && rem_euclid(-7, 2) == 1;            // −7 = −4 · 2 + 1
//     static_cast<double>(n);                                        // correctly rounded
//
// ℤ is not closed under division: there is no `/` or `%` here (a / b is a lever::rational, defined
// with that type in <lever/rational>); the Euclidean division is div_euclid and rem_euclid.
// Machine integers mix with integers everywhere (implicit, exact conversion); floating-point
// values never do (refused at compile time); integer(x) converts a floating-point x that is an
// integer, exactly, and throws lever::outside_domain otherwise (design/decisions.md, S6).
//
// Contracts: div_euclid and rem_euclid require b ≠ 0, pow a non-negative exponent (narrow
// contracts, checked by LEVER_PRE according to the build, charter §4.4); everything else has a
// wide contract. Costs, for operands of m and n words: +, −, comparison O(m + n); · O(m · n);
// Euclidean division O(m · n); gcd O((m + n)²); pow(n, k) O((k · m)²).
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/floating.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/sets/discrete.hpp>

#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

namespace lever {

namespace detail {

// The integer types of the machine: every standard or extended integer type except bool and the
// character types (a character is not a number).
template <class T>
concept machine_integer = std::integral<T> && !std::same_as<std::remove_cv_t<T>, bool> &&
                          !std::same_as<std::remove_cv_t<T>, char> && !std::same_as<std::remove_cv_t<T>, wchar_t> &&
                          !std::same_as<std::remove_cv_t<T>, char8_t> && !std::same_as<std::remove_cv_t<T>, char16_t> &&
                          !std::same_as<std::remove_cv_t<T>, char32_t>;

// Binary floating-point types that hold 2^64 (all but the 16-bit ones): an integer is read from
// them in words of 64 bits.
template <class F>
concept wide_binary_floating = std::floating_point<F> && std::numeric_limits<F>::radix == 2 &&
                               std::numeric_limits<F>::max_exponent > 64;

// IEEE 754 binary32 and binary64: the targets of the correctly rounded conversion.
template <class F>
concept ieee_binary = (std::same_as<F, float> || std::same_as<F, double>) && std::numeric_limits<F>::is_iec559;

} // namespace detail

class integer {
public:
    using lever_structure = structures::commutative_ring; // a Euclidean domain, once declared (S6)
    // An unbounded integer (<lever/notions/core/exact_number.hpp>, S60): its magnitude a natural.
    using lever_unbounded_integer = big_integers::natural;
    using natural = big_integers::natural;

    // Zero.
    constexpr integer() noexcept = default;

    // Every machine integer, exactly.
    template <detail::machine_integer I>
    constexpr integer(I value) { // implicit: ℤ contains them
        using U = std::make_unsigned_t<I>;
        U m = static_cast<U>(value);
        if constexpr (std::is_signed_v<I>) {
            if (value < 0) {
                negative_ = true;
                m = static_cast<U>(U(0) - m); // |value|, also for the most negative value
            }
        }
        if constexpr (sizeof(U) <= sizeof(natural::word)) {
            magnitude_ = natural(static_cast<natural::word>(m));
        } else {
            big_integers::word_array words;
            for (; m != 0; m >>= 64) {
                words.push_back(static_cast<natural::word>(m));
            }
            magnitude_ = natural::from_words(std::move(words));
        }
    }

    // The natural number m, as an integer (ℕ ⊂ ℤ).
    constexpr explicit integer(natural m) : magnitude_(std::move(m)) {}

    // A floating-point value that is an integer, exactly; otherwise (±∞, NaN, a fractional part)
    // lever::outside_domain: the result is absent from ℤ (charter §4.4, case 3). −0 gives 0.
    template <detail::wide_binary_floating F>
    constexpr explicit integer(F x) {
        if (x != x || x - x != F(0)) {
            throw lever::outside_domain("lever::integer: infinities and NaN are not integers");
        }
        bool const negative = x < F(0);
        F y = negative ? -x : x;
        // |x| = y · 2^(64k), 1 ≤ y < 2^64 (or y < 1); its words, most significant first, are the
        // integer parts of y, then of the fraction times 2^64, k times: every step is exact.
        F const two_64 = static_cast<F>(std::uint64_t{1} << 63) * F(2);
        std::size_t k = 0;
        for (; y >= two_64; ++k) {
            y /= two_64;
        }
        big_integers::word_array words(k + 1);
        for (std::size_t i = k + 1; i-- > 0;) {
            auto const w = static_cast<natural::word>(y); // y < 2^64: truncation, exact
            words[i] = w;
            y -= static_cast<F>(w);
            if (i > 0) {
                y *= two_64;
            }
        }
        if (y != F(0)) {
            throw lever::outside_domain("lever::integer: the floating-point value is not an integer");
        }
        magnitude_ = natural::from_words(std::move(words));
        negative_ = negative && !magnitude_.is_zero();
    }

    constexpr bool is_zero() const noexcept { return magnitude_.is_zero(); }

    // Number of bits of |n|: the least k with |n| < 2^k (0 for zero).
    constexpr std::size_t bit_length() const noexcept { return magnitude_.bit_length(); }

    // |n|, as a natural number.
    constexpr natural const& magnitude() const noexcept { return magnitude_; }

    // −1, 0 or 1.
    friend constexpr int sign(integer const& n) noexcept;
    friend constexpr integer abs(integer n) noexcept;

    constexpr integer operator+() const { return *this; }
    constexpr integer operator-() const& {
        integer r = *this;
        r.negative_ = !negative_ && !is_zero();
        return r;
    }
    constexpr integer operator-() && {
        negative_ = !negative_ && !is_zero();
        return std::move(*this);
    }

    constexpr integer& operator+=(integer const& b) { return add(b, b.negative_); }
    constexpr integer& operator-=(integer const& b) { return add(b, !b.negative_ && !b.is_zero()); }
    constexpr integer& operator*=(integer const& b) {
        bool const negative = negative_ != b.negative_; // read before b may change (b is *this)
        magnitude_ *= b.magnitude_;
        negative_ = negative && !magnitude_.is_zero();
        return *this;
    }

    friend constexpr integer operator+(integer a, integer const& b) {
        a += b;
        return a;
    }
    friend constexpr integer operator-(integer a, integer const& b) {
        a -= b;
        return a;
    }
    friend constexpr integer operator*(integer const& a, integer const& b) {
        integer r;
        r.magnitude_ = a.magnitude_ * b.magnitude_;
        r.negative_ = a.negative_ != b.negative_ && !r.magnitude_.is_zero();
        return r;
    }

    friend constexpr bool operator==(integer const&, integer const&) = default;
    friend constexpr std::strong_ordering operator<=>(integer const& a, integer const& b) noexcept {
        if (a.negative_ != b.negative_) {
            return a.negative_ ? std::strong_ordering::less : std::strong_ordering::greater;
        }
        return a.negative_ ? b.magnitude_ <=> a.magnitude_ : a.magnitude_ <=> b.magnitude_;
    }

    // Correctly rounded (to nearest, ties to even) in float or double; beyond the largest finite
    // value, ±∞ (IEEE 754 overflow, charter §4.4 case 2; design/decisions.md, S6). Zero gives +0.
    template <class F>
        requires detail::ieee_binary<F>
    constexpr explicit operator F() const noexcept {
        using bits = std::conditional_t<sizeof(F) == 8, std::uint64_t, std::uint32_t>;
        constexpr auto precision = static_cast<std::size_t>(std::numeric_limits<F>::digits); // 24, 53
        // 128, 1024: 2^max_exponent is the least power of two that overflows.
        constexpr auto max_exponent = static_cast<std::size_t>(std::numeric_limits<F>::max_exponent);
        constexpr bits sign_bit = bits{1} << (8 * sizeof(F) - 1);
        // Exponent field all ones, fraction zero (named steps: MSVC C4554 flags `<<` next to `-`).
        constexpr auto exponent_all_ones = static_cast<bits>(2 * max_exponent - 1);
        constexpr std::size_t fraction_bits = precision - 1;
        constexpr auto infinity = static_cast<bits>(exponent_all_ones << fraction_bits);
        if (is_zero()) {
            return F(0);
        }
        auto const& w = magnitude_.words();
        std::size_t const length = bit_length();
        natural::word keep = 0;     // the significand, at most `precision` bits
        std::size_t scale = 0;      // |n| ≈ keep · 2^scale
        if (length <= precision) {
            keep = w[0];
        } else {
            scale = length - precision;
            std::size_t const index = scale / 64;
            auto const shift = static_cast<unsigned>(scale % 64);
            keep = w[index] >> shift;
            if (shift != 0 && index + 1 < w.size()) {
                keep |= w[index + 1] << (64 - shift);
            }
            keep &= (natural::word{1} << precision) - 1;
            bool const half = magnitude_.bit(scale - 1);
            bool const below = scale >= 2 && magnitude_.trailing_zeros() < scale - 1;
            if (half && (below || (keep & 1) != 0)) {
                ++keep;
                if ((keep >> precision) != 0) { // rounded up to 2^precision
                    keep >>= 1;
                    ++scale;
                }
            }
        }
        auto const width = static_cast<std::size_t>(std::bit_width(keep));
        std::size_t const exponent = width - 1 + scale; // 2^exponent ≤ |result| < 2^(exponent + 1)
        bits pattern = negative_ ? sign_bit : bits{0};
        if (exponent >= max_exponent) {
            return std::bit_cast<F>(static_cast<bits>(pattern | infinity));
        }
        auto const fraction = static_cast<bits>((keep << (precision - width)) &
                                                ((natural::word{1} << (precision - 1)) - 1));
        auto const biased = static_cast<bits>(exponent + max_exponent - 1);
        pattern |= static_cast<bits>(biased << (precision - 1)) | fraction;
        return std::bit_cast<F>(pattern);
    }

    // A floating-point value never mixes with an exact integer (0.1 is not 1/10, and a double
    // carries no guarantee): convert explicitly with integer(x), exact or lever::outside_domain, or
    // static_cast<double>(n), correctly rounded. The name of the parameter is the reason, so that
    // every compiler prints it (S6).
#define LEVER_INTEGER_REFUSE_FLOATING(op)                                                                   \
    template <std::floating_point floating_point_values_do_not_mix_with_exact_integers>                   \
    friend integer operator op(integer const&, floating_point_values_do_not_mix_with_exact_integers) = delete; \
    template <std::floating_point floating_point_values_do_not_mix_with_exact_integers>                   \
    friend integer operator op(floating_point_values_do_not_mix_with_exact_integers, integer const&) = delete; \
    template <std::floating_point floating_point_values_do_not_mix_with_exact_integers>                   \
    integer& operator op##=(floating_point_values_do_not_mix_with_exact_integers) = delete;
    LEVER_INTEGER_REFUSE_FLOATING(+)
    LEVER_INTEGER_REFUSE_FLOATING(-)
    LEVER_INTEGER_REFUSE_FLOATING(*)
    LEVER_INTEGER_REFUSE_FLOATING(/)
#undef LEVER_INTEGER_REFUSE_FLOATING
    template <std::floating_point floating_point_values_do_not_mix_with_exact_integers>
    friend bool operator==(integer const&, floating_point_values_do_not_mix_with_exact_integers) = delete;
    template <std::floating_point floating_point_values_do_not_mix_with_exact_integers>
    friend std::strong_ordering operator<=>(integer const&,
                                            floating_point_values_do_not_mix_with_exact_integers) = delete;

private:
    // *this += (−1)^negative · |b|; b may be *this.
    constexpr integer& add(integer const& b, bool negative) {
        if (negative_ == negative) {
            magnitude_ += b.magnitude_;
        } else if (magnitude_ >= b.magnitude_) {
            magnitude_ -= b.magnitude_;
            negative_ = negative_ && !magnitude_.is_zero();
        } else {
            magnitude_ = b.magnitude_ - magnitude_;
            negative_ = negative;
        }
        return *this;
    }

    bool negative_ = false; // never true for zero
    natural magnitude_;
};

constexpr int sign(integer const& n) noexcept { return n.is_zero() ? 0 : n.negative_ ? -1 : 1; }

constexpr integer abs(integer n) noexcept {
    n.negative_ = false;
    return n;
}

namespace detail {
namespace bigint = big_integers;

struct euclidean_division {
    integer quotient;
    integer remainder;
};

// a = q · b + r with 0 ≤ r < |b|, from |a| = Q · |b| + R (truncated division of the magnitudes).
constexpr euclidean_division euclid(integer const& a, integer const& b) {
    LEVER_PRE(!b.is_zero());
    auto [q, r] = bigint::divide(a.magnitude(), b.magnitude());
    if (sign(a) >= 0) {
        integer quotient(std::move(q));
        return {sign(b) < 0 ? -std::move(quotient) : std::move(quotient), integer(std::move(r))};
    }
    if (r.is_zero()) { // a = −Q · |b|
        integer quotient(std::move(q));
        return {sign(b) < 0 ? std::move(quotient) : -std::move(quotient), integer()};
    }
    // a = −(Q + 1) · |b| + (|b| − R)
    q += bigint::natural(1);
    integer quotient(std::move(q));
    return {sign(b) < 0 ? std::move(quotient) : -std::move(quotient), integer(b.magnitude() - r)};
}

} // namespace detail

// The Euclidean quotient q and remainder r of a by b: a = q · b + r, 0 ≤ r < |b|.
// Narrow contract: b ≠ 0.
constexpr integer div_euclid(integer const& a, integer const& b) { return detail::euclid(a, b).quotient; }
constexpr integer rem_euclid(integer const& a, integer const& b) { return detail::euclid(a, b).remainder; }

// Greatest common divisor, ≥ 0 (gcd(0, 0) = 0): binary algorithm on the magnitudes.
constexpr integer gcd(integer const& a, integer const& b) {
    return integer(big_integers::gcd(a.magnitude(), b.magnitude()));
}

// n^k for k ≥ 0 (0^0 = 1), by binary exponentiation. Narrow contract: k ≥ 0.
template <detail::machine_integer K>
    requires(sizeof(K) <= sizeof(std::uint64_t))
constexpr integer pow(integer const& n, K k) {
    if constexpr (std::is_signed_v<K>) {
        LEVER_PRE(k >= 0);
    }
    auto e = static_cast<std::uint64_t>(k);
    integer result(1), base(n);
    for (; e != 0; e >>= 1) {
        if ((e & 1) != 0) {
            result *= base;
        }
        if (e > 1) {
            base *= base;
        }
    }
    return result;
}

// The values of lever::integer are the integers: an interval with integer bounds is a set of integers
// (]0, 3] = [1, 3]; design/decisions.md S20).
template <>
struct sets::discrete_order<integer> : std::true_type {};

} // namespace lever
