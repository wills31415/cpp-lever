// Units as values (design/decisions.md S9, S47): a dimension and a magnitude, the factor that converts
// the unit into the coherent SI unit of its dimension. A magnitude is exact: c · 10^e · π^k, with c a
// compile-time rational, so that the kilometre (10³), the minute (60), the electronvolt
// (1.602176634 · 10⁻¹⁹) and the degree (π / 180) are all exact.
//
//     using namespace lever::si;
//     static_assert(kilo * metre == kilometre && (kilometre / metre).magnitude == lever::magnitude(1000));
//     static_assert((degree / radian).magnitude == lever::magnitude(lever::ratio(1, 180), 0, 1));   // π/180
//
// A unit constant has a type of its own (lever::unit<V>, empty), so that `3 * kilometre` knows its
// unit at compile time; units multiply, divide and take integer powers, as their dimensions and
// magnitudes do. Every operation is consteval: a magnitude whose rational leaves the range of
// lever::ratio is a compile error.
#pragma once

#include <lever/quantity/dimension.hpp>
#include <lever/rational/ratio.hpp> // lever: specialization (exponents and factors in ℚ, design/decisions.md S9)

#include <cstdint>

namespace lever {

// c · 10^ten · π^pi, normalized: the denominator of c is coprime with 10 and its numerator is not a
// multiple of 10, so that equal magnitudes have equal members (and are the same template argument).
// c is never zero.
struct magnitude {
    ratio coefficient = 1;
    int ten = 0;
    int pi = 0;

    consteval magnitude(ratio c = 1, int t = 0, int p = 0) : coefficient(c), ten(t), pi(p) {
        if (c.num == 0) detail::ratio_division_by_zero(); // a unit of magnitude zero does not exist
        std::int64_t num = c.num, den = c.den;
        // den = 2^a · 5^b · d', gcd(d', 10) = 1: multiply both by 2^(k − a) · 5^(k − b), k = max(a, b),
        // so that den = 10^k · d'.
        int twos = 0, fives = 0;
        for (std::int64_t d = den; d % 2 == 0; d /= 2) ++twos;
        for (std::int64_t d = den; d % 5 == 0; d /= 5) ++fives;
        int const k = twos > fives ? twos : fives;
        for (int i = twos; i < k; ++i) num = detail::ratio_mul(num, 2);
        for (int i = fives; i < k; ++i) num = detail::ratio_mul(num, 5);
        for (int i = 0; i < twos; ++i) den /= 2;
        for (int i = 0; i < fives; ++i) den /= 5;
        ten -= k;
        while (num % 10 == 0) {
            num /= 10;
            ++ten;
        }
        coefficient = ratio(num, den);
    }

    friend constexpr bool operator==(magnitude const&, magnitude const&) = default;

    friend consteval magnitude operator*(magnitude const& a, magnitude const& b) {
        return magnitude(a.coefficient * b.coefficient, a.ten + b.ten, a.pi + b.pi);
    }
    friend consteval magnitude operator/(magnitude const& a, magnitude const& b) {
        return magnitude(a.coefficient / b.coefficient, a.ten - b.ten, a.pi - b.pi);
    }

    // Whether the magnitude is a natural number (a factor that keeps integers integers), and which.
    constexpr bool is_integer() const noexcept { return pi == 0 && ten >= 0 && coefficient.den == 1 && coefficient.num > 0; }
    consteval std::int64_t integer() const {
        std::int64_t n = coefficient.num;
        for (int i = 0; i < ten; ++i) n = detail::ratio_mul(n, 10);
        return n;
    }
};

namespace detail {

consteval magnitude magnitude_power(magnitude const& m, int k) {
    magnitude r(1);
    magnitude const base = k >= 0 ? m : magnitude(1) / m;
    for (int i = 0; i < (k >= 0 ? k : -k); ++i) r = r * base;
    return r;
}

consteval std::int64_t gcd64(std::int64_t a, std::int64_t b) { return ratio_gcd(a, b); }

// The greatest magnitude g such that a / g and b / g are natural numbers (both without π, or with the
// same power of π): the unit in which values of both units are integers when theirs are.
consteval magnitude magnitude_gcd(magnitude const& a, magnitude const& b) {
    int const low = a.ten < b.ten ? a.ten : b.ten;
    std::int64_t pa = a.coefficient.num, pb = b.coefficient.num;
    for (int i = low; i < a.ten; ++i) pa = ratio_mul(pa, 10);
    for (int i = low; i < b.ten; ++i) pb = ratio_mul(pb, 10);
    std::int64_t const qa = a.coefficient.den, qb = b.coefficient.den;
    std::int64_t const lcm = ratio_mul(qa / gcd64(qa, qb), qb);
    return magnitude(ratio(gcd64(pa, pb), lcm), low, a.pi);
}

} // namespace detail

// A unit as a value: its dimension and its magnitude relative to the coherent SI unit.
struct unit_value {
    dimension dim;
    lever::magnitude magnitude;

    friend constexpr bool operator==(unit_value const&, unit_value const&) = default;
};

// The constant of a unit: an empty type that carries its value, multiplied and divided like it. A
// product of units is a unit; a number times a unit is a quantity (<lever/quantity/quantity.hpp>).
template <unit_value V>
struct unit {
    static constexpr unit_value value = V;
    static constexpr dimension dim = V.dim;
    static constexpr lever::magnitude magnitude = V.magnitude;

    friend constexpr bool operator==(unit, unit) = default;
};

namespace detail {

template <class U>
inline constexpr bool is_unit = false;
template <unit_value V>
inline constexpr bool is_unit<unit<V>> = true;

// Products, quotients and powers of unit values as variable templates (template arguments in
// signatures: MSVC rejects a consteval call there during deduction, design/decisions.md S9).
template <unit_value A, unit_value B>
inline constexpr unit_value unit_product = {A.dim * B.dim, A.magnitude * B.magnitude};
template <unit_value A, unit_value B>
inline constexpr unit_value unit_quotient = {A.dim / B.dim, A.magnitude / B.magnitude};
template <unit_value A, int k>
inline constexpr unit_value unit_power = {detail::dimension_power(A.dim, k), magnitude_power(A.magnitude, k)};

} // namespace detail

// A type that is the constant of a unit.
template <class U>
concept unit_constant = detail::is_unit<U>;

template <unit_value A, unit_value B>
constexpr unit<detail::unit_product<A, B>> operator*(unit<A>, unit<B>) {
    return {};
}
template <unit_value A, unit_value B>
constexpr unit<detail::unit_quotient<A, B>> operator/(unit<A>, unit<B>) {
    return {};
}
template <unit_value A, unit_value B>
constexpr bool operator==(unit<A>, unit<B>) {
    return A == B;
}

// u^y for an integer y.
template <ratio y, unit_value A>
    requires(y.is_integer())
constexpr unit<detail::unit_power<A, static_cast<int>(y.num)>> pow(unit<A>) {
    return {};
}

// The unit one: dimensionless, of magnitude 1.
inline constexpr unit<unit_value{dimensions::dimensionless, magnitude(1)}> one{};

} // namespace lever
