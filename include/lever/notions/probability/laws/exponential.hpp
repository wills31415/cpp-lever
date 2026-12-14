// The exponential law of rate λ > 0: density λ e^(−λx) on [0, +∞).
//
//   namespace laws = lever::probability::laws;
//   laws::exponential const e({.rate = 2});
//   e.cdf(1.0, lever::approximate); e.quantile(0.5, lever::approximate); e.mean();
//
// Over double only for now (over an exact field its distribution function is e^(−λx), a real number:
// design/decisions.md S23, what remains). Guarantees (charter §2.1, forward bounds measured against
// mpmath on the reference vectors):
//   mean 1/λ, variance 1/λ²                     correctly rounded (exactly, then rounded once)
//   skewness 2, excess_kurtosis 6, mode 0        exact
//   pdf, cdf, ccdf, quantile, cquantile, median  |y − v| < 0.51 ulp(v): λx in double-double (an exact
//                                                product), exp, expm1 and log1p of a double-double
//                                                argument, one final rounding
//   log_pdf, entropy                             |y − v| < 1 ulp(v)
// Draws: exact. E of rate 1 drawn exactly as a lazy real (von Neumann's method), then E/λ correctly
// rounded: the value drawn follows the exact law rounded to the nearest double, the same bits on every
// platform (charter R3). Consumption: 4.3 words per draw on average (measured; the rounding is almost
// always decided by the first word of the fraction). Cost: about 100 ns (Apple Clang 21, -O2).
//
// Contracts: λ > 0 finite; quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE, never
// noexcept). A NaN argument gives a NaN. Costs: O(1).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/detail/lazy.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class exponential;

template <floating_real P>
class exponential<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double rate = 1;
    };

    constexpr explicit exponential(parameters q) : rate_(q.rate) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.rate > 0 && probability::detail::is_finite(q.rate));
    }

    constexpr double rate() const noexcept { return rate_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>(0.0, sets::infinity); }

    constexpr double mean() const {
        using probability::detail::exact_value;
        return (exact_value::of(1) / exact_value::of(rate_)).rounded();
    }
    constexpr double variance() const {
        using probability::detail::exact_value;
        return (exact_value::of(1) / (exact_value::of(rate_) * exact_value::of(rate_))).rounded();
    }
    // log 2/λ.
    constexpr double median(approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        return xd::rounded(xd::normalized(0x1.62e42fefa39efp-1, 0x1.abc9e3b39803fp-56) / rate_);
    }
    constexpr double mode() const noexcept { return 0; }
    constexpr double skewness() const noexcept { return 2; }
    constexpr double excess_kurtosis() const noexcept { return 6; }
    // 1 − log λ.
    constexpr double entropy(approximate_t) const noexcept {
        auto const [hi, lo] = probability::detail::xd::log_precise(rate_);
        auto const [s, s_error] = probability::detail::sd::two_sum(1.0, -hi);
        return s + (s_error - lo);
    }

    constexpr double pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (!(x >= 0)) {
            return probability::detail::is_nan(x) ? x : 0.0;
        }
        double const y = floating_point_arithmetic::detail::unfused_mul(rate_, x); // λx rounded: to choose the regime
        if (y > 1460) {                                       // λ e^(−λx) < 2^−1075, +∞ included
            return 0;
        }
        if (y < 0x1p-900) { // λ (1 − λx) rounds to λ
            return rate_;
        }
        auto const [p, p_error] = xd::balanced_product(rate_, x);
        return xd::rounded(xd::exp_scaled(-p, -p_error) * xd::normalized(rate_, 0.0));
    }

    // log λ − λx.
    constexpr double log_pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (!(x >= 0)) {
            return probability::detail::is_nan(x) ? x : -probability::detail::infinity;
        }
        double const y = floating_point_arithmetic::detail::unfused_mul(rate_, x);
        if (y > 0x1p100) { // log λ below half an ulp
            return -y;
        }
        auto const [hi, lo] = xd::log_precise(rate_);
        if (y < 0x1p-900) {
            return hi + lo;
        }
        auto const [p, p_error] = xd::balanced_product(rate_, x);
        auto const [s, s_error] = probability::detail::sd::two_sum(hi, -p);
        return s + ((s_error + lo) - p_error);
    }

    // 1 − e^(−λx) = −expm1(−λx).
    constexpr double cdf(double x, approximate_t) const noexcept {
        if (!(x > 0)) {
            return probability::detail::is_nan(x) ? x : 0.0;
        }
        double const y = floating_point_arithmetic::detail::unfused_mul(rate_, x);
        if (y > 40) { // e^−40 < 2^−57
            return 1;
        }
        if (y < 0x1p-900) { // λx − (λx)²/2 rounds to λx
            return y;
        }
        auto const [p, p_error] = probability::detail::xd::balanced_product(rate_, x);
        return -probability::detail::expm1_dd(-p, -p_error);
    }

    // e^(−λx).
    constexpr double ccdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (!(x > 0)) {
            return probability::detail::is_nan(x) ? x : 1.0;
        }
        double const y = floating_point_arithmetic::detail::unfused_mul(rate_, x);
        if (y > 746) { // below 2^−1076
            return 0;
        }
        if (y < 0x1p-900) {
            return 1;
        }
        auto const [p, p_error] = xd::balanced_product(rate_, x);
        return xd::rounded(xd::exp_scaled(-p, -p_error));
    }

    // −log(1 − p)/λ.
    constexpr double quantile(double p, approximate_t) const {
        namespace xd = probability::detail::xd;
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 0) {
            return 0;
        }
        if (p == 1) {
            return probability::detail::infinity;
        }
        auto const [hi, lo] = xd::log1p_negative(-p);
        return xd::rounded(xd::normalized(-hi, -lo) / rate_);
    }

    // The x with P(X > x) = q: −log q/λ, without forming 1 − q.
    constexpr double cquantile(double q, approximate_t) const {
        namespace xd = probability::detail::xd;
        LEVER_PRE(q >= 0 && q <= 1);
        if (q >= 0.5) {
            return quantile(1.0 - q, approximate); // 1 − q exact
        }
        if (q == 0) {
            return probability::detail::infinity;
        }
        auto const [hi, lo] = xd::log_precise(q);
        return xd::rounded(xd::normalized(-hi, -lo) / rate_);
    }

    friend constexpr bool operator==(exponential const&, exponential const&) = default;


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void pdf(T...) const = delete;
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
    template <class... T, class median_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void median(T...) const = delete;
    template <class... T, class log_pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pdf(T...) const = delete;
    template <class... T, class entropy_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void entropy(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double mode(approximate_t) const { return mode(); }
    constexpr double skewness(approximate_t) const { return skewness(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    friend struct probability::detail::law_access;

    template <class G>
    constexpr double sample(G& g) const {
        probability::detail::lazy_real v = probability::detail::exact_exponential(g);
        return probability::detail::round_lazy(0.0, 1.0, rate_, false, v, g);
    }

    double rate_;
};

// The law over double by default: laws::exponential({…}).
exponential(exponential<>::parameters) -> exponential<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
