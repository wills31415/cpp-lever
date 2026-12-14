// lever::measure_theory::extended_nonnegative<K>: the values of a measure, [0, +∞] over K — a
// nonnegative value of K, or +∞ (sets::infinity). K is an ordered commutative ring that opts in to
// lever::commutative_ring (charter §4.6), so that sums and products of masses are exact: rational,
// integer; never a machine integer (overflow) nor a floating-point type (rounding).
//
//     using mass = lever::measure_theory::extended_nonnegative<lever::rational>;
//     mass const m = rational(1, 2);           // 1/2
//     mass const infinite = lever::sets::infinity;
//     m + infinite == infinite;  mass(0) * infinite == 0;  m < infinite;
//
// Arithmetic of measure theory (Rudin, Real and Complex Analysis, 3rd ed., 1987, §1.22): x + ∞ = ∞,
// x · ∞ = ∞ for x > 0, and 0 · ∞ = 0; no subtraction (∞ − ∞ has no value). The order puts +∞ above
// every value of K. Regular, constexpr wherever K is.
//
// Contracts: a value is nonnegative (construction from K), and value() requires a finite value
// (narrow contracts, LEVER_PRE, never noexcept). Costs: O(1) operations of K.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/sets/infinity.hpp>

#include <concepts>

namespace lever::measure_theory {

// The types of masses: an exact, totally ordered commutative ring.
template <class K>
concept mass_ring = commutative_ring<K> && std::totally_ordered<K>;

template <mass_ring K>
class extended_nonnegative {
public:
    using value_type = K;

    // 0.
    constexpr extended_nonnegative() = default;

    // A value of K, nonnegative; implicit (K₊ ⊂ [0, +∞]), also from what converts to K (an int).
    template <class U>
        requires std::convertible_to<U const&, K> && (!std::same_as<U, extended_nonnegative>)
    constexpr extended_nonnegative(U const& amount) : value_(amount) { // implicit
        LEVER_PRE(!(value_ < K(0)));
    }

    // +∞.
    constexpr extended_nonnegative(sets::infinity_t) : infinite_(true) {} // implicit

    constexpr bool is_finite() const noexcept { return !infinite_; }

    // The finite value.
    constexpr K const& value() const {
        LEVER_PRE(!infinite_);
        return value_;
    }

    friend constexpr extended_nonnegative operator+(extended_nonnegative const& first,
                                                    extended_nonnegative const& second) {
        if (first.infinite_ || second.infinite_) {
            return sets::infinity;
        }
        return extended_nonnegative(K(first.value_ + second.value_), 0);
    }

    // 0 · ∞ = 0.
    friend constexpr extended_nonnegative operator*(extended_nonnegative const& first,
                                                    extended_nonnegative const& second) {
        if (first.is_zero() || second.is_zero()) {
            return extended_nonnegative();
        }
        if (first.infinite_ || second.infinite_) {
            return sets::infinity;
        }
        return extended_nonnegative(K(first.value_ * second.value_), 0);
    }

    extended_nonnegative& operator+=(extended_nonnegative const& other) { return *this = *this + other; }
    extended_nonnegative& operator*=(extended_nonnegative const& other) { return *this = *this * other; }

    friend constexpr bool operator==(extended_nonnegative const& first, extended_nonnegative const& second) {
        if (first.infinite_ || second.infinite_) {
            return first.infinite_ == second.infinite_;
        }
        return first.value_ == second.value_;
    }

    friend constexpr bool operator<(extended_nonnegative const& first, extended_nonnegative const& second) {
        return !first.infinite_ && (second.infinite_ || first.value_ < second.value_);
    }
    friend constexpr bool operator>(extended_nonnegative const& first, extended_nonnegative const& second) {
        return second < first;
    }
    friend constexpr bool operator<=(extended_nonnegative const& first, extended_nonnegative const& second) {
        return !(second < first);
    }
    friend constexpr bool operator>=(extended_nonnegative const& first, extended_nonnegative const& second) {
        return !(first < second);
    }

private:
    // A sum or a product of nonnegative values: nonnegative, not checked again.
    constexpr extended_nonnegative(K const& amount, int) : value_(amount) {}

    constexpr bool is_zero() const { return !infinite_ && value_ == K(0); }

    K value_{};
    bool infinite_ = false;
};

} // namespace lever::measure_theory
