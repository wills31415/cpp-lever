// Bernoulli's law of parameter p in [0, 1], on {0, 1}: P(X = 1) = p, P(X = 0) = 1 − p (the law of
// the indicator of an event of probability p; the values are the integers 0 and 1, so that it is a
// law on ℤ, the binomial law of one trial).
//
//   namespace laws = lever::probability::laws;
//   laws::bernoulli const coin({.p = 0.5});
//   coin.pmf(1); coin.cdf(0); coin.variance();
//   laws::bernoulli<lever::rational> const exact({.p = rational(1, 3)});
//
// Over double (charter §2.1; design/decisions.md S23):
//   mean p, pmf, cdf, ccdf (p or 1 − p)        correctly rounded (1 − p rounded once)
//   variance p (1 − p)                          correctly rounded (exactly, then rounded once)
//   entropy −p log p − (1 − p) log(1 − p)      |y − v| < 1 ulp(v) (in double-double, rounded once)
//   quantile(u)                                 exact: 0 when u ≤ 1 − p, 1 otherwise (u + p ≤ 1
//                                               decided exactly)
// Over an exact ordered field P: every function exact; a measure of measure_theory. Draws: exact;
// over double, bernoulli_trial(p) of random (one word, two with probability 2^−64…), over P, U < 1 − p
// decided exactly on the words of U (one word when the denominator of p is a power of two below 2^64).
//
// Contracts: 0 ≤ p ≤ 1; quantile(u) for u in [0, 1] (narrow, LEVER_PRE, never noexcept); quantile(0)
// is the least point of the support. Costs: O(1).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/random/bernoulli.hpp>
#include <lever/notions/sets/interval.hpp>

#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class bernoulli;

template <floating_real P, law_integer I>
class bernoulli<P, I> {
public:
    using real_type = P;
    using value_type = I;

    struct parameters {
        double p = 0.5;
    };

    constexpr explicit bernoulli(parameters q) : p_(q.p) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.p >= 0 && q.p <= 1);
    }

    constexpr double p() const noexcept { return p_; }
    // {0, 1}, or {0} for p = 0, {1} for p = 1.
    constexpr sets::interval<I> support() const { return sets::interval<I>(I(p_ == 1 ? 1 : 0), I(p_ == 0 ? 0 : 1)); }

    constexpr double mean() const noexcept { return p_; }
    constexpr double variance() const {
        using probability::detail::exact_value;
        exact_value const p = exact_value::of(p_);
        return (p * (exact_value::of(1) - p)).rounded();
    }
    // −p log p − (1 − p) log(1 − p): both terms in double-double (log(1 − p) by log1p of −p), summed,
    // rounded once.
    constexpr double entropy(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (p_ == 0 || p_ == 1) {
            return 0;
        }
        auto const [l_hi, l_lo] = xd::log_precise(p_);                  // log p < 0
        auto const [m_hi, m_lo] = xd::log1p_negative(-p_);              // log(1 − p) < 0
        auto const [q, q_error] = sd::two_sum(1.0, -p_);                // 1 − p, exactly
        auto const first = probability::detail::times({p_, 0.0}, {l_hi, l_lo});
        auto const [s_hi, s_lo] = xd::mul({q, q_error}, {m_hi, m_lo});
        auto const [t, t_error] = sd::two_sum(first.hi, s_hi);
        return -(t + (t_error + (first.lo + s_lo)));
    }

    constexpr double pmf(I k) const noexcept { return k == 1 ? p_ : k == 0 ? 1.0 - p_ : 0.0; }
    constexpr double log_pmf(I k) const noexcept {
        if (k == 1) {
            return p_ == 0 ? -probability::detail::infinity : probability::detail::sd::log_of(p_);
        }
        if (k == 0) {
            return p_ == 1 ? -probability::detail::infinity : probability::detail::sd::log1p_of(-p_);
        }
        return -probability::detail::infinity;
    }
    constexpr double cdf(I k) const noexcept { return k < 0 ? 0.0 : k >= 1 ? 1.0 : 1.0 - p_; }
    constexpr double ccdf(I k) const noexcept { return k < 0 ? 1.0 : k >= 1 ? 0.0 : p_; }
    // The least k with F(k) ≥ u: 0 when u ≤ 1 − p, that is u + p ≤ 1, decided on the exact sum.
    constexpr I quantile(double u) const {
        LEVER_PRE(u >= 0 && u <= 1);
        if (u == 0) {
            return support().lower();
        }
        auto const [s, s_error] = probability::detail::sd::two_sum(u, p_);
        return s < 1 || (s == 1 && s_error <= 0) ? I(0) : I(1);
    }

    friend constexpr bool operator==(bernoulli const&, bernoulli const&) = default;


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class entropy_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void entropy(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double pmf(I k, approximate_t) const { return pmf(k); }
    constexpr double log_pmf(I k, approximate_t) const { return log_pmf(k); }
    constexpr double cdf(I k, approximate_t) const { return cdf(k); }
    constexpr double ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(double u, approximate_t) const { return quantile(u); }

private:
    friend struct probability::detail::law_access;

    template <class G>
    constexpr I sample(G& g) const {
        return random::bernoulli_trial(p_, g) ? I(1) : I(0);
    }

    double p_;
};

template <exact_real P, law_integer I>
class bernoulli<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        P p = P(1) / P(2);
    };

    constexpr explicit bernoulli(parameters q) : p_(q.p) { LEVER_PRE(!(q.p < P(0)) && !(P(1) < q.p)); }

    constexpr P const& p() const noexcept { return p_; }
    constexpr sets::interval<I> support() const { return sets::interval<I>(I(p_ == P(1) ? 1 : 0), I(p_ == P(0) ? 0 : 1)); }

    constexpr P mean() const { return p_; }
    constexpr P variance() const { return p_ * P(P(1) - p_); }

    // (Written with if, not ?: between values of P: MSVC's debug runtime refuses the latter in constant
    // evaluation, C2131.)
    constexpr P pmf(I k) const {
        if (k == 1) {
            return p_;
        }
        if (k == 0) {
            return P(1) - p_;
        }
        return P(0);
    }
    constexpr P cdf(I k) const {
        if (k < 0) {
            return P(0);
        }
        if (k >= 1) {
            return P(1);
        }
        return P(1) - p_;
    }
    constexpr P ccdf(I k) const { return P(1) - cdf(k); }
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && !(P(1) < u));
        if (u == P(0)) {
            return support().lower();
        }
        return u <= P(1) - p_ ? I(0) : I(1);
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(bernoulli const&, bernoulli const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& u, approximate_t) const { return quantile(u); }

    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    // Inversion: 0 when U < 1 − p, 1 otherwise.
    template <class G>
    constexpr I sample(G& g) const {
        P const failure = P(1) - p_;
        bool first = true;
        return probability::detail::invert(I(0), [&] {
            if (first) {
                first = false;
                return failure;
            }
            return P(1);
        }, g);
    }

    P p_;
};

// The law over double by default: laws::bernoulli({…}).
bernoulli(bernoulli<>::parameters) -> bernoulli<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
