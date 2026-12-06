// The geometric law of parameter p in (0, 1]: the number of failures before the first success of
// independent Bernoulli trials, P(X = k) = p (1 − p)^k, k ≥ 0 (the convention of
// std::geometric_distribution and R; the number of trials is X + 1).
//
//   namespace laws = lever::probability::laws;
//   laws::geometric const g({.p = 0.2});
//   g.pmf(3); g.cdf(3); g.quantile(0.5); g.mean();
//   laws::geometric<lever::rational> const exact({.p = rational(1, 6)});
//
// Over double (charter §2.1; design/decisions.md S23):
//   mean (1 − p)/p, variance (1 − p)/p²,        correctly rounded (exactly, then rounded once)
//   excess_kurtosis 6 + p²/(1 − p)
//   pmf, cdf, ccdf                               |y − v| < 0.51 ulp(v): (1 − p)^k = e^(k log(1 − p)),
//                                                k log(1 − p) in double-double (k exact), one rounding
//   log_pmf, entropy                             |y − v| < 1 ulp(v)
//   quantile(u)                                  ⌈log(1 − u)/log(1 − p)⌉ − 1, the quotient in
//                                                double-double: the quantile of the true law unless
//                                                the quotient lies within 2^−100 (relatively) of an
//                                                integer
// Over an exact ordered field P: every function exact; a measure of measure_theory.
//
// Draws. Over double: approximate, by inversion ⌊log U / log(1 − p)⌋ (two roundings; R1). Over P:
// exact, by inversion of F(k) = 1 − (1 − p)^(k+1) on the words of U.
//
// Contracts: 0 < p ≤ 1; quantile(u) for u in [0, 1] (narrow, LEVER_PRE, never noexcept);
// quantile(0) = 0 and, over double, quantile(1) the largest value of the type (the law has no
// largest point). Costs: O(1); over P, O(log k) operations of P.
#pragma once

#include <lever/core/contract.hpp>
#include <lever/fpa/environment.hpp>
#include <lever/measure_theory/extended.hpp>
#include <lever/probability/detail/arithmetic.hpp>
#include <lever/probability/detail/discrete.hpp>
#include <lever/probability/detail/exact.hpp>
#include <lever/probability/law.hpp>
#include <lever/probability/laws/binomial.hpp>
#include <lever/random/uniform.hpp>
#include <lever/sets/infinity.hpp>
#include <lever/sets/interval.hpp>

#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class geometric;

template <floating_real P, law_integer I>
class geometric<P, I> {
public:
    using real_type = P;
    using value_type = I;
    static constexpr bool exact_draw = false;

    struct parameters {
        double p = 0.5;
    };

    constexpr explicit geometric(parameters q) : p_(q.p) {
        fpa::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.p > 0 && q.p <= 1);
        if (p_ < 1) {
            log_q_ = probability::detail::xd::log1p_negative(-p_);
        }
    }

    constexpr double p() const noexcept { return p_; }
    constexpr sets::interval<I> support() const {
        return p_ == 1 ? sets::interval<I>(I(0), I(0)) : sets::interval<I>(I(0), sets::infinity);
    }

    constexpr double mean() const {
        using probability::detail::exact_value;
        return (exact_q() / exact_value::of(p_)).rounded();
    }
    constexpr double variance() const {
        using probability::detail::exact_value;
        return (exact_q() / (exact_value::of(p_) * exact_value::of(p_))).rounded();
    }
    constexpr double excess_kurtosis() const {
        using probability::detail::exact_value;
        if (p_ == 1) { // a degenerate law: 0/0
            return probability::detail::quiet_nan;
        }
        return (exact_value::of(6) + exact_value::of(p_) * exact_value::of(p_) / exact_q()).rounded();
    }
    constexpr I mode() const noexcept { return 0; }
    constexpr I median() const { return quantile(0.5); }
    // −[(1 − p) log(1 − p) + p log p]/p = −((1 − p)/p) log(1 − p) − log p, in double-double.
    constexpr double entropy() const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (p_ == 1) {
            return 0;
        }
        auto const [l_hi, l_lo] = xd::log_precise(p_);
        auto const [q, q_error] = sd::two_sum(1.0, -p_);
        auto const [r_hi, r_lo] = xd::unscaled(xd::normalized(q, q_error) / p_); // (1 − p)/p
        auto const [m, m_error] = xd::product(r_hi, -log_q_.hi);
        double const m_lo = m_error + (fpa::detail::unfused_mul(r_hi, -log_q_.lo) - fpa::detail::unfused_mul(r_lo, log_q_.hi));
        auto const [s, s_error] = sd::two_sum(m, -l_hi);
        return s + (s_error + (m_lo - l_lo));
    }

    constexpr double pmf(I k) const noexcept {
        namespace xd = probability::detail::xd;
        if (k < 0) {
            return 0;
        }
        if (p_ == 1) {
            return k == 0 ? 1.0 : 0.0;
        }
        auto const [m_hi, m_lo] = log_survival(static_cast<std::uint64_t>(k)); // k log(1 − p)
        if (m_hi < -746) {
            return 0;
        }
        if (m_hi > -0x1p-900) { // p (1 + k log(1 − p)) rounds to p
            return p_;
        }
        return xd::rounded(xd::exp_scaled(m_hi, m_lo) * xd::normalized(p_, 0.0));
    }

    constexpr double log_pmf(I k) const noexcept {
        namespace sd = probability::detail::sd;
        if (k < 0) {
            return -probability::detail::infinity;
        }
        if (p_ == 1) {
            return k == 0 ? 0.0 : -probability::detail::infinity;
        }
        auto const [m_hi, m_lo] = log_survival(static_cast<std::uint64_t>(k));
        auto const [l_hi, l_lo] = probability::detail::xd::log_precise(p_);
        auto const [s, s_error] = sd::two_sum(l_hi, m_hi);
        return s + (s_error + (l_lo + m_lo));
    }

    // 1 − (1 − p)^(k + 1) = −expm1((k + 1) log(1 − p)).
    constexpr double cdf(I k) const noexcept {
        if (k < 0) {
            return 0;
        }
        if (p_ == 1) {
            return 1;
        }
        auto const [m_hi, m_lo] = log_survival(static_cast<std::uint64_t>(k) + 1);
        if (m_hi < -40) { // e^−40 < 2^−57
            return 1;
        }
        if (m_hi > -0x1p-900) {
            return -m_hi;
        }
        return -probability::detail::expm1_dd(m_hi, m_lo);
    }

    // (1 − p)^(k + 1).
    constexpr double ccdf(I k) const noexcept {
        namespace xd = probability::detail::xd;
        if (k < 0) {
            return 1;
        }
        if (p_ == 1) {
            return 0;
        }
        auto const [m_hi, m_lo] = log_survival(static_cast<std::uint64_t>(k) + 1);
        if (m_hi < -746) {
            return 0;
        }
        if (m_hi > -0x1p-900) {
            return 1;
        }
        return xd::rounded(xd::exp_scaled(m_hi, m_lo));
    }

    // The least k with P(X ≤ k) ≥ u: ⌈log(1 − u)/log(1 − p)⌉ − 1.
    constexpr I quantile(double u) const {
        namespace xd = probability::detail::xd;
        LEVER_PRE(u >= 0 && u <= 1);
        if (u == 0 || p_ == 1) {
            return 0;
        }
        if (u == 1) {
            return sets::detail::largest<I>();
        }
        auto const [a_hi, a_lo] = xd::log1p_negative(-u);
        xd::scaled const t = xd::normalized(-a_hi, -a_lo) / xd::normalized(-log_q_.hi, -log_q_.lo);
        if (t.e >= 62) {
            return sets::detail::largest<I>();
        }
        if (t.e < 0) { // 0 < t < 1: ⌈t⌉ = 1 (t may underflow)
            return 0;
        }
        auto const [t_hi, t_lo] = xd::unscaled(t);
        std::uint64_t const k = probability::detail::ceiling(t_hi, t_lo) - 1; // t > 0: ⌈t⌉ ≥ 1
        return k >= static_cast<std::uint64_t>(sets::detail::largest<I>()) ? sets::detail::largest<I>() : static_cast<I>(k);
    }

    friend constexpr bool operator==(geometric const& a, geometric const& b) noexcept { return a.p_ == b.p_; }

private:
    friend struct probability::detail::law_access;

    constexpr probability::detail::exact_value exact_q() const {
        return probability::detail::exact_value::of(1) - probability::detail::exact_value::of(p_);
    }

    // n log(1 − p) in double-double, n an integer.
    constexpr probability::detail::double_double log_survival(std::uint64_t n) const noexcept {
        if (n == 0) {
            return {0.0, 0.0};
        }
        return probability::detail::times(probability::detail::exact_split(n), log_q_);
    }

    // ⌊log U / log(1 − p)⌋, U uniform on (0, 1) (uniform_real, 0 rejected).
    template <class G>
    constexpr I sample(G& g) const {
        if (p_ == 1) {
            return 0;
        }
        double u = 0;
        while (u == 0) {
            u = random::uniform_real<double>(g);
        }
        double const r = special::detail::log_of(u) / log_q_.hi; // ≥ 0
        if (!(r < 0x1p62) || r >= static_cast<double>(sets::detail::largest<I>())) {
            return sets::detail::largest<I>();
        }
        return static_cast<I>(r); // ⌊r⌋
    }

    double p_;
    probability::detail::double_double log_q_{0.0, 0.0}; // log(1 − p); 0 for p = 1
};

template <exact_real P, law_integer I>
class geometric<P, I> {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    static constexpr bool exact_draw = true;

    struct parameters {
        P p = P(1) / P(2);
    };

    constexpr explicit geometric(parameters q) : p_(q.p) { LEVER_PRE(P(0) < q.p && !(P(1) < q.p)); }

    constexpr P const& p() const noexcept { return p_; }
    constexpr sets::interval<I> support() const {
        return p_ == P(1) ? sets::interval<I>(I(0), I(0)) : sets::interval<I>(I(0), sets::infinity);
    }

    constexpr P mean() const { return P(P(1) - p_) / p_; }
    constexpr P variance() const { return P(P(1) - p_) / P(p_ * p_); }
    constexpr I mode() const noexcept { return 0; }

    constexpr P pmf(I k) const {
        if (k < 0) {
            return P(0);
        }
        return p_ * detail::power(P(P(1) - p_), static_cast<std::uint64_t>(k));
    }
    constexpr P cdf(I k) const { return P(1) - ccdf(k); }
    // (1 − p)^(k + 1).
    constexpr P ccdf(I k) const {
        if (k < 0) {
            return P(1);
        }
        return detail::power(P(P(1) - p_), static_cast<std::uint64_t>(k) + 1);
    }
    // The least k with F(k) ≥ u, u in [0, 1); quantile(0) = 0. u = 1 is refused when p < 1 (no
    // finite quantile).
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && (u < P(1) || p_ == P(1)));
        if (p_ == P(1) || u == P(0)) {
            return 0;
        }
        // An exponential search, then bisection, on k ≥ 0.
        I high = 1;
        while (cdf(high) < u) {
            high = static_cast<I>(2 * high);
        }
        return probability::detail::smallest_true(I(0), I(0), high, [&](I k) { return !(cdf(k) < u); });
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(geometric const&, geometric const&) = default;

private:
    friend struct probability::detail::law_access;

    // Inversion: the least k with U < 1 − (1 − p)^(k + 1).
    template <class G>
    constexpr I sample(G& g) const {
        P const q = P(1) - p_;
        P survival = q; // (1 − p)^(k + 1)
        bool first = true;
        return probability::detail::invert(I(0), [&] {
            if (!first) {
                survival = survival * q;
            }
            first = false;
            return P(P(1) - survival);
        }, g);
    }

    P p_;
};

// The law over double by default: laws::geometric({…}).
geometric(geometric<>::parameters) -> geometric<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
