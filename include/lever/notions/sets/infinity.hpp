// lever::sets::infinity: the symbol +∞, and −∞ its opposite. It is no number of any type: it says
// that a side of an interval is unbounded (`interval<double>(0, sets::infinity)` is [0, +∞[), and it
// is the infinite value of a measure (lever::measure_theory::extended_nonnegative). A side at ±∞ is
// always open: ±∞ is not a point of the line.
//
// In lever::sets, not lever: several functions of the library name a local variable `infinity`,
// which a namespace-scope `lever::infinity` would shadow (GCC -Wshadow, MSVC C4459).
#pragma once

namespace lever::sets {

// +∞ (not default-constructible: `x = {}` never means infinity).
struct infinity_t {
    explicit constexpr infinity_t(int) noexcept {}
    friend constexpr bool operator==(infinity_t, infinity_t) noexcept = default;
};

// −∞.
struct negative_infinity_t {
    explicit constexpr negative_infinity_t(int) noexcept {}
    friend constexpr bool operator==(negative_infinity_t, negative_infinity_t) noexcept = default;
};

inline constexpr infinity_t infinity{0};

constexpr infinity_t operator+(infinity_t) noexcept { return infinity; }
constexpr negative_infinity_t operator-(infinity_t) noexcept { return negative_infinity_t{0}; }
constexpr negative_infinity_t operator+(negative_infinity_t) noexcept { return negative_infinity_t{0}; }
constexpr infinity_t operator-(negative_infinity_t) noexcept { return infinity; }

} // namespace lever::sets
