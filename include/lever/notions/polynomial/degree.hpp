// lever::polynomial_degree: the degrees of polynomials, ℕ ∪ {−∞} — a natural number, or −∞, the degree
// of the zero polynomial (design/decisions.md S44, the review). The set exactly: no +∞, no negative
// integer.
//
//     using P = lever::polynomial<lever::rational>;
//     degree(P{}) == -lever::sets::infinity;                  // −∞
//     degree(P{1, 0, 2}) == 2;                                // compares with every integer type
//     degree(p * q) == degree(p) + degree(q);                 // over an integral domain; −∞ absorbs
//     for (std::size_t k = 0; k <= degree(p); ++k) { … }      // no loop when p = 0: k ≤ −∞ is false
//     p[degree(p).value()];                                   // the leading coefficient; p ≠ 0
//
// Arithmetic of degrees: −∞ + n = −∞; the order puts −∞ below every natural number, and compares with
// every integer type without the traps of signedness (−∞ < −1 < 0). The difference a − b is a degree
// when b is finite and b ≤ a, or a = −∞ (−∞ − n = −∞): narrow contracts otherwise (−∞ − (−∞) has no
// value). Contracts (LEVER_PRE, never noexcept): value() requires a finite degree; a degree built from
// an integer requires it nonnegative. Regular, constexpr; costs O(1).
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/sets/infinity.hpp>

#include <compare>
#include <concepts>
#include <cstddef>
#include <utility>

namespace lever {

class polynomial_degree {
public:
    // −∞, the degree of the zero polynomial: `polynomial_degree d = -lever::sets::infinity;`.
    constexpr polynomial_degree(sets::negative_infinity_t) noexcept {}

    // A natural number n (explicit: an integer is not a degree until said so). Narrow contract: n ≥ 0.
    template <std::integral I>
        requires(!std::same_as<I, bool>)
    constexpr explicit polynomial_degree(I n) : finite_(true), value_(static_cast<std::size_t>(n)) {
        LEVER_PRE(std::cmp_greater_equal(n, 0));
    }

    constexpr bool is_finite() const noexcept { return finite_; }

    // The natural number; narrow contract: finite.
    constexpr std::size_t value() const {
        LEVER_PRE(finite_);
        return value_;
    }

    friend constexpr bool operator==(polynomial_degree const&, polynomial_degree const&) = default;
    friend constexpr std::strong_ordering operator<=>(polynomial_degree const& a, polynomial_degree const& b) noexcept {
        if (!a.finite_ || !b.finite_) {
            return a.finite_ <=> b.finite_; // −∞ below every natural number, equal to itself
        }
        return a.value_ <=> b.value_;
    }

    // With integers of any type: −∞ below all of them, a natural number compared by its value.
    template <std::integral I>
        requires(!std::same_as<I, bool>)
    friend constexpr bool operator==(polynomial_degree const& a, I n) noexcept {
        return a.finite_ && std::cmp_equal(a.value_, n);
    }
    template <std::integral I>
        requires(!std::same_as<I, bool>)
    friend constexpr std::strong_ordering operator<=>(polynomial_degree const& a, I n) noexcept {
        if (!a.finite_ || std::cmp_less(a.value_, n)) {
            return std::strong_ordering::less;
        }
        return std::cmp_equal(a.value_, n) ? std::strong_ordering::equal : std::strong_ordering::greater;
    }

    // −∞ absorbs: deg(pq) = deg p + deg q over an integral domain.
    friend constexpr polynomial_degree operator+(polynomial_degree const& a, polynomial_degree const& b) noexcept {
        if (!a.finite_ || !b.finite_) {
            return sets::negative_infinity_t{0};
        }
        return polynomial_degree(a.value_ + b.value_, finite_tag{});
    }
    // A shift by a natural number: deg(Xⁿ p) = deg p + n. Narrow contract: n ≥ 0.
    template <std::integral I>
        requires(!std::same_as<I, bool>)
    friend constexpr polynomial_degree operator+(polynomial_degree const& a, I n) {
        return a + polynomial_degree(n);
    }

    // a − b, a degree: b finite, and b ≤ a when a is finite (−∞ − n = −∞).
    friend constexpr polynomial_degree operator-(polynomial_degree const& a, polynomial_degree const& b) {
        LEVER_PRE(b.finite_ && (!a.finite_ || b.value_ <= a.value_));
        if (!a.finite_) {
            return a;
        }
        return polynomial_degree(a.value_ - b.value_, finite_tag{});
    }
    template <std::integral I>
        requires(!std::same_as<I, bool>)
    friend constexpr polynomial_degree operator-(polynomial_degree const& a, I n) {
        return a - polynomial_degree(n);
    }

private:
    struct finite_tag {};
    constexpr polynomial_degree(std::size_t n, finite_tag) noexcept : finite_(true), value_(n) {}

    bool finite_ = false;
    std::size_t value_ = 0;
};

// −∞ compared with a degree: `degree(p) == -lever::sets::infinity`.
constexpr bool operator==(polynomial_degree const& a, sets::negative_infinity_t) noexcept { return !a.is_finite(); }

} // namespace lever
