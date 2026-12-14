// Exact rational values ± n/d · 2^e over the natural numbers of the substrate, rounded once to the
// nearest double (ties to even): the moments of the laws over double that are rational functions of
// their parameters (mean n p, variance n p (1 − p)…) are computed exactly from the parameters, which
// are dyadic rationals, then rounded once, so that they are correctly rounded (design/decisions.md
// S23). No public guarantee of their own; slow (schoolbook big integers), for a few operations each.
#pragma once

#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/special_functions/detail/extended.hpp>

#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace lever::probability::detail {
namespace bigint = big_integers;
namespace fpa = floating_point_arithmetic;

class exact_value {
public:
    using natural = bigint::natural;

    // 0.
    constexpr exact_value() = default;

    // A finite double, exactly (narrow contract: finite).
    static constexpr exact_value of(double x) {
        LEVER_PRE(fpa::detail::is_finite(x));
        exact_value r;
        if (x == 0) {
            return r;
        }
        std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
        auto const biased = static_cast<int>((b >> 52) & 0x7ff);
        std::uint64_t m = b & ((std::uint64_t{1} << 52) - 1);
        if (biased != 0) {
            m |= std::uint64_t{1} << 52;
        }
        r.negative_ = (b >> 63) != 0;
        r.numerator_ = natural(m);
        r.exponent_ = (biased == 0 ? 1 : biased) - 1075;
        return r;
    }

    // A machine integer, exactly.
    template <std::integral I>
        requires(!std::same_as<I, bool>)
    static constexpr exact_value of(I k) {
        exact_value r;
        using U = std::make_unsigned_t<I>;
        bool const negative = k < 0;
        U const modulus = negative ? static_cast<U>(U(0) - static_cast<U>(k)) : static_cast<U>(k);
        r.negative_ = negative;
        r.numerator_ = natural(static_cast<std::uint64_t>(modulus));
        return r;
    }

    constexpr bool is_zero() const noexcept { return numerator_.is_zero(); }

    friend constexpr exact_value operator-(exact_value a) {
        a.negative_ = !a.negative_ && !a.is_zero();
        return a;
    }

    friend constexpr exact_value operator+(exact_value const& a, exact_value const& b) {
        if (a.is_zero()) {
            return b;
        }
        if (b.is_zero()) {
            return a;
        }
        int const e = a.exponent_ < b.exponent_ ? a.exponent_ : b.exponent_;
        natural const x = (a.numerator_ * b.denominator_) << static_cast<std::size_t>(a.exponent_ - e);
        natural const y = (b.numerator_ * a.denominator_) << static_cast<std::size_t>(b.exponent_ - e);
        exact_value r;
        r.denominator_ = a.denominator_ * b.denominator_;
        r.exponent_ = e;
        if (a.negative_ == b.negative_) {
            r.numerator_ = x + y;
            r.negative_ = a.negative_;
        } else if (x >= y) {
            r.numerator_ = x - y;
            r.negative_ = a.negative_ && !r.numerator_.is_zero();
        } else {
            r.numerator_ = y - x;
            r.negative_ = b.negative_;
        }
        return r;
    }

    friend constexpr exact_value operator-(exact_value const& a, exact_value const& b) { return a + -b; }

    friend constexpr exact_value operator*(exact_value const& a, exact_value const& b) {
        exact_value r;
        r.numerator_ = a.numerator_ * b.numerator_;
        if (r.numerator_.is_zero()) {
            return exact_value();
        }
        r.denominator_ = a.denominator_ * b.denominator_;
        r.exponent_ = a.exponent_ + b.exponent_;
        r.negative_ = a.negative_ != b.negative_;
        return r;
    }

    // a / b, b ≠ 0 (narrow contract).
    friend constexpr exact_value operator/(exact_value const& a, exact_value const& b) {
        LEVER_PRE(!b.is_zero());
        if (a.is_zero()) {
            return exact_value();
        }
        exact_value r;
        r.numerator_ = a.numerator_ * b.denominator_;
        r.denominator_ = a.denominator_ * b.numerator_;
        r.exponent_ = a.exponent_ - b.exponent_;
        r.negative_ = a.negative_ != b.negative_;
        return r;
    }

    // The nearest double, ties to even: subnormal results included, ±∞ beyond the largest double,
    // a zero result with the sign of the value.
    constexpr double rounded() const {
        if (is_zero()) {
            return 0.0;
        }
        // q = ⌊n 2^s / d⌋ with 55 or 56 bits, the remainder a sticky bit: value = (q + ρ) 2^(e − s).
        auto const ln = static_cast<int>(numerator_.bit_length());
        auto const ld = static_cast<int>(denominator_.bit_length());
        int const s = 56 - ln + ld;
        // (if, not ?: between naturals: MSVC's debug runtime refuses it in constant evaluation, C2131.)
        natural scaled_n = numerator_;
        natural scaled_d = denominator_;
        if (s > 0) {
            scaled_n <<= static_cast<std::size_t>(s);
        } else {
            scaled_d <<= static_cast<std::size_t>(-s);
        }
        auto const [q, remainder] = bigint::divide(scaled_n, scaled_d);
        int const length = static_cast<int>(q.bit_length());
        int const g = exponent_ - s;   // value = (q + ρ) 2^g
        int const top = length - 1 + g; // exponent of the leading bit
        double magnitude_value = 0;
        if (top > 1023) {
            magnitude_value = special_functions::detail::infinity;
        } else {
            int const drop = top >= -1022 ? length - 53 : length - 53 + (-1022 - top);
            if (drop > length) { // below half the least subnormal
                magnitude_value = 0.0;
            } else {
                std::uint64_t mantissa = drop >= length ? 0 : (q >> static_cast<std::size_t>(drop)).words()[0];
                bool const round_bit = q.bit(static_cast<std::size_t>(drop - 1));
                bool const sticky = !remainder.is_zero() || (drop >= 2 && q.trailing_zeros() < static_cast<std::size_t>(drop - 1));
                if (round_bit && (sticky || (mantissa & 1) != 0)) {
                    ++mantissa;
                }
                // mantissa · 2^(g + drop): exact, or ±∞ once rounded up beyond the largest double.
                magnitude_value = special_functions::detail::extended::scale(static_cast<double>(mantissa), g + drop);
            }
        }
        return negative_ ? -magnitude_value : magnitude_value;
    }

private:
    bool negative_ = false;
    natural numerator_{};
    natural denominator_{1};
    int exponent_ = 0;
};

} // namespace lever::probability::detail
