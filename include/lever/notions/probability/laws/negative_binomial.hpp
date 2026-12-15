// The negative binomial law of parameters r ∈ ℕ and p ∈ (0, 1]: the number of failures before the
// r-th success of independent Bernoulli trials,
//
//     P(X = k) = C(k + r − 1, k) p^r (1 − p)^k,   k ≥ 0,
//
// the convention of laws::geometric, which it extends: negative_binomial(1, p) is geometric(p), and
// negative_binomial(r, p) the law of the sum of r independent geometric variables (their convolution).
// r = 0 gives the Dirac mass at 0. Its mean is r (1 − p)/p, its variance r (1 − p)/p².
//
//   namespace laws = lever::probability::laws;
//   laws::negative_binomial<lever::rational> const nb({.successes = 3, .p = lever::rational(1, 2)});
//   nb.pmf(2);  nb.cdf(2);  nb.mean();    // 3/16, 1/2, 3
//
// Over an exact ordered field P only, for now (design/decisions.md S85): every function exact; a
// measure of measure_theory. r is a natural number there: p^r is then in the field. Over double, where
// r may be any positive real (the law of Pólya): not yet.
//
// Draws: exact, by inversion of F on the words of U.
//
// Contracts: r ≥ 0, 0 < p ≤ 1; quantile(u) for u in [0, 1), and u = 1 when the support is {0} (narrow,
// LEVER_PRE, never noexcept). Costs: pmf O(min(k, r − 1) + log r + log k) operations of P; cdf, ccdf,
// quantile and a draw O(k + log r) operations of P (the masses one from the other); the moments O(1).
#pragma once

#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/probability/laws/binomial.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class negative_binomial;

template <floating_real P, law_integer I>
class negative_binomial<P, I> {
    static_assert(!floating_real<P>, "lever::probability::laws::negative_binomial over double: not yet; over an exact "
                                     "field, negative_binomial<lever::rational> (design/decisions.md S85)");
};

template <exact_real P, law_integer I>
class negative_binomial<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        I successes = 1; // r
        P p = P(1) / P(2);
    };

    constexpr explicit negative_binomial(parameters q) : r_(q.successes), p_(q.p) {
        LEVER_PRE(q.successes >= 0 && P(0) < q.p && !(P(1) < q.p));
    }

    constexpr I successes() const noexcept { return r_; }
    constexpr P const& p() const noexcept { return p_; }
    constexpr sets::interval<I> support() const {
        return degenerate() ? sets::interval<I>(I(0), I(0)) : sets::interval<I>(I(0), sets::infinity);
    }

    constexpr P mean() const { return P(r_) * P(P(1) - p_) / p_; }
    constexpr P variance() const { return P(r_) * P(P(1) - p_) / P(p_ * p_); }

    // C(k + r − 1, k) p^r (1 − p)^k.
    constexpr P pmf(I k) const {
        if (k < 0) {
            return P(0);
        }
        if (r_ == 0) {
            return k == 0 ? P(1) : P(0);
        }
        auto const n = static_cast<std::uint64_t>(k) + static_cast<std::uint64_t>(r_) - 1;
        return combinatorics::binomial<P>(n, static_cast<std::uint64_t>(k)) * detail::power(p_, static_cast<std::uint64_t>(r_)) *
               detail::power(P(P(1) - p_), static_cast<std::uint64_t>(k));
    }
    constexpr P cdf(I k) const {
        if (k < 0) {
            return P(0);
        }
        if (degenerate()) {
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
    // The least k with F(k) ≥ u; quantile(0) = 0. u = 1 is refused when the support is unbounded (no
    // finite quantile).
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && (u < P(1) || (degenerate() && u == P(1))));
        if (degenerate() || u == P(0)) {
            return 0;
        }
        P cumulative(0);
        P mass = pmf(0);
        for (I k = 0;; ++k) {
            cumulative = cumulative + mass;
            if (!(cumulative < u)) {
                return k;
            }
            mass = next_mass(mass, k);
        }
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(negative_binomial const&, negative_binomial const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& u, approximate_t) const { return quantile(u); }
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    // The Dirac mass at 0: r = 0 (no success to wait for) or p = 1 (no failure).
    constexpr bool degenerate() const { return r_ == 0 || p_ == P(1); }

    // P(X = k + 1) from P(X = k): · (k + r)/(k + 1) · (1 − p).
    constexpr P next_mass(P const& mass, I k) const { return mass * P(k + r_) / P(k + 1) * P(P(1) - p_); }

    // Inversion: the least k with U < F(k), F accumulated mass by mass.
    template <class G>
    constexpr I sample(G& g) const {
        if (degenerate()) {
            return 0;
        }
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
            cumulative = cumulative + mass;
            return cumulative;
        }, g);
    }

    I r_;
    P p_;
};

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
