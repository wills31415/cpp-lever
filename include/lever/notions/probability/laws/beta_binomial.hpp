// The beta-binomial law of parameters n ∈ ℕ and α, β > 0: the number of successes among n trials whose
// probability of success is itself drawn from the beta law of parameters α and β,
//
//     P(X = k) = C(n, k) B(k + α, n − k + β) / B(α, β) = C(n, k) (α)ₖ (β)ₙ₋ₖ / (α + β)ₙ,   0 ≤ k ≤ n,
//
// (x)ₘ = x (x + 1) … (x + m − 1) the rising factorial: a rational function of α and β, so the law is
// exact over the rationals. α = β = 1 gives the uniform law on {0, …, n}. Its mean is n α/(α + β), its
// variance n α β (α + β + n) / ((α + β)² (α + β + 1)).
//
//   namespace laws = lever::probability::laws;
//   using lever::rational;
//   laws::beta_binomial<rational> const b({.trials = 4, .alpha = rational(1, 2), .beta = rational(3, 2)});
//   b.pmf(0);  b.mean();                 // 63/128, 1
//
// Over an exact ordered field P only, for now (design/decisions.md S85): every function exact; a
// measure of measure_theory. Over double: not yet.
//
// Draws: exact, by inversion of F on the words of U.
//
// Contracts: n ≥ 0, α > 0, β > 0; quantile(u) for u in [0, 1] (narrow, LEVER_PRE, never noexcept). Costs:
// pmf O(n) operations of P; cdf, ccdf, quantile and a draw O(n) operations of P (the masses one from
// the other); the moments O(1).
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
class beta_binomial;

template <floating_real P, law_integer I>
class beta_binomial<P, I> {
    static_assert(!floating_real<P>, "lever::probability::laws::beta_binomial over double: not yet; over an exact "
                                     "field, beta_binomial<lever::rational> (design/decisions.md S85)");
};

template <exact_real P, law_integer I>
class beta_binomial<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        I trials = 1;
        P alpha = P(1);
        P beta = P(1);
    };

    constexpr explicit beta_binomial(parameters q) : n_(q.trials), alpha_(q.alpha), beta_(q.beta) {
        LEVER_PRE(q.trials >= 0 && P(0) < q.alpha && P(0) < q.beta);
    }

    constexpr I trials() const noexcept { return n_; }
    constexpr P const& alpha() const noexcept { return alpha_; }
    constexpr P const& beta() const noexcept { return beta_; }
    constexpr sets::interval<I> support() const { return sets::interval<I>(I(0), n_); }

    constexpr P mean() const { return P(n_) * alpha_ / P(alpha_ + beta_); }
    constexpr P variance() const {
        P const s = alpha_ + beta_;
        return P(n_) * alpha_ * beta_ * P(s + P(n_)) / P(s * s * P(s + P(1)));
    }

    // C(n, k) (α)ₖ (β)ₙ₋ₖ / (α + β)ₙ.
    constexpr P pmf(I k) const {
        if (k < 0 || k > n_) {
            return P(0);
        }
        return combinatorics::binomial<P>(static_cast<std::uint64_t>(n_), static_cast<std::uint64_t>(k)) * rising(alpha_, k) *
               rising(beta_, static_cast<I>(n_ - k)) / rising(P(alpha_ + beta_), n_);
    }
    constexpr P cdf(I k) const {
        if (k < 0) {
            return P(0);
        }
        if (k >= n_) {
            return P(1);
        }
        P cumulative(0);
        P mass = pmf(0);
        for (I j = 0;; ++j) {
            cumulative = cumulative + mass;
            if (j == k) {
                return cumulative;
            }
            mass = next_mass(mass, j);
        }
    }
    constexpr P ccdf(I k) const { return P(1) - cdf(k); }
    // The least k with F(k) ≥ u; quantile(0) = 0.
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && !(P(1) < u));
        if (u == P(0)) {
            return 0;
        }
        P cumulative(0);
        P mass = pmf(0);
        for (I k = 0;; ++k) {
            cumulative = cumulative + mass;
            if (!(cumulative < u) || k == n_) {
                return k;
            }
            mass = next_mass(mass, k);
        }
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(beta_binomial const&, beta_binomial const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& u, approximate_t) const { return quantile(u); }
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    // (x)ₘ = x (x + 1) … (x + m − 1).
    static constexpr P rising(P const& x, I m) {
        P result(1);
        for (I j = 0; j < m; ++j) {
            result = result * P(x + P(j));
        }
        return result;
    }

    // P(X = k + 1) from P(X = k), k < n: · (n − k)/(k + 1) · (α + k)/(β + n − k − 1).
    constexpr P next_mass(P const& mass, I k) const {
        return mass * P(n_ - k) / P(k + 1) * P(alpha_ + P(k)) / P(beta_ + P(n_ - k - 1));
    }

    // Inversion: the least k with U < F(k), F accumulated mass by mass.
    template <class G>
    constexpr I sample(G& g) const {
        P cumulative(0);
        P mass = pmf(0);
        I k = 0;
        bool first = true;
        return probability::detail::invert(I(0), [&] {
            if (!first) {
                mass = next_mass(mass, k);
                ++k;
            }
            first = false;
            if (k == n_) {
                return P(1);
            }
            cumulative = cumulative + mass;
            return cumulative;
        }, g);
    }

    I n_;
    P alpha_;
    P beta_;
};

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
