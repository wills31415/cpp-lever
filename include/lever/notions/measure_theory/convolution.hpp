// The convolution of measures (design/decisions.md S83): μ ∗ ν, the image of μ ⊗ ν by (x, y) ↦ x + y —
// for laws, the law of X + Y for X and Y independent.
//
//     namespace meas = lever::measure_theory;
//     auto const two_dice = meas::convolution(die, die);       // the law of the sum of two dice
//     two_dice(sets::interval<std::int64_t>(7, 7));             // 1/6, exactly
//     meas::convolution(binomial, geometric);                  // the law of B + G
//     meas::convolution(mu, meas::dirac(rational(1, 2)));      // μ shifted by 1/2: A ↦ μ(A − 1/2)
//
// The set {(x, y) : x + y ∈ A} is no rectangle: the masses of μ ⊗ ν on the rectangles do not give it
// in general. Two cases are exact here:
//
// - Measures on ℤ (the points of a type of integers), finite, whose support is bounded below — the
//   exact discrete laws: Bernoulli, binomial, geometric, discrete uniform, and the finite sums of
//   Dirac masses and of counting measures restricted to bounded intervals. Such a measure is the sum
//   of its masses of points, μ({k}) = μ([k, k]), and
//
//       (μ ∗ ν)(A) = Σᵢ μ({i}) ν(A − i)        (A − i = {a − i : a ∈ A})
//
//   a finite sum when A is bounded above: i goes from the lowest point of μ to the upper bound of A
//   less the lowest point of ν. When A is not bounded above, (μ ∗ ν)(A) = μ(ℤ) ν(ℤ) − (μ ∗ ν)(ℤ ∖ A),
//   the complement being bounded above. The lowest point of the support of each is found at the
//   construction, from 0 outwards on μ(]−∞, k]): about 2 log₂ of its distance to 0 masses.
// - The convolution with a Dirac mass, on the line of an ordered field (rational): μ ∗ δₐ is μ shifted
//   by a, the image of μ by x ↦ x + a (pushforward by an affine_map).
//
// Contracts: on ℤ, both measures finite (lever::outside_domain otherwise, checked at the
// construction), their supports bounded below — checked for a machine integer (a mass below the
// least value of the type is refused); for an unbounded type of integers (lever::integer) the
// search would not end: a precondition, which every finite measure of the library keeps —, and the
// sum of their lowest points a value of the type. Costs: (μ ∗ ν)(A) asks, for A = [a, b], b − l + 1
// masses of points of μ and as many masses of intervals of ν, l the sum of the lowest points; an
// unbounded A as many, for its complement. The lowest points are found from 0 outwards, so that only
// points near the supports are asked. The other densities — piecewise polynomial, closed under
// convolution — are not yet here.
#pragma once

#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/measure_theory/constructions.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/measure_theory/measures.hpp>
#include <lever/notions/sets/discrete.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace lever::measure_theory {

namespace detail {

// A measure on ℤ: its sets are the intervals of a type of integers.
template <class M>
concept on_integers = measure<M> && requires { typename M::value_type; } &&
                      std::same_as<typename M::set_type, sets::interval<typename M::value_type>> &&
                      sets::discrete_order_v<typename M::value_type>;

// z − i, or the side beyond the type when it leaves it (for a machine integer): `below` tells which.
template <class Z>
struct shifted {
    Z value{};
    bool below = false; // beyond the least value of Z
    bool above = false; // beyond the largest value of Z
};
template <class Z>
constexpr shifted<Z> minus(Z const& z, Z const& i) {
    if constexpr (std::integral<Z>) {
        if (i > Z(0) && z < static_cast<Z>(std::numeric_limits<Z>::min() + i)) {
            return {Z{}, true, false};
        }
        if (i < Z(0) && z > static_cast<Z>(std::numeric_limits<Z>::max() + i)) {
            return {Z{}, false, true};
        }
    }
    return {static_cast<Z>(z - i), false, false};
}

// The least k with μ(]−∞, k]) > 0, for a finite measure of positive mass on ℤ whose support is
// bounded below.
template <class M>
constexpr typename M::value_type lowest_point(M const& mu) {
    using Z = typename M::value_type;
    using set = sets::interval<Z>;
    mass_t<M> const none{};
    auto const reached = [&](Z const& k) { return none < mu(set(-sets::infinity, k)); };
    if constexpr (std::integral<Z>) {
        // From 0 outwards, doubling the step, then a bisection: only points near the support are asked
        // (the mass of a law at a huge point may be very costly, (1 − p)^k exactly).
        using U = std::make_unsigned_t<Z>;
        constexpr Z least = std::numeric_limits<Z>::min(), largest = std::numeric_limits<Z>::max();
        auto const distance = [](Z from, Z to) { return static_cast<U>(static_cast<U>(to) - static_cast<U>(from)); };   // from ≤ to
        auto const at = [](U offset, bool downwards) {
            return static_cast<Z>(downwards ? static_cast<U>(static_cast<U>(0) - offset) : offset);
        };
        Z low{}, high{}; // not reached at low, reached at high
        bool const down = reached(Z(0));
        U const room = down ? distance(least, Z(0)) : distance(Z(0), largest);
        U step = 1;
        Z previous = Z(0);
        for (;;) {
            if (step > room) { // beyond the type
                if (down) {
                    if (!reached(least)) {
                        low = least;
                        high = previous;
                        break;
                    }
                    if (none < mu(set(-sets::infinity, sets::open(least)))) {
                        throw outside_domain("lever::measure_theory::convolution: the support of a measure on ℤ is bounded below within its type");
                    }
                    return least;
                }
                if (!reached(largest)) {
                    throw outside_domain("lever::measure_theory::convolution: the mass of a measure on ℤ is on the values of its type");
                }
                low = previous;
                high = largest;
                break;
            }
            Z const candidate = at(step, down);
            if (down ? !reached(candidate) : reached(candidate)) {
                low = down ? candidate : previous;
                high = down ? previous : candidate;
                break;
            }
            previous = candidate;
            // Doubled, or past the end of the type (where the end itself is asked) when it would overflow.
            step = step > static_cast<U>(std::numeric_limits<U>::max() / 2) ? static_cast<U>(room + 1) : static_cast<U>(step * 2);
        }
        while (distance(low, high) > 1) {
            Z const middle = static_cast<Z>(static_cast<U>(static_cast<U>(low) + distance(low, high) / 2));
            if (reached(middle)) {
                high = middle;
            } else {
                low = middle;
            }
        }
        return high;
    } else {
        // An unbounded type: a point not reached, by doubling the step downwards (or upwards from a point
        // not reached), then the powers of two from it.
        Z const origin(0);
        Z step(1);
        Z low = origin;
        if (reached(origin)) {
            for (low = static_cast<Z>(origin - step); reached(low); low = static_cast<Z>(origin - step)) step = static_cast<Z>(step + step);
        } else {
            while (!reached(static_cast<Z>(origin + step))) step = static_cast<Z>(step + step);
        }
        // low is not reached and low + step is reached (step: the last power of two of the search, or
        // more): lift low by the powers of two below step, the largest first.
        Z powers[256];
        int kept = 0;
        for (Z power(1); !(step < power) && kept < 256; power = static_cast<Z>(power + power)) powers[kept++] = power;
        while (kept-- > 0) {
            Z const candidate = static_cast<Z>(low + powers[kept]);
            if (!reached(candidate)) {
                low = candidate;
            }
        }
        return static_cast<Z>(low + Z(1));
    }
}

} // namespace detail

// μ ∗ ν for two finite measures on ℤ whose supports are bounded below.
template <detail::on_integers M, detail::on_integers N>
    requires std::same_as<typename M::value_type, typename N::value_type> &&
             std::same_as<typename M::mass_type, typename N::mass_type>
class convolution_measure : public additive_extension {
public:
    using value_type = typename M::value_type;
    using set_type = sets::interval<value_type>;
    using mass_type = typename M::mass_type;
    using additive_extension::operator();

    constexpr convolution_measure(M const& left, N const& right) : first_(left), second_(right) {
        extended_nonnegative<mass_type> const total_first = total_mass(first_), total_second = total_mass(second_);
        if (!total_first.is_finite() || !total_second.is_finite()) {
            throw outside_domain("lever::measure_theory::convolution: the measures on ℤ are finite");
        }
        total_ = total_first * total_second;
        if (total_ == extended_nonnegative<mass_type>()) {
            return; // the zero measure: no lowest point
        }
        lowest_first_ = detail::lowest_point(first_);
        lowest_second_ = detail::lowest_point(second_);
        detail::shifted<value_type> const lowest_sum = detail::minus(lowest_first_, static_cast<value_type>(value_type(0) - lowest_second_));
        if constexpr (std::integral<value_type>) {
            if (lowest_sum.below || lowest_sum.above || (lowest_second_ == std::numeric_limits<value_type>::min() && std::is_signed_v<value_type>)) {
                throw outside_domain("lever::measure_theory::convolution: the sum of the lowest points is a value of the type");
            }
        }
        lowest_ = lowest_sum.value;
    }

    constexpr M const& first() const noexcept { return first_; }
    constexpr N const& second() const noexcept { return second_; }

    constexpr extended_nonnegative<mass_type> operator()(set_type const& set) const {
        if (set.is_empty() || total_ == extended_nonnegative<mass_type>()) {
            return {};
        }
        if (!set.bounded_above()) {
            // μ(ℤ) ν(ℤ) less the mass of the complement, bounded above.
            if (!set.bounded_below() || !(lowest_ < set.lower())) {
                return total_;
            }
            mass_type const below = up_to(static_cast<value_type>(set.lower() - value_type(1)), lowest_);
            return extended_nonnegative<mass_type>(static_cast<mass_type>(total_.value() - below));
        }
        value_type const upper = set.upper();
        if (upper < lowest_) {
            return {};
        }
        value_type const lower = set.bounded_below() && lowest_ < set.lower() ? set.lower() : lowest_;
        return extended_nonnegative<mass_type>(sum_over(lower, upper));
    }

private:
    // (μ ∗ ν)(]−∞, upper]), lowest_ ≤ upper.
    constexpr mass_type up_to(value_type const& upper, value_type const& lower) const { return sum_over(lower, upper); }

    // (μ ∗ ν)([lower, upper]) = Σᵢ μ({i}) ν([lower − i, upper − i]), i from the lowest point of μ to
    // upper less the lowest point of ν.
    constexpr mass_type sum_over(value_type const& lower, value_type const& upper) const {
        detail::shifted<value_type> const last = detail::minus(upper, lowest_second_);
        value_type const end = last.above ? std::numeric_limits<value_type>::max() : last.value;
        mass_type total(0);
        for (value_type i = lowest_first_;; i = static_cast<value_type>(i + value_type(1))) {
            extended_nonnegative<mass_type> const at = first_(set_type(i, i));
            if (!(at == extended_nonnegative<mass_type>())) {
                detail::shifted<value_type> const from = detail::minus(lower, i), to = detail::minus(upper, i);
                set_type const moved = to.below ? set_type()
                                       : from.below
                                           ? (to.above ? set_type::entire() : set_type(-sets::infinity, to.value))
                                           : (to.above ? set_type(from.value, sets::infinity) : set_type(from.value, to.value));
                extended_nonnegative<mass_type> const part = at * second_(moved);
                total = static_cast<mass_type>(total + part.value());
            }
            if (i == end) {
                break;
            }
        }
        return total;
    }

    M first_;
    N second_;
    extended_nonnegative<mass_type> total_{};
    value_type lowest_first_{}, lowest_second_{}, lowest_{};
};

namespace detail {

template <class M>
inline constexpr bool is_dirac = false;
template <class T, class K>
inline constexpr bool is_dirac<dirac_measure<T, K>> = true;

// A measure on the line of an ordered field.
template <class M>
concept on_a_field = measure<M> && requires { typename M::value_type; } && ordered_field<typename M::value_type> &&
                     std::same_as<typename M::set_type, sets::interval<typename M::value_type>>;

} // namespace detail

// μ ∗ ν on ℤ.
template <detail::on_integers M, detail::on_integers N>
    requires std::same_as<typename M::value_type, typename N::value_type> &&
             std::same_as<typename M::mass_type, typename N::mass_type>
constexpr convolution_measure<M, N> convolution(M const& first, N const& second) {
    return convolution_measure<M, N>(first, second);
}

// μ ∗ δₐ on the line of an ordered field: μ shifted by a, A ↦ μ(A − a).
template <detail::on_a_field M, class K>
    requires std::same_as<typename M::value_type, typename dirac_measure<typename M::value_type, K>::value_type> &&
             std::same_as<typename M::mass_type, K>
constexpr auto convolution(M const& mu, dirac_measure<typename M::value_type, K> const& delta) {
    using T = typename M::value_type;
    return pushforward(mu, affine_map<T>(T(1), delta.point()));
}
template <detail::on_a_field M, class K>
    requires(!detail::is_dirac<M>) && std::same_as<typename M::mass_type, K>
constexpr auto convolution(dirac_measure<typename M::value_type, K> const& delta, M const& mu) {
    return convolution(mu, delta);
}

} // namespace lever::measure_theory
