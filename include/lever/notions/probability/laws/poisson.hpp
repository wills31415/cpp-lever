// Poisson's law of mean μ > 0: P(N = k) = e^(−μ) μ^k / k!, k ≥ 0.
//
//   namespace laws = lever::probability::laws;
//   laws::poisson const n({.mean = 3.5});
//   n.pmf(2, lever::approximate); n.cdf(5, lever::approximate); n.quantile(0.99, lever::approximate);
//
// Over double only: its masses are not rational (e^(−μ)), so there is no law over an exact field yet
// (it would take its values in lever::real: design/decisions.md S23, what remains). Guarantees
// (charter §2.1; forward bounds measured against mpmath on the reference vectors):
//   mean, variance μ; excess_kurtosis 1/μ        correctly rounded (μ itself; 1/μ rounded once)
//   mode ⌊μ⌋                                     exact
//   pmf                                          |y − v| < 0.51 ulp(v): Loader's decomposition,
//                                                e^(−δ(k) − bd0(k, μ)) / √(2πk), one rounding
//   log_pmf                                      |y − v| < 1 ulp(v)
//   cdf Q(k + 1, μ), ccdf P(k + 1, μ)            the bound of lever::gamma_q and lever::gamma_p
//                                                (0.51 ulp)
//   quantile(u)                                  the least k with F(k) ≥ u, F decided on the
//                                                incomplete gamma function in double-double: the
//                                                quantile of the true law unless F(k) lies within
//                                                2^−60 (relatively) of u
// Draws: approximate (R1): sequential inversion for μ < 10, PTRS otherwise (Hörmann, "The
// transformed rejection method for generating Poisson random variables", 1993), O(1).
//
// Contracts: μ > 0 finite; quantile(u) for u in [0, 1] (narrow, LEVER_PRE, never noexcept);
// quantile(0) = 0, quantile(1) the largest value of the type. Costs: pmf O(1); cdf and ccdf those of
// the incomplete gamma function; quantile O(log k) of them.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/probability/laws/binomial.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/special_functions/gamma.hpp>
#include <lever/notions/special_functions/incomplete_gamma.hpp>

#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class poisson;

template <floating_real P, law_integer I>
class poisson<P, I> {
public:
    using real_type = P;
    using value_type = I;

    struct parameters {
        double mean = 1;
    };

    constexpr explicit poisson(parameters q) : mu_(q.mean) {
        namespace fp = floating_point_arithmetic::detail;
        fp::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.mean > 0 && probability::detail::is_finite(q.mean));
        if (mu_ < 10) {
            exp_minus_mu_ = special_functions::detail::exp_of(-mu_);
        } else { // the constants of PTRS
            double const smu = special_functions::detail::sqrt_of(mu_);
            b_ = 0.931 + fp::unfused_mul(2.53, smu);
            a_ = -0.059 + fp::unfused_mul(0.02483, b_);
            log_inv_alpha_ = special_functions::detail::log_of(1.1239 + 1.1328 / (b_ - 3.4));
            vr_ = 0.9277 - 3.6224 / (b_ - 2);
            log_mu_ = special_functions::detail::log_of(mu_);
        }
    }

    constexpr sets::interval<I> support() const { return sets::interval<I>(I(0), sets::infinity); }
    constexpr double mean() const noexcept { return mu_; }
    constexpr double variance() const noexcept { return mu_; }
    constexpr I mode() const noexcept {
        return mu_ >= static_cast<double>(sets::detail::largest<I>()) ? sets::detail::largest<I>() : static_cast<I>(mu_);
    }
    constexpr double excess_kurtosis() const noexcept { return 1 / mu_; }

    constexpr double pmf(I k, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (k < 0) {
            return 0;
        }
        if (k == 0) {
            return mu_ > 746 ? 0.0 : xd::rounded(xd::exp_scaled(-mu_, 0.0));
        }
        double const x = static_cast<double>(k);
        auto const [e_hi, e_lo] = exponent(x);
        if (e_hi < -746) { // √(2πk) > 1
            return 0;
        }
        xd::scaled const c = xd::normalized(probability::detail::inv_sqrt_2pi_hi, probability::detail::inv_sqrt_2pi_lo);
        return xd::rounded(xd::exp_scaled(e_hi, e_lo) * c / xd::sqrt(xd::normalized(x, 0.0)));
    }

    // −δ(k) − bd0(k, μ) − log(2πk)/2.
    constexpr double log_pmf(I k, approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        if (k < 0) {
            return -probability::detail::infinity;
        }
        if (k == 0) {
            return -mu_;
        }
        double const x = static_cast<double>(k);
        auto const [e_hi, e_lo] = exponent(x);
        auto const [l_hi, l_lo] = probability::detail::xd::log_precise(x);
        auto const [s1, f1] = sd::two_sum(e_hi, -probability::detail::half_log_2pi_hi);
        auto const [s2, f2] = sd::two_sum(s1, floating_point_arithmetic::detail::unfused_mul(l_hi, -0.5));
        return s2 + ((f1 + f2) + (e_lo - (probability::detail::half_log_2pi_lo + floating_point_arithmetic::detail::unfused_mul(l_lo, 0.5))));
    }

    // P(N ≤ k) = Q(k + 1, μ).
    constexpr double cdf(I k, approximate_t) const noexcept { return k < 0 ? 0.0 : special_functions::detail::gamma_q(static_cast<double>(k) + 1, mu_); }
    // P(N > k) = P(k + 1, μ).
    constexpr double ccdf(I k, approximate_t) const noexcept { return k < 0 ? 1.0 : special_functions::detail::gamma_p(static_cast<double>(k) + 1, mu_); }

    // The least k with P(N ≤ k) ≥ u: from the Cornish–Fisher estimate.
    constexpr I quantile(double u, approximate_t) const {
        namespace fp = floating_point_arithmetic::detail;
        LEVER_PRE(u >= 0 && u <= 1);
        constexpr I top = sets::detail::largest<I>();
        if (u == 0) {
            return 0;
        }
        if (u == 1) {
            return top;
        }
        double const z = detail::normal_quantile_guess(u);
        double const smu = special_functions::detail::sqrt_of(mu_);
        double guess = (mu_ + fp::unfused_mul(z, smu)) + (fp::unfused_mul(z, z) - 1.0) / 6; // Cornish–Fisher
        guess = guess < 0 ? 0 : guess >= static_cast<double>(top) / 2 ? static_cast<double>(top) / 2 : guess;
        auto const ge = [&](I k) { // Q(k + 1, μ) ≥ u
            auto const [value, upper] = special_functions::detail::incomplete_gamma(static_cast<double>(k) + 1, mu_);
            return probability::detail::at_least(value, upper, u);
        };
        return probability::detail::smallest_true(static_cast<I>(guess), I(0), top, ge);
    }

    friend constexpr bool operator==(poisson const& a, poisson const& b) noexcept { return a.mu_ == b.mu_; }


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class pmf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void pmf(T...) const = delete;
    template <class... T, class log_pmf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pmf(T...) const = delete;
    template <class... T, class cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cdf(T...) const = delete;
    template <class... T, class ccdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void ccdf(T...) const = delete;
    template <class... T, class quantile_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void quantile(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr I mode(approximate_t) const { return mode(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    friend struct probability::detail::law_access;

    // −δ(x) − bd0(x, μ), x ≥ 1.
    constexpr probability::detail::double_double exponent(double x) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        auto const [d_hi, d_lo] = xd::stirling_error(x);
        auto const [b_hi, b_lo] = xd::deviance(x, mu_, 0.0);
        auto const [s, s_error] = sd::two_sum(-d_hi, -b_hi);
        return sd::fast_two_sum(s, s_error - (d_lo + b_lo));
    }

    template <class G>
    constexpr I sample(G& g, approximate_t) const {
        namespace fp = floating_point_arithmetic::detail;
        constexpr I top = sets::detail::largest<I>();
        if (mu_ < 10) { // inversion: P(N ≤ k) ≥ U
            double const u = random::uniform_real<double>(g);
            double term = exp_minus_mu_;
            double cumulative = term;
            I k = 0;
            while (u > cumulative && term > 0 && k < top) {
                ++k;
                term = fp::unfused_mul(term, mu_) / static_cast<double>(k);
                cumulative = cumulative + term;
            }
            return k;
        }
        for (;;) { // PTRS
            double const u = random::uniform_real<double>(g) - 0.5;
            double const v = random::uniform_real<double>(g);
            double const us = 0.5 - (u < 0 ? -u : u);
            if (us == 0) {
                continue;
            }
            double const kd = fp::unfused_mul(fp::unfused_mul(2.0, a_) / us + b_, u) + mu_ + 0.43;
            if (!(kd >= 0)) {
                continue;
            }
            double const k = probability::detail::xd::floor_nonnegative(kd >= 0x1p63 ? 0x1p63 : kd);
            if (k >= static_cast<double>(top)) {
                return top;
            }
            if (us >= 0.07 && v <= vr_) {
                return static_cast<I>(k);
            }
            if (us < 0.013 && v > us) {
                continue;
            }
            double const lhs = special_functions::detail::log_of(v) + log_inv_alpha_ - special_functions::detail::log_of(a_ / fp::unfused_mul(us, us) + b_);
            double const rhs = -mu_ + fp::unfused_mul(k, log_mu_) - lever::lgamma(k + 1, lever::approximate);
            if (lhs <= rhs) {
                return static_cast<I>(k);
            }
        }
    }

    double mu_;
    double exp_minus_mu_ = 0;                                        // μ < 10
    double a_ = 0, b_ = 0, log_inv_alpha_ = 0, vr_ = 0, log_mu_ = 0; // μ ≥ 10
};

// The law over double by default: laws::poisson({…}).
poisson(poisson<>::parameters) -> poisson<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
