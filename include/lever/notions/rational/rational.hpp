// lever::rational: the rational numbers ℚ, without bound, closed and exact (charter §4.6): every
// operation returns the true value. A numerator and a denominator, lever::integer, always
// normalized: gcd(p, q) = 1 and q > 0, so that equal values have equal members. Regular; constexpr
// wherever lever::integer is (a value cannot outlive a constant evaluation: it owns allocations).
//
//     lever::rational const x(1, 3);                    // 1/3
//     x + lever::rational(1, 6) == lever::rational(1, 2);
//     lever::integer(1) / 3 == x;                       // ℤ is not closed under division: a rational
//     lever::rational(0.1);                             // the exact value of the double 0.1
//     static_cast<double>(x);                           // correctly rounded
//
// Machine integers, lever::integer and the compile-time lever::ratio convert implicitly and exactly
// (ℤ ⊂ ℚ); floating-point values never mix (refused at compile time); rational(x) takes the exact
// value of a finite floating-point x (design/decisions.md, S7).
//
// Errors (charter §4.4, case 3: a result absent from ℚ is signaled, checked on entry): a zero
// denominator, a division by zero, the inverse of zero, a negative power of zero, an infinity or a
// NaN throw lever::outside_domain. Every contract is wide. Costs, for operands of m and n words: +, −,
// × and ÷ O((m + n)²) (gcds included); comparison O(m · n); pow(x, k) O((k · m)²).
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/integer/integer.hpp>
#include <lever/notions/rational/ratio.hpp>

#include <bit>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

namespace lever {

class rational;

namespace detail {

// p/q from a coprime p and q > 0, without check or reduction: for the functions below.
struct rational_access {
    static constexpr rational make(integer p, integer q);
};

} // namespace detail

constexpr int sign(rational const& x) noexcept;
constexpr rational abs(rational x);
constexpr rational inverse(rational const& x);

class rational {
public:
    using lever_structure = structures::field;
    // An exact fraction (<lever/notions/core/exact_number.hpp>, S60): numerator and denominator integers.
    using lever_exact_fraction = integer;

    // Zero.
    constexpr rational() = default;

    // Every machine integer, exactly (ℤ ⊂ ℚ).
    template <detail::machine_integer I>
    constexpr rational(I n) : numerator_(n) {} // implicit

    // An integer, exactly.
    constexpr rational(integer n) : numerator_(std::move(n)) {} // implicit

    // A compile-time ratio, exactly: num/den, already normalized.
    constexpr rational(ratio r) : numerator_(r.num), denominator_(r.den) {} // implicit

    // p/q, normalized. q = 0: lever::outside_domain (charter §4.4, case 3).
    constexpr rational(integer p, integer q) : numerator_(std::move(p)), denominator_(std::move(q)) {
        if (denominator_.is_zero()) {
            throw lever::outside_domain("lever::rational: the denominator is zero");
        }
        normalize();
    }

    // The exact value of a finite floating-point x (a dyadic rational); ±∞ and NaN:
    // lever::outside_domain. −0 gives 0.
    template <detail::wide_binary_floating F>
    constexpr explicit rational(F x) {
        if (x != x || x - x != F(0)) {
            throw lever::outside_domain("lever::rational: infinities and NaN are not rational numbers");
        }
        // |x| = y / 2^k with y an integer: doubling is exact (no rounding, and no overflow below
        // 2^(digits − 1), from which on every value of F is an integer).
        F integral_from(1);
        for (int i = 1; i < std::numeric_limits<F>::digits; ++i) {
            integral_from *= F(2);
        }
        bool const negative = x < F(0);
        F y = negative ? -x : x;
        if (y == F(0)) {
            return;
        }
        std::size_t k = 0;
        for (; y < integral_from; ++k) {
            y *= F(2);
        }
        integer::natural m = integer(y).magnitude();
        std::size_t const common = k < m.trailing_zeros() ? k : m.trailing_zeros(); // gcd(y, 2^k)
        m >>= common;
        numerator_ = integer(std::move(m));
        if (negative) {
            numerator_ = -std::move(numerator_);
        }
        denominator_ = integer(integer::natural(1) << (k - common));
    }

    // p and q > 0, coprime.
    constexpr integer const& numerator() const noexcept { return numerator_; }
    constexpr integer const& denominator() const noexcept { return denominator_; }

    constexpr bool is_zero() const noexcept { return numerator_.is_zero(); }

    friend constexpr int sign(rational const& x) noexcept;
    friend constexpr rational abs(rational x);
    friend constexpr rational inverse(rational const& x);
    friend struct detail::rational_access;

    constexpr rational operator+() const { return *this; }
    constexpr rational operator-() const& {
        rational r = *this;
        r.numerator_ = -std::move(r.numerator_);
        return r;
    }
    constexpr rational operator-() && {
        numerator_ = -std::move(numerator_);
        return std::move(*this);
    }

    // a/b + c/d, with the smallest intermediates (Knuth, TAOCP vol. 2, §4.5.1): g = gcd(b, d),
    // t = a·(d/g) + c·(b/g), and only gcd(t, g) remains to divide out.
    friend constexpr rational operator+(rational const& lhs, rational const& rhs) {
        integer const g = gcd(lhs.denominator_, rhs.denominator_);
        if (g == 1) {
            return make(lhs.numerator_ * rhs.denominator_ + rhs.numerator_ * lhs.denominator_,
                        lhs.denominator_ * rhs.denominator_);
        }
        integer const lhs_part = divide_exactly(lhs.denominator_, g); // b/g
        integer t = lhs.numerator_ * divide_exactly(rhs.denominator_, g) + rhs.numerator_ * lhs_part;
        integer const h = gcd(t, g);
        if (h == 1) {
            return make(std::move(t), lhs_part * rhs.denominator_);
        }
        return make(divide_exactly(t, h), lhs_part * divide_exactly(rhs.denominator_, h));
    }

    friend constexpr rational operator-(rational const& lhs, rational const& rhs) { return lhs + -rhs; }

    // (a/b)·(c/d) = ((a/g1)·(c/g2)) / ((b/g2)·(d/g1)), g1 = gcd(a, d), g2 = gcd(c, b): coprime at once.
    friend constexpr rational operator*(rational const& lhs, rational const& rhs) {
        integer const g1 = gcd(lhs.numerator_, rhs.denominator_);
        integer const g2 = gcd(rhs.numerator_, lhs.denominator_);
        return make(divide_exactly(lhs.numerator_, g1) * divide_exactly(rhs.numerator_, g2),
                    divide_exactly(lhs.denominator_, g2) * divide_exactly(rhs.denominator_, g1));
    }

    // Division by zero: lever::outside_domain (charter §4.4, case 3).
    friend constexpr rational operator/(rational const& lhs, rational const& rhs) { return lhs * inverse(rhs); }

    constexpr rational& operator+=(rational const& rhs) { return *this = *this + rhs; }
    constexpr rational& operator-=(rational const& rhs) { return *this = *this - rhs; }
    constexpr rational& operator*=(rational const& rhs) { return *this = *this * rhs; }
    constexpr rational& operator/=(rational const& rhs) { return *this = *this / rhs; }

    // Normalized: equal values have equal members.
    friend constexpr bool operator==(rational const&, rational const&) = default;

    // Exact, total order: signs first, then a·d against c·b.
    friend constexpr std::strong_ordering operator<=>(rational const& lhs, rational const& rhs) {
        int const lhs_sign = sign(lhs.numerator_);
        int const rhs_sign = sign(rhs.numerator_);
        if (lhs_sign != rhs_sign || lhs_sign == 0) {
            return lhs_sign <=> rhs_sign;
        }
        if (lhs.denominator_ == rhs.denominator_) {
            return lhs.numerator_ <=> rhs.numerator_;
        }
        return lhs.numerator_ * rhs.denominator_ <=> rhs.numerator_ * lhs.denominator_;
    }

    // Correctly rounded (to nearest, ties to even) in float or double, subnormals included; beyond
    // the largest finite value, ±∞ (IEEE 754 overflow, charter §4.4 case 2, as lever::integer); a
    // negative value that rounds to zero gives −0. Zero gives +0.
    template <class F>
        requires detail::ieee_binary<F>
    constexpr explicit operator F() const {
        using bits = std::conditional_t<sizeof(F) == 8, std::uint64_t, std::uint32_t>;
        using natural = integer::natural;
        constexpr std::ptrdiff_t precision = std::numeric_limits<F>::digits;           // 24, 53
        constexpr std::ptrdiff_t largest = std::numeric_limits<F>::max_exponent - 1;   // 127, 1023
        constexpr std::ptrdiff_t smallest = std::numeric_limits<F>::min_exponent - 1;  // −126, −1022
        constexpr auto fraction_bits = static_cast<std::size_t>(precision - 1);
        constexpr auto sign_position = static_cast<std::size_t>(8 * sizeof(F) - 1);
        constexpr bits sign_bit = bits{1} << sign_position;
        constexpr auto exponent_all_ones = static_cast<bits>(2 * largest + 1);
        constexpr auto infinity = static_cast<bits>(exponent_all_ones << fraction_bits);
        if (is_zero()) {
            return F(0);
        }
        bits const signed_zero = sign(numerator_) < 0 ? sign_bit : bits{0};
        natural const& n = numerator_.magnitude();
        natural const& d = denominator_.magnitude();
        // e = ⌊log2 |x|⌋: 2^e ≤ n/d < 2^(e + 1), from the bit lengths and one comparison.
        auto const length_difference =
            static_cast<std::ptrdiff_t>(n.bit_length()) - static_cast<std::ptrdiff_t>(d.bit_length());
        bool const at_least = length_difference >= 0 ? n >= (d << static_cast<std::size_t>(length_difference))
                                                     : (n << static_cast<std::size_t>(-length_difference)) >= d;
        std::ptrdiff_t const e = at_least ? length_difference : length_difference - 1;
        if (e > largest) {
            return std::bit_cast<F>(static_cast<bits>(signed_zero | infinity));
        }
        if (e < smallest - precision) { // |x| < 2^(smallest − precision): below half the least subnormal
            return std::bit_cast<F>(signed_zero);
        }
        // m = |x| / 2^scale rounded, with 2^scale the spacing of F around x.
        std::ptrdiff_t scale = (e > smallest ? e : smallest) - (precision - 1);
        natural scaled_n = n;
        natural scaled_d = d;
        if (scale < 0) {
            scaled_n <<= static_cast<std::size_t>(-scale);
        } else {
            scaled_d <<= static_cast<std::size_t>(scale);
        }
        auto [m, r] = big_integers::divide(scaled_n, scaled_d);
        r <<= 1;
        auto const half = r <=> scaled_d;
        if (half > 0 || (half == 0 && m.bit(0))) {
            m += natural(1);
        }
        if (m.bit_length() > static_cast<std::size_t>(precision)) { // rounded up to 2^precision
            m >>= 1;
            ++scale;
        }
        if (m.is_zero()) {
            return std::bit_cast<F>(signed_zero);
        }
        auto const significand = static_cast<bits>(m.words()[0]);
        constexpr bits hidden_bit = bits{1} << fraction_bits;
        if (significand < hidden_bit) { // subnormal: biased exponent 0
            return std::bit_cast<F>(static_cast<bits>(signed_zero | significand));
        }
        std::ptrdiff_t const exponent = scale + (precision - 1);
        if (exponent > largest) {
            return std::bit_cast<F>(static_cast<bits>(signed_zero | infinity));
        }
        auto const biased = static_cast<bits>(exponent + largest);
        auto const exponent_field = static_cast<bits>(biased << fraction_bits);
        auto const fraction = static_cast<bits>(significand - hidden_bit);
        return std::bit_cast<F>(static_cast<bits>(signed_zero | exponent_field | fraction));
    }

    // A floating-point value never mixes with an exact rational (0.1 is not 1/10, and a double
    // carries no guarantee): convert explicitly with rational(x), exact, or static_cast<double>(x),
    // correctly rounded. The name of the parameter is the reason, printed by every compiler (S6, S7).
#define LEVER_RATIONAL_REFUSE_FLOATING(op)                                                                    \
    template <std::floating_point floating_point_values_do_not_mix_with_exact_rationals>                    \
    friend rational operator op(rational const&, floating_point_values_do_not_mix_with_exact_rationals) = delete; \
    template <std::floating_point floating_point_values_do_not_mix_with_exact_rationals>                    \
    friend rational operator op(floating_point_values_do_not_mix_with_exact_rationals, rational const&) = delete; \
    template <std::floating_point floating_point_values_do_not_mix_with_exact_rationals>                    \
    rational& operator op##=(floating_point_values_do_not_mix_with_exact_rationals) = delete;
    LEVER_RATIONAL_REFUSE_FLOATING(+)
    LEVER_RATIONAL_REFUSE_FLOATING(-)
    LEVER_RATIONAL_REFUSE_FLOATING(*)
    LEVER_RATIONAL_REFUSE_FLOATING(/)
#undef LEVER_RATIONAL_REFUSE_FLOATING
    template <std::floating_point floating_point_values_do_not_mix_with_exact_rationals>
    friend bool operator==(rational const&, floating_point_values_do_not_mix_with_exact_rationals) = delete;
    template <std::floating_point floating_point_values_do_not_mix_with_exact_rationals>
    friend std::strong_ordering operator<=>(rational const&,
                                            floating_point_values_do_not_mix_with_exact_rationals) = delete;

private:
    // a / b for b ≠ 0 dividing a.
    static constexpr integer divide_exactly(integer const& a, integer const& b) {
        integer q(big_integers::divide(a.magnitude(), b.magnitude()).quotient);
        return sign(a) == sign(b) ? q : -std::move(q);
    }

    // p/q from a coprime p and q > 0: no check, no reduction.
    static constexpr rational make(integer p, integer q) {
        rational r;
        r.numerator_ = std::move(p);
        r.denominator_ = std::move(q);
        return r;
    }

    // Makes q > 0 and gcd(p, q) = 1, for q ≠ 0.
    constexpr void normalize() {
        if (sign(denominator_) < 0) {
            numerator_ = -std::move(numerator_);
            denominator_ = -std::move(denominator_);
        }
        integer const g = gcd(numerator_, denominator_);
        if (g != 1) {
            numerator_ = divide_exactly(numerator_, g);
            denominator_ = divide_exactly(denominator_, g);
        }
    }

    integer numerator_;
    integer denominator_ = integer(1);
};

constexpr rational detail::rational_access::make(integer p, integer q) {
    return rational::make(std::move(p), std::move(q));
}

// −1, 0 or 1.
constexpr int sign(rational const& x) noexcept { return sign(x.numerator_); }

constexpr rational abs(rational x) {
    x.numerator_ = abs(std::move(x.numerator_));
    return x;
}

// 1/x. x = 0: lever::outside_domain (charter §4.4, case 3).
constexpr rational inverse(rational const& x) {
    if (x.is_zero()) {
        throw lever::outside_domain("lever::rational: zero has no inverse");
    }
    return sign(x) < 0 ? rational::make(-x.denominator_, -x.numerator_) : rational::make(x.denominator_, x.numerator_);
}

// x^k for every integer k (x^0 = 1, 0^0 included); x = 0 and k < 0: lever::outside_domain (1/0).
// Already normalized: gcd(p^k, q^k) = 1.
template <detail::machine_integer K>
    requires(sizeof(K) <= sizeof(std::uint64_t))
constexpr rational pow(rational const& x, K k) {
    using U = std::make_unsigned_t<K>;
    bool negative_exponent = false;
    if constexpr (std::is_signed_v<K>) {
        negative_exponent = k < 0;
    }
    // |k|, also for the most negative value.
    auto const exponent_magnitude = static_cast<std::uint64_t>(
        negative_exponent ? static_cast<U>(U(0) - static_cast<U>(k)) : static_cast<U>(k));
    rational const base = negative_exponent ? inverse(x) : x;
    return detail::rational_access::make(pow(base.numerator(), exponent_magnitude),
                                         pow(base.denominator(), exponent_magnitude));
}

// ⌊x⌋, ⌈x⌉, and x truncated towards zero.
constexpr integer floor(rational const& x) { return div_euclid(x.numerator(), x.denominator()); }
constexpr integer ceil(rational const& x) { return -floor(-x); }
constexpr integer trunc(rational const& x) { return sign(x) < 0 ? ceil(x) : floor(x); }

// ℤ is not closed under division: the quotient of two integers is a rational (design/decisions.md
// S6, S7), also with a machine integer on either side. b = 0: lever::outside_domain.
constexpr rational operator/(integer const& a, integer const& b) { return rational(a, b); }

// −1 is not a square in ℚ (an ordered field): ℚ(i) is a field (design/decisions.md S45).
template <>
struct minus_one_is_square<rational> {
    static constexpr bool value = false;
};

} // namespace lever
