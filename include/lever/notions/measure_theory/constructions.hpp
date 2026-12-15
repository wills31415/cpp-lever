// Constructions of measures (design/decisions.md S20), each a measure again, σ-finite when its
// operands are, written as in measure theory:
//
//     namespace meas = lever::measure_theory;
//     auto const lambda = meas::lebesgue<rational>;
//     auto const mu = rational(1, 2) * lambda + meas::dirac(rational(0));       // ½λ + δ₀
//     auto const uniform = meas::restriction(lambda, interval<rational>(0, 1)); // λ restricted to [0, 1]
//     auto const image = meas::pushforward(lambda, meas::affine_map<rational>(3, 1));   // f#λ, f(x) = 3x + 1
//     image(interval<rational>(1, 4)) == 1;                                  // λ(f⁻¹[1, 4]) = λ([0, 1])
//
// - c * μ (scaled_measure): (cμ)(A) = c · μ(A), for a finite c ≥ 0 in the mass ring.
// - μ + ν (sum_measure): (μ + ν)(A) = μ(A) + ν(A), for measures on the same points with the same masses.
// - restriction(μ, B) (restricted_measure): μ restricted to the interval B, A ↦ μ(A ∩ B).
// - pushforward(μ, f) (pushforward_measure): the image measure f#μ, A ↦ μ(f⁻¹(A)), for a map f that
//   gives the preimage of an interval as an interval (f.preimage(A)): an affine bijection
//   affine_map<K>, x ↦ a·x + b with a ≠ 0 over an ordered field K (rational), whose preimages and
//   images are exact. f#λ = λ / |a| and f#δₓ = δ_f(x), which the tests check.
//
// Contracts: c ≥ 0 (through extended_nonnegative) and a ≠ 0, narrow (LEVER_PRE, never noexcept);
// every other function has a wide contract. Costs: a construction stores copies of its operands; μ(A)
// costs what its operands cost, plus O(1) operations on intervals and masses.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/measure_theory/measures.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>

namespace lever::measure_theory {

// cμ.
template <measure M>
class scaled_measure : public detail::points_of<M>, public additive_extension {
public:
    using set_type = typename M::set_type;
    using mass_type = typename M::mass_type;
    using additive_extension::operator();

    constexpr scaled_measure(mass_type const& scale, M const& measured) : factor_(scale), base_(measured) {}

    constexpr extended_nonnegative<mass_type> const& factor() const noexcept { return factor_; }
    constexpr M const& base() const noexcept { return base_; }

    constexpr extended_nonnegative<mass_type> operator()(set_type const& set) const { return factor_ * base_(set); }

private:
    extended_nonnegative<mass_type> factor_; // finite: every measure of the library stays σ-finite
    M base_;
};

template <measure M>
constexpr scaled_measure<M> operator*(typename M::mass_type const& factor, M const& base) {
    return scaled_measure<M>(factor, base);
}

// μ + ν.
template <measure M, measure N>
    requires std::same_as<typename M::set_type, typename N::set_type> &&
             std::same_as<typename M::mass_type, typename N::mass_type>
class sum_measure : public detail::points_of<M>, public additive_extension {
public:
    using set_type = typename M::set_type;
    using mass_type = typename M::mass_type;
    using additive_extension::operator();

    constexpr sum_measure(M const& left, N const& right) : first_(left), second_(right) {}

    constexpr M const& first() const noexcept { return first_; }
    constexpr N const& second() const noexcept { return second_; }

    constexpr extended_nonnegative<mass_type> operator()(set_type const& set) const { return first_(set) + second_(set); }

private:
    M first_;
    N second_;
};

template <measure M, measure N>
    requires std::same_as<typename M::set_type, typename N::set_type> &&
             std::same_as<typename M::mass_type, typename N::mass_type>
constexpr sum_measure<M, N> operator+(M const& first, N const& second) {
    return sum_measure<M, N>(first, second);
}

// μ restricted to B: A ↦ μ(A ∩ B).
template <measure M>
class restricted_measure : public detail::points_of<M>, public additive_extension {
public:
    using set_type = typename M::set_type;
    using mass_type = typename M::mass_type;
    using additive_extension::operator();

    constexpr restricted_measure(M const& measured, set_type const& restricted_to) : base_(measured), domain_(restricted_to) {}

    constexpr M const& base() const noexcept { return base_; }
    constexpr set_type const& domain() const noexcept { return domain_; }

    constexpr extended_nonnegative<mass_type> operator()(set_type const& set) const { return base_(set_type(intersection(set, domain_))); }

private:
    M base_;
    set_type domain_;
};

template <measure M>
constexpr restricted_measure<M> restriction(M const& base, typename M::set_type const& domain) {
    return restricted_measure<M>(base, domain);
}

namespace detail {

// The interval of the given sides (each infinite, excluded or included).
template <class K, class Low>
constexpr sets::interval<K> with_upper(Low const& low, bool upper_infinite, bool upper_open, K const& upper) {
    if (upper_infinite) {
        return sets::interval<K>(low, sets::infinity);
    }
    if (upper_open) {
        return sets::interval<K>(low, sets::open(upper));
    }
    return sets::interval<K>(low, upper);
}

template <class K>
constexpr sets::interval<K> from_sides(bool lower_infinite, bool lower_open, K const& lower, bool upper_infinite,
                                       bool upper_open, K const& upper) {
    if (lower_infinite) {
        return with_upper(-sets::infinity, upper_infinite, upper_open, upper);
    }
    if (lower_open) {
        return with_upper(sets::open(lower), upper_infinite, upper_open, upper);
    }
    return with_upper(lower, upper_infinite, upper_open, upper);
}

} // namespace detail

// x ↦ a·x + b over an ordered field K, a ≠ 0: a bijection of the line, increasing when a > 0.
template <ordered_field K>
class affine_map {
public:
    constexpr affine_map(K const& slope_value, K const& intercept_value)
        : slope_(slope_value), intercept_(intercept_value) {
        LEVER_PRE(!(slope_ == K(0)));
    }

    constexpr K const& slope() const noexcept { return slope_; }
    constexpr K const& intercept() const noexcept { return intercept_; }

    constexpr K operator()(K const& x) const { return K(K(slope_ * x) + intercept_); }

    // f(A) and f⁻¹(A), exactly.
    constexpr sets::interval<K> image(sets::interval<K> const& set) const { return transform(set, false); }
    constexpr sets::interval<K> preimage(sets::interval<K> const& set) const { return transform(set, true); }

private:
    // Written with if, not ?:, between values of K: the constant evaluation of MSVC's debug runtime
    // loses track of a temporary of a non-trivially destructible type in a conditional operator.
    constexpr K apply(K const& x, bool inverse) const {
        if (inverse) {
            return K(K(x - intercept_) / slope_);
        }
        return (*this)(x);
    }

    constexpr K side(sets::interval<K> const& set, bool lower_side, bool inverse) const {
        if (lower_side ? !set.bounded_below() : !set.bounded_above()) {
            return K(0);
        }
        if (lower_side) {
            return apply(set.lower(), inverse);
        }
        return apply(set.upper(), inverse);
    }

    constexpr sets::interval<K> transform(sets::interval<K> const& set, bool inverse) const {
        if (set.is_empty()) {
            return set;
        }
        bool const lower_infinite = !set.bounded_below();
        bool const upper_infinite = !set.bounded_above();
        K const lower = side(set, true, inverse);
        K const upper = side(set, false, inverse);
        if (K(0) < slope_) {
            return detail::from_sides(lower_infinite, set.lower_is_open(), lower, upper_infinite, set.upper_is_open(),
                                      upper);
        }
        return detail::from_sides(upper_infinite, set.upper_is_open(), upper, lower_infinite, set.lower_is_open(),
                                  lower);
    }

    K slope_;
    K intercept_;
};

// What a map must give for its image measure: the preimage of an interval of its codomain, an interval
// of its domain T.
template <class F, class T>
concept interval_preimage = requires(F const& f, sets::interval<T> const& set) {
    { f.preimage(set) } -> std::same_as<sets::interval<T>>;
};

// f#μ, for a measure on the line.
template <measure M, interval_preimage<typename M::value_type> F>
    requires std::same_as<typename M::set_type, sets::interval<typename M::value_type>>
class pushforward_measure : public additive_extension {
public:
    using value_type = typename M::value_type;
    using set_type = sets::interval<value_type>;
    using mass_type = typename M::mass_type;
    using additive_extension::operator();

    constexpr pushforward_measure(M const& measured, F const& through) : base_(measured), map_(through) {}

    constexpr M const& base() const noexcept { return base_; }
    constexpr F const& map() const noexcept { return map_; }

    constexpr extended_nonnegative<mass_type> operator()(sets::interval<value_type> const& set) const {
        return base_(map_.preimage(set));
    }

private:
    M base_;
    F map_;
};

template <measure M, interval_preimage<typename M::value_type> F>
    requires std::same_as<typename M::set_type, sets::interval<typename M::value_type>>
constexpr pushforward_measure<M, F> pushforward(M const& base, F const& map) {
    return pushforward_measure<M, F>(base, map);
}

} // namespace lever::measure_theory
