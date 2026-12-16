// The categorical law of probabilities p₀, …, pₖ₋₁ (each ≥ 0, of sum 1): P(X = i) = pᵢ on {0, …, k − 1},
// the indices of the library (the index of a ball drawn from an urn of k colours; a die whose faces are
// numbered 0 to 5). Its mean is Σ i pᵢ, its variance Σ i² pᵢ − (Σ i pᵢ)². Its parameters are named
// by words, as those of every law: the probabilities themselves, or weights w₀, …, wₖ₋₁ that it is
// proportional to, pᵢ = wᵢ / Σ wⱼ (an urn by its numbers of balls).
//
//   namespace laws = lever::probability::laws;
//   using lever::rational;
//   laws::categorical<rational> const urn({.weights = {3, 5, 2}});   // 3 red, 5 blue, 2 green balls
//   urn.pmf(1);  urn.cdf(1);  urn.mean();                            // 1/2, 4/5, 9/10
//   laws::categorical<rational> const coin({.probabilities = {rational(1, 3), rational(2, 3)}});
//
// The law of a finite number of points that the literature names by its probabilities; any other law of
// finite support is a construction of measures, a mixture of Dirac masses (design/decisions.md S86).
// Over an exact ordered field P only, for now (S87): every function exact; a measure of
// measure_theory. Over double: not yet.
//
// Draws: exact, by inversion of F on the words of U.
//
// Contracts (narrow, LEVER_PRE, checked once at construction): k ≥ 1; each pᵢ ≥ 0 and Σ pᵢ = 1 (a sum
// other than 1 is an error of the caller, never normalized); each wᵢ ≥ 0 and Σ wᵢ > 0; quantile(u)
// for u in [0, 1]. Costs: the construction O(k) operations of P (the distribution function is kept);
// pmf, cdf, ccdf O(1); quantile O(log k) comparisons; a draw O(i) comparisons of U with F, i the value
// drawn; the moments O(k).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::detail {

// An owned copy of a finite sequence of P, from a braced list or from anything that gives data() and
// size(): the parameters of a law own their values, which the law keeps.
template <class P>
struct finite_sequence {
    constexpr finite_sequence(std::initializer_list<P> list) : values(list.size()) {
        std::size_t i = 0;
        for (P const& v : list) values.data()[i++] = v;
    }
    template <class C>
        requires(!std::same_as<C, finite_sequence> && requires(C const& c) {
            { c.data() } -> std::convertible_to<P const*>;
            { c.size() } -> std::convertible_to<std::size_t>;
        })
    constexpr finite_sequence(C const& sequence) : values(static_cast<std::size_t>(sequence.size())) {
        P const* const from = sequence.data();
        for (std::size_t i = 0; i < values.size(); ++i) values.data()[i] = from[i];
    }

    lever::detail::buffer<P> values;
};

} // namespace lever::probability::detail

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class categorical;

template <floating_real P, law_integer I>
class categorical<P, I> {
    static_assert(!floating_real<P>, "lever::probability::laws::categorical over double: not yet; over an exact "
                                     "field, categorical<lever::rational> (design/decisions.md S87)");
};

template <exact_real P, law_integer I>
class categorical<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    // The probabilities p₀, …, pₖ₋₁, or the weights w₀, …, wₖ₋₁: a braced list, or anything that gives
    // data() and size(); copied once, then kept as the distribution function.
    struct by_probabilities {
        probability::detail::finite_sequence<P> probabilities;
    };
    struct by_weights {
        probability::detail::finite_sequence<P> weights;
    };

    constexpr explicit categorical(by_probabilities q) : cumulative_(static_cast<lever::detail::buffer<P>&&>(q.probabilities.values)) {
        accumulate();
        LEVER_PRE(cumulative_.data()[size() - 1] == P(1));
        find_support();
    }
    constexpr explicit categorical(by_weights q) : cumulative_(static_cast<lever::detail::buffer<P>&&>(q.weights.values)) {
        accumulate();
        P const total = cumulative_.data()[size() - 1];
        LEVER_PRE(P(0) < total);
        for (std::size_t i = 0; i < size(); ++i) cumulative_.data()[i] = cumulative_.data()[i] / total;
        find_support();
    }

    // k, the number of categories.
    constexpr std::size_t size() const noexcept { return cumulative_.size(); }
    // The least and the greatest category of positive probability.
    constexpr sets::interval<I> support() const { return sets::interval<I>(least_, most_); }

    constexpr P mean() const {
        P total(0);
        for (std::size_t i = 0; i < size(); ++i) total = total + P(static_cast<I>(i)) * mass(i);
        return total;
    }
    constexpr P variance() const {
        P second(0);
        for (std::size_t i = 0; i < size(); ++i) second = second + P(static_cast<I>(i)) * P(static_cast<I>(i)) * mass(i);
        P const m = mean();
        return second - m * m;
    }

    constexpr P pmf(I k) const {
        if (k < 0 || static_cast<std::size_t>(k) >= size()) {
            return P(0);
        }
        return mass(static_cast<std::size_t>(k));
    }
    constexpr P cdf(I k) const {
        if (k < 0) {
            return P(0);
        }
        if (static_cast<std::size_t>(k) >= size()) {
            return P(1);
        }
        return cumulative_.data()[k];
    }
    constexpr P ccdf(I k) const { return P(1) - cdf(k); }
    // The least k with F(k) ≥ u; quantile(0) is the least point of the support.
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && !(P(1) < u));
        if (u == P(0)) {
            return least_;
        }
        std::size_t low = 0, high = size() - 1; // F(high) = 1 ≥ u
        while (low < high) {
            std::size_t const middle = low + (high - low) / 2;
            if (cumulative_.data()[middle] < u) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        return static_cast<I>(low);
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(categorical const& a, categorical const& b) {
        if (a.size() != b.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (!(a.cumulative_.data()[i] == b.cumulative_.data()[i])) {
                return false;
            }
        }
        return true;
    }

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& u, approximate_t) const { return quantile(u); }
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    // pᵢ, from the distribution function kept.
    constexpr P mass(std::size_t i) const {
        return i == 0 ? cumulative_.data()[0] : P(cumulative_.data()[i] - cumulative_.data()[i - 1]);
    }

    // F(i) = p₀ + … + pᵢ in place, k ≥ 1 and each pᵢ ≥ 0.
    constexpr void accumulate() {
        LEVER_PRE(size() >= 1);
        for (std::size_t i = 0; i < size(); ++i) {
            LEVER_PRE(!(cumulative_.data()[i] < P(0)));
            if (i > 0) {
                cumulative_.data()[i] = cumulative_.data()[i - 1] + cumulative_.data()[i];
            }
        }
    }

    // The support, from the first and the last positive probability.
    constexpr void find_support() {
        std::size_t first = 0;
        while (mass(first) == P(0)) {
            ++first;
        }
        std::size_t last = size() - 1;
        while (mass(last) == P(0)) {
            --last;
        }
        least_ = static_cast<I>(first);
        most_ = static_cast<I>(last);
    }

    // Inversion: the least k with U < F(k).
    template <class G>
    constexpr I sample(G& g) const {
        std::size_t k = 0;
        return probability::detail::invert(I(0), [&] { return cumulative_.data()[k++]; }, g);
    }

    lever::detail::buffer<P> cumulative_;
    I least_ = 0;
    I most_ = 0;
};

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
