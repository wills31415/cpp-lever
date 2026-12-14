// The χ² law of k > 0 degrees of freedom: the gamma law of shape k/2 and rate 1/2 (the law of the sum
// of the squares of k independent standard normal values, for an integer k).
//
//   namespace laws = lever::probability::laws;
//   laws::chi_squared const c({.degrees_of_freedom = 3});
//   c.cdf(7.81, lever::approximate); c.quantile(0.95, lever::approximate); c.mean();
//
// Over double only. Everything but the moments is the gamma law's (k/2 and the rate 1/2 are exact):
// the same methods and the same guarantees (<lever/notions/probability/laws/gamma.hpp>), measured for k from
// 2^−59 to 2^21, the quantiles up to 2^13. Moments (charter §2.1):
//   mean k                                     exact
//   variance 2k, mode max(k − 2, 0),           correctly rounded
//   excess_kurtosis 12/k
//   skewness √(8/k)                            |y − v| < 0.51 ulp(v)
// Draws: approximate, the gamma law's (Marsaglia and Tsang's method).
//
// Contracts: k ≥ 2^−1021 finite (so that k/2 is exact: below, k would be a subnormal number);
// quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE, never noexcept).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/probability/laws/gamma.hpp>
#include <lever/notions/sets/interval.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class chi_squared;

template <floating_real P>
class chi_squared<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double degrees_of_freedom = 1;
    };

    constexpr explicit chi_squared(parameters q) : k_(q.degrees_of_freedom), gamma_(of(q.degrees_of_freedom)) {}

    constexpr double degrees_of_freedom() const noexcept { return k_; }
    // The same law as a gamma law: gamma(k/2, 1/2).
    constexpr laws::gamma<> const& as_gamma() const noexcept { return gamma_; }
    constexpr sets::interval<double> support() const { return gamma_.support(); }

    constexpr double mean() const noexcept { return k_; }
    constexpr double variance() const noexcept { return floating_point_arithmetic::detail::unfused_mul(2.0, k_); }
    constexpr double mode() const noexcept { return k_ <= 2 ? 0.0 : k_ - 2; }
    constexpr double skewness(approximate_t) const noexcept { return gamma_.skewness(approximate); }
    constexpr double excess_kurtosis() const noexcept { return 12 / k_; }
    constexpr double entropy(approximate_t) const noexcept { return gamma_.entropy(approximate); }

    constexpr double pdf(double x, approximate_t) const noexcept { return gamma_.pdf(x, approximate); }
    constexpr double log_pdf(double x, approximate_t) const noexcept { return gamma_.log_pdf(x, approximate); }
    constexpr double cdf(double x, approximate_t) const noexcept { return gamma_.cdf(x, approximate); }
    constexpr double ccdf(double x, approximate_t) const noexcept { return gamma_.ccdf(x, approximate); }
    constexpr double quantile(double p, approximate_t) const { return gamma_.quantile(p, approximate); }
    constexpr double cquantile(double q, approximate_t) const { return gamma_.cquantile(q, approximate); }

    friend constexpr bool operator==(chi_squared const& a, chi_squared const& b) noexcept { return a.k_ == b.k_; }


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class skewness_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void skewness(T...) const = delete;
    template <class... T, class pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void pdf(T...) const = delete;
    template <class... T, class log_pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pdf(T...) const = delete;
    template <class... T, class cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cdf(T...) const = delete;
    template <class... T, class ccdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void ccdf(T...) const = delete;
    template <class... T, class quantile_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void quantile(T...) const = delete;
    template <class... T, class cquantile_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cquantile(T...) const = delete;
    template <class... T, class entropy_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void entropy(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double mode(approximate_t) const { return mode(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    friend struct probability::detail::law_access;

    static constexpr laws::gamma<> of(double k) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(k >= 0x1p-1021 && probability::detail::is_finite(k));
        return laws::gamma({.shape = floating_point_arithmetic::detail::unfused_mul(k, 0.5), .rate = 0.5});
    }

    template <class G>
    constexpr double sample(G& g, approximate_t) const {
        return probability::detail::law_access::draw(gamma_, g, approximate);
    }

    double k_;
    laws::gamma<> gamma_;
};

// The law over double by default: laws::chi_squared({…}).
chi_squared(chi_squared<>::parameters) -> chi_squared<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
