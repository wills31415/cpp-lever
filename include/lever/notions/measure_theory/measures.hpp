// The measures of the line (design/decisions.md S20): Lebesgue's, counting, Dirac's. Each is σ-finite,
// hence determined by its values on the intervals (<lever/notions/measure_theory/measure.hpp>), and exact:
// its masses are values of an exact ring.
//
//     namespace meas = lever::measure_theory;
//     using lever::rational;
//     using lever::sets::interval;
//     meas::lebesgue<rational>(interval<rational>(sets::open(-1), rational(1, 2)))   // 3/2
//     meas::lebesgue<rational>(interval<rational>(0, sets::infinity))                // +∞
//     meas::counting_measure<lever::integer>{}(interval<lever::integer>(sets::open(0), 10))   // 10
//     meas::counting_measure<int, lever::integer>{}(interval<int>(-3, 3))           // 7
//     meas::dirac(rational(1, 3))(interval<rational>(0, 1))                          // 1
//
// - lebesgue_measure<K>: λ, on the real line, for an ordered field K of bounds (rational): λ(I) is the
//   length sup I − inf I of a bounded interval, +∞ for an unbounded one, 0 for the empty set
//   (Folland, Real Analysis, 2nd ed., 1999, §1.5). A floating-point type is no field: its intervals
//   are measured over the rationals they denote (sets::interval<rational>(rational(a), rational(b))).
// - counting_measure<Z, K = Z>: c, on ℤ, for a type Z of integers (sets::discrete_order): c(I) is the
//   number of integers in I, b − a + 1 for I = [a, b], +∞ when I is unbounded. The count is a value of
//   K, an exact ring (lever::integer): counting_measure<int> is refused, counting_measure<int,
//   lever::integer> counts the ints exactly.
// - dirac_measure<T, K = T>: δₓ, a unit mass at the point x: δₓ(I) = 1 if x ∈ I, 0 otherwise; its
//   masses in the exact ring K. dirac(x) for dirac_measure<T>.
//
// Contracts: the point of a Dirac measure is a point of the line (not a NaN, not ±∞, for a
// floating-point T): narrow, LEVER_PRE. Every other function has a wide contract. Costs: O(1)
// comparisons and operations of the types.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/sets/discrete.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>

namespace lever::measure_theory {

// The fields of bounds of Lebesgue's measure: ordered fields (rational).
template <class K>
concept ordered_field = field<K> && std::totally_ordered<K> && sets::interval_bound<K>;

template <ordered_field K>
struct lebesgue_measure : additive_extension {
    using value_type = K;
    using set_type = sets::interval<K>;
    using mass_type = K;
    using additive_extension::operator();

    constexpr extended_nonnegative<K> operator()(sets::interval<K> const& set) const {
        if (set.is_empty()) {
            return {};
        }
        if (!set.bounded_below() || !set.bounded_above()) {
            return sets::infinity;
        }
        return extended_nonnegative<K>(K(set.upper() - set.lower()));
    }
};

// λ on the line with bounds of type K: lebesgue<rational>(I).
template <ordered_field K>
inline constexpr lebesgue_measure<K> lebesgue{};

template <class Z, class K = Z>
    requires sets::interval_bound<Z> && sets::discrete_order_v<Z> && mass_ring<K> &&
             std::constructible_from<K, Z const&>
struct counting_measure : additive_extension {
    using value_type = Z;
    using set_type = sets::interval<Z>;
    using mass_type = K;
    using additive_extension::operator();

    constexpr extended_nonnegative<K> operator()(sets::interval<Z> const& set) const {
        if (set.is_empty()) {
            return {};
        }
        if (!set.bounded_below() || !set.bounded_above()) {
            return sets::infinity;
        }
        return extended_nonnegative<K>(K(K(K(set.upper()) - K(set.lower())) + K(1))); // closed bounds in ℤ
    }
};

template <class T, class K = T>
    requires sets::interval_bound<T> && mass_ring<K>
class dirac_measure : public additive_extension {
public:
    using value_type = T;
    using set_type = sets::interval<T>;
    using mass_type = K;
    using additive_extension::operator();

    constexpr explicit dirac_measure(T const& location) : point_(location) {
        if constexpr (std::floating_point<T>) {
            LEVER_PRE(sets::detail::finite(point_));
        }
    }

    constexpr T const& point() const noexcept { return point_; }

    constexpr extended_nonnegative<K> operator()(sets::interval<T> const& set) const {
        return set.contains(point_) ? extended_nonnegative<K>(K(1)) : extended_nonnegative<K>();
    }

private:
    T point_;
};

// δₓ with masses in the type of x (an exact ring: rational, integer).
template <class T>
    requires sets::interval_bound<T> && mass_ring<T>
constexpr dirac_measure<T> dirac(T const& point) {
    return dirac_measure<T>(point);
}

} // namespace lever::measure_theory
