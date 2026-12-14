// Types that a user could have written, for the tests of the generic libraries (design/decisions.md
// S67). They live outside the namespace lever, know none of its number types, and declare their
// structure by explicit opt-in, as charter §4.6 asks of any type. A generic library works with them
// or is not generic: each has a test `foreign.cpp` that includes this header and no concrete library
// (ci/project/double_rule.py, rule 11).
#pragma once

#include <lever/algebra>

#include <compare>
#include <cstdint>

namespace foreign {

// 𝔽₇, the integers modulo 7: a field, with no order.
struct gf7 {
    using lever_structure = lever::structures::field;
    int value = 0;

    constexpr gf7() = default;
    constexpr gf7(int v) : value(((v % 7) + 7) % 7) {}

    friend constexpr gf7 operator+(gf7 a, gf7 b) { return a.value + b.value; }
    friend constexpr gf7 operator-(gf7 a, gf7 b) { return a.value - b.value; }
    friend constexpr gf7 operator-(gf7 a) { return -a.value; }
    friend constexpr gf7 operator*(gf7 a, gf7 b) { return a.value * b.value; }
    // b⁻¹ = b⁵ (Fermat: b⁶ = 1 for b ≠ 0); dividing by zero is the caller's bug, as in any field.
    friend constexpr gf7 operator/(gf7 a, gf7 b) { return a * b * b * b * b * b; }
    friend constexpr bool operator==(gf7, gf7) = default;
};

// ℤ/6ℤ: a commutative ring that is no field and no integral domain (2 · 3 = 0).
struct z6 {
    using lever_structure = lever::structures::commutative_ring;
    int value = 0;

    constexpr z6() = default;
    constexpr z6(int v) : value(((v % 6) + 6) % 6) {}

    friend constexpr z6 operator+(z6 a, z6 b) { return a.value + b.value; }
    friend constexpr z6 operator-(z6 a, z6 b) { return a.value - b.value; }
    friend constexpr z6 operator-(z6 a) { return -a.value; }
    friend constexpr z6 operator*(z6 a, z6 b) { return a.value * b.value; }
    friend constexpr bool operator==(z6, z6) = default;
};

// Exact fractions of 64-bit integers, in lowest terms with a positive denominator: an ordered
// field. No overflow check: the tests keep the values small.
struct fraction {
    using lever_structure = lever::structures::field;
    std::int64_t numerator = 0;
    std::int64_t denominator = 1;

    constexpr fraction() = default;
    constexpr fraction(int n) : numerator(n) {}
    constexpr fraction(std::int64_t n, std::int64_t d) : numerator(d < 0 ? -n : n), denominator(d < 0 ? -d : d) {
        std::int64_t a = numerator < 0 ? -numerator : numerator, b = denominator;
        while (b != 0) {
            std::int64_t const r = a % b;
            a = b;
            b = r;
        }
        numerator /= a;
        denominator /= a;
    }

    friend constexpr fraction operator+(fraction a, fraction b) {
        return {a.numerator * b.denominator + b.numerator * a.denominator, a.denominator * b.denominator};
    }
    friend constexpr fraction operator-(fraction a, fraction b) {
        return {a.numerator * b.denominator - b.numerator * a.denominator, a.denominator * b.denominator};
    }
    friend constexpr fraction operator-(fraction a) { return {-a.numerator, a.denominator}; }
    friend constexpr fraction operator*(fraction a, fraction b) {
        return {a.numerator * b.numerator, a.denominator * b.denominator};
    }
    // Dividing by zero is the caller's bug, as in any field.
    friend constexpr fraction operator/(fraction a, fraction b) {
        return {a.numerator * b.denominator, a.denominator * b.numerator};
    }
    friend constexpr bool operator==(fraction, fraction) = default;
    friend constexpr std::strong_ordering operator<=>(fraction a, fraction b) {
        return a.numerator * b.denominator <=> b.numerator * a.denominator;
    }
};

static_assert(lever::field<gf7> && lever::field<fraction>);
static_assert(lever::commutative_ring<z6> && !lever::field<z6>);

// Samples by index, for the conformance suites: every element of the finite ones, small fractions.
constexpr gf7 draw_gf7(std::uint64_t u) { return gf7(static_cast<int>(u % 7)); }
constexpr z6 draw_z6(std::uint64_t u) { return z6(static_cast<int>(u % 6)); }
constexpr fraction draw_fraction(std::uint64_t u) {
    return fraction(static_cast<std::int64_t>(u % 13) - 6, static_cast<std::int64_t>(1 + (u >> 8) % 4));
}

} // namespace foreign
