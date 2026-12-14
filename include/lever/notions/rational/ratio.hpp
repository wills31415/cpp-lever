// The compile-time rational (charter §5.5; design/decisions.md S7a): an exact fraction of two
// std::int64_t, usable as a template argument.
//
//     using namespace lever::literals;
//     static_assert(1/3_q + 1/6_q == 1/2_q);
//     pow<1/3_q>(x);               // an exact rational exponent, between < >
//     pow<2>(x);                   // an integer is a ratio too
//
// Always normalized: gcd(num, den) = 1 and den > 0, so that equal values are equal template
// arguments. Every operation is consteval: it runs during constant evaluation only, where a result
// that leaves the range (numerator or denominator beyond ±(2^63 − 1)) or a zero denominator is a
// compile error, never a wrong value (charter §2.1). At run time a ratio is a read-only constant;
// arithmetic on rationals at run time belongs to lever::rational (unbounded), not to this type.
#pragma once

#include <concepts>
#include <cstdint>

namespace lever {

namespace detail {

// Not constexpr on purpose: reaching one during constant evaluation is the compile error, and its
// name is the message.
inline void ratio_overflows_std_int64() {}
inline void ratio_division_by_zero() {}

inline constexpr std::int64_t ratio_max = 0x7FFF'FFFF'FFFF'FFFF; // 2^63 − 1; −2^63 is excluded

consteval std::int64_t ratio_add(std::int64_t a, std::int64_t b) {
    if ((b > 0 && a > ratio_max - b) || (b < 0 && a < -ratio_max - b)) ratio_overflows_std_int64();
    return a + b;
}

consteval std::int64_t ratio_mul(std::int64_t a, std::int64_t b) {
    if (a == 0 || b == 0) return 0;
    std::int64_t const limit_a = a < 0 ? -a : a;
    std::int64_t const limit_b = b < 0 ? -b : b;
    if (limit_a > ratio_max / limit_b) ratio_overflows_std_int64();
    return a * b;
}

consteval std::int64_t ratio_gcd(std::int64_t a, std::int64_t b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b != 0) {
        std::int64_t const r = a % b;
        a = b;
        b = r;
    }
    return a;
}

template <class I>
concept ratio_integer = std::integral<I> && !std::same_as<I, bool>;

// An integer of any type as a component, if it lies within ±(2^63 − 1).
template <ratio_integer I>
consteval std::int64_t ratio_component(I n) {
    if constexpr (std::signed_integral<I>) {
        if (n < -ratio_max || n > ratio_max) ratio_overflows_std_int64();
    } else {
        if (n > static_cast<std::uint64_t>(ratio_max)) ratio_overflows_std_int64();
    }
    return static_cast<std::int64_t>(n);
}

} // namespace detail

// A structural type (charter §5.5): its members are public because a template argument requires it.
// They are read-only by convention: the constructors normalize, assigning a member does not.
struct ratio {
    std::int64_t num = 0;
    std::int64_t den = 1;

    // Zero.
    constexpr ratio() = default;

    // The integer n, as n/1: implicit, as ℤ ⊂ ℚ (so that pow<2>(x) takes the ratio 2).
    template <detail::ratio_integer I>
    consteval ratio(I n) : num(detail::ratio_component(n)) {}

    // n/d, normalized; d = 0 is a compile error.
    template <detail::ratio_integer I, detail::ratio_integer J>
    consteval ratio(I n, J d) : num(detail::ratio_component(n)), den(detail::ratio_component(d)) {
        if (den == 0) detail::ratio_division_by_zero();
        std::int64_t const g = detail::ratio_gcd(num, den);
        num /= g;
        den /= g;
        if (den < 0) {
            num = -num;
            den = -den;
        }
    }

    // Whether the ratio is an integer.
    constexpr bool is_integer() const noexcept { return den == 1; }

    friend consteval ratio operator+(ratio a) { return a; }
    friend consteval ratio operator-(ratio a) { return ratio(-a.num, a.den); }

    friend consteval ratio operator+(ratio a, ratio b) {
        // a/b + c/d = (a·(d/g) + c·(b/g)) / (b/g · d), g = gcd(b, d): the smallest intermediates.
        std::int64_t const g = detail::ratio_gcd(a.den, b.den);
        return ratio(detail::ratio_add(detail::ratio_mul(a.num, b.den / g), detail::ratio_mul(b.num, a.den / g)),
                     detail::ratio_mul(a.den / g, b.den));
    }

    friend consteval ratio operator-(ratio a, ratio b) { return a + -b; }

    friend consteval ratio operator*(ratio a, ratio b) {
        // Cross reduction first: (a/b)·(c/d) = ((a/g1)·(c/g2)) / ((b/g2)·(d/g1)).
        // The denominators are positive, so neither gcd is zero.
        std::int64_t const g1 = detail::ratio_gcd(a.num, b.den);
        std::int64_t const g2 = detail::ratio_gcd(b.num, a.den);
        return ratio(detail::ratio_mul(a.num / g1, b.num / g2), detail::ratio_mul(a.den / g2, b.den / g1));
    }

    // Division by zero is a compile error.
    friend consteval ratio operator/(ratio a, ratio b) {
        if (b.num == 0) detail::ratio_division_by_zero();
        return a * ratio(b.den, b.num);
    }

    // Normalized: equal values have equal members (and are the same template argument).
    friend constexpr bool operator==(ratio, ratio) = default;

    // Exact order, without overflow: compares the continued fraction expansions.
    friend consteval bool operator<(ratio a, ratio b) { return compare(a.num, a.den, b.num, b.den) < 0; }
    friend consteval bool operator>(ratio a, ratio b) { return b < a; }
    friend consteval bool operator<=(ratio a, ratio b) { return !(b < a); }
    friend consteval bool operator>=(ratio a, ratio b) { return !(a < b); }

private:
    // Sign of a/b − c/d for b, d > 0: equal floors, then the reciprocals of the remainders, in
    // reverse order. Every step stays within the range of the operands.
    static consteval int compare(std::int64_t a, std::int64_t b, std::int64_t c, std::int64_t d) {
        for (bool reversed = false;; reversed = !reversed) {
            auto [qa, ra] = floor_division(a, b);
            auto [qc, rc] = floor_division(c, d);
            int sign = qa < qc ? -1 : qa > qc ? 1 : 0;
            if (sign == 0 && (ra == 0 || rc == 0)) sign = ra == rc ? 0 : ra == 0 ? -1 : 1;
            if (sign != 0 || ra == 0) return reversed ? -sign : sign;
            // a/b − qa = ra/b and c/d − qc = rc/d: compare b/ra with d/rc, in reverse.
            a = b;
            b = ra;
            c = d;
            d = rc;
        }
    }

    struct quotient {
        std::int64_t q, r;
    };

    // a = q·b + r with 0 ≤ r < b, for b > 0.
    static consteval quotient floor_division(std::int64_t a, std::int64_t b) {
        quotient result{a / b, a % b};
        if (result.r < 0) {
            --result.q;
            result.r += b;
        }
        return result;
    }
};

namespace literals {

// n_q is the ratio n/1, so that 1/3_q is the ratio 1/3 (an int divided by a ratio).
consteval ratio operator""_q(unsigned long long n) { return ratio(n); }

} // namespace literals

} // namespace lever
