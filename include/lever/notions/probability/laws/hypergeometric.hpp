// The hypergeometric law: the number of marked elements among n draws without replacement from a
// population of N elements, K of which are marked,
//
//     P(X = k) = C(K, k) C(N − K, n − k) / C(N, n),   max(0, n − (N − K)) ≤ k ≤ min(n, K)
//
// (the hearts in a hand of 5 cards: N = 52, K = 13, n = 5; the marked fish among n caught again).
// Its mean is n K/N, its variance n (K/N) ((N − K)/N) (N − n)/(N − 1). K is named marked, not successes:
// the successes are what X counts (design/decisions.md S85).
//
//   namespace laws = lever::probability::laws;
//   laws::hypergeometric<lever::rational> const hearts({.population = 52, .marked = 13, .draws = 5});
//   hearts.pmf(2);                       // 9139/33320
//   hearts.cdf(2);  hearts.mean();       // 30229/33320, 5/4
//
// Over an exact ordered field P only, for now (design/decisions.md S85): every function exact; a
// measure of measure_theory; the masses are those of combinatorics' binomial coefficients, given in P.
// Over double: not yet.
//
// Draws: exact, by inversion of F on the words of U, from the least point of the support.
//
// Contracts: 0 ≤ K ≤ N and 0 ≤ n ≤ N; quantile(u) for u in [0, 1] (narrow, LEVER_PRE, never noexcept).
// Costs: pmf, the moments O(min(k, n − k) + min(n, N − n)) operations of P (binomial coefficients);
// cdf, ccdf, quantile and a draw O(k − least point) operations of P (the masses one from the other).
#pragma once

#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/interval.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class hypergeometric;

template <floating_real P, law_integer I>
class hypergeometric<P, I> {
    static_assert(!floating_real<P>, "lever::probability::laws::hypergeometric over double: not yet; over an exact "
                                     "field, hypergeometric<lever::rational> (design/decisions.md S85)");
};

template <exact_real P, law_integer I>
class hypergeometric<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        I population = 0; // N
        I marked = 0;     // K
        I draws = 0;      // n
    };

    constexpr explicit hypergeometric(parameters q) : n_(q.population), k_(q.marked), draws_(q.draws) {
        LEVER_PRE(q.marked >= 0 && q.marked <= q.population && q.draws >= 0 && q.draws <= q.population);
    }

    constexpr I population() const noexcept { return n_; }
    constexpr I marked() const noexcept { return k_; }
    constexpr I draws() const noexcept { return draws_; }
    constexpr sets::interval<I> support() const { return sets::interval<I>(least(), most()); }

    constexpr P mean() const {
        if (n_ == 0) {
            return P(0);
        }
        return P(draws_) * P(k_) / P(n_);
    }
    constexpr P variance() const {
        if (n_ <= 1) {
            return P(0);
        }
        return P(draws_) * P(k_) * P(n_ - k_) * P(n_ - draws_) / P(P(n_) * P(n_) * P(n_ - 1));
    }

    // C(K, k) C(N − K, n − k) / C(N, n).
    constexpr P pmf(I k) const {
        if (k < least() || k > most()) {
            return P(0);
        }
        return choose(k_, k) * choose(n_ - k_, draws_ - k) / choose(n_, draws_);
    }
    constexpr P cdf(I k) const {
        if (k < least()) {
            return P(0);
        }
        if (k >= most()) {
            return P(1);
        }
        P cumulative(0);
        P mass = pmf(least());
        for (I j = least();; ++j) {
            cumulative = cumulative + mass;
            if (j == k) {
                return cumulative;
            }
            mass = next_mass(mass, j);
        }
    }
    constexpr P ccdf(I k) const { return P(1) - cdf(k); }
    // The least k with F(k) ≥ u; quantile(0) is the least point of the support.
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && !(P(1) < u));
        if (u == P(0)) {
            return least();
        }
        P cumulative(0);
        P mass = pmf(least());
        for (I k = least();; ++k) {
            cumulative = cumulative + mass;
            if (!(cumulative < u) || k == most()) {
                return k;
            }
            mass = next_mass(mass, k);
        }
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(hypergeometric const&, hypergeometric const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& u, approximate_t) const { return quantile(u); }
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    constexpr I least() const noexcept { return draws_ - (n_ - k_) > 0 ? draws_ - (n_ - k_) : I(0); }
    constexpr I most() const noexcept { return draws_ < k_ ? draws_ : k_; }

    static constexpr P choose(I n, I k) {
        return combinatorics::binomial<P>(static_cast<std::uint64_t>(n), static_cast<std::uint64_t>(k));
    }

    // P(X = k + 1) from P(X = k), k < most(): · (K − k)(n − k) / ((k + 1)(N − K − n + k + 1)).
    constexpr P next_mass(P const& mass, I k) const {
        return mass * P(k_ - k) * P(draws_ - k) / P(P(k + 1) * P(n_ - k_ - draws_ + k + 1));
    }

    // Inversion: the least k with U < F(k), F accumulated mass by mass from the least point.
    template <class G>
    constexpr I sample(G& g) const {
        P cumulative(0);
        P mass = pmf(least());
        I k = least();
        bool first = true;
        return probability::detail::invert(least(), [&] {
            if (!first) {
                mass = next_mass(mass, k);
                ++k;
            }
            first = false;
            if (k == most()) {
                return P(1);
            }
            cumulative = cumulative + mass;
            return cumulative;
        }, g);
    }

    I n_;
    I k_;
    I draws_;
};

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
