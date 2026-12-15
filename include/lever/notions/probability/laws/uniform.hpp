// The continuous uniform law on [a, b] (a < b): density 1/(b − a) on [a, b).
//
//   namespace laws = lever::probability::laws;
//   laws::uniform const u({.lower = 2, .upper = 6});
//   u.cdf(3.0, lever::approximate); u.quantile(0.25, lever::approximate); u.variance();
//   laws::uniform<lever::rational> const exact({.lower = 0, .upper = rational(1, 3)});
//   exact(sets::interval<rational>(0, rational(1, 6))) == rational(1, 2);
//
// Over double (charter §2.1; design/decisions.md S23):
//   mean (a + b)/2, variance (b − a)²/12,           correctly rounded (exactly, then rounded once)
//   excess_kurtosis −6/5, skewness 0
//   pdf 1/(b − a), cdf (x − a)/(b − a),             |y − v| < 0.51 ulp(v) (b − a exact in
//   ccdf (b − x)/(b − a), quantile a + p(b − a),     double-double, one rounding)
//   cquantile b − q(b − a)
//   log_pdf, entropy log(b − a)                     |y − v| < 1 ulp(v)
// Over an exact ordered field P: the functions on P exact; the law is a measure of measure_theory on
// the intervals with bounds in P: P(I) = λ(I ∩ [a, b])/(b − a), the normalized restriction of Lebesgue's
// measure. Not drawn (its values would be real numbers: design/decisions.md S23, what remains).
//
// Draws over double: approximate (R1): a + U (b − a) rounded once, U = uniform_real (U rounded down to
// a double, not an exact uniform real), the result kept below b.
//
// Contracts: a < b, both finite; quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE,
// never noexcept). Costs: O(1).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measures.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/sets/interval.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class uniform;

template <floating_real P>
class uniform<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double lower = 0;
        double upper = 1;
    };

    constexpr explicit uniform(parameters q) : low_(q.lower), high_(q.upper) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.lower < q.upper && probability::detail::is_finite(q.lower) && probability::detail::is_finite(q.upper));
    }

    constexpr double lower() const noexcept { return low_; }
    constexpr double upper() const noexcept { return high_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>(low_, high_); }

    constexpr double mean() const {
        using probability::detail::exact_value;
        return ((exact_value::of(low_) + exact_value::of(high_)) / exact_value::of(2)).rounded();
    }
    constexpr double median() const { return mean(); }
    constexpr double variance() const {
        using probability::detail::exact_value;
        exact_value const d = exact_value::of(high_) - exact_value::of(low_);
        return (d * d / exact_value::of(12)).rounded();
    }
    constexpr double skewness() const noexcept { return 0; }
    constexpr double excess_kurtosis() const noexcept { return -0x1.3333333333333p+0; } // −6/5 rounded
    constexpr double entropy(approximate_t) const noexcept {
        auto const [d, d_error, doubled] = width();
        return probability::detail::log_dd(d, d_error) + (doubled ? 0x1.62e42fefa39efp-1 : 0.0);
    }

    constexpr double pdf(double x, approximate_t) const noexcept {
        if (!(x >= low_ && x < high_)) {
            return probability::detail::is_nan(x) ? x : 0.0;
        }
        auto const [d, d_error, doubled] = width();
        return probability::detail::xd::scale(probability::detail::divide(1.0, 0.0, d, d_error), -doubled);
    }
    constexpr double log_pdf(double x, approximate_t) const noexcept {
        if (!(x >= low_ && x < high_)) {
            return probability::detail::is_nan(x) ? x : -probability::detail::infinity;
        }
        return 0.0 - entropy(approximate); // +0 for a law of one point (not −0)
    }
    constexpr double cdf(double x, approximate_t) const noexcept {
        if (!(x > low_)) {
            return probability::detail::is_nan(x) ? x : 0.0;
        }
        if (!(x < high_)) {
            return 1;
        }
        return probability::detail::ratio(x, low_, high_);
    }
    // P(X > x) = (b − x)/(b − a), without cancellation.
    constexpr double ccdf(double x, approximate_t) const noexcept {
        if (!(x > low_)) {
            return probability::detail::is_nan(x) ? x : 1.0;
        }
        if (!(x < high_)) {
            return 0;
        }
        return probability::detail::ratio(-x, -high_, -low_);
    }
    // a + p (b − a); quantile(1) = b.
    constexpr double quantile(double p, approximate_t) const {
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 1) {
            return high_;
        }
        return probability::detail::interpolate(low_, high_, p); // may round to b: not clamped (the draw is)
    }
    // The x with P(X > x) = q: b − q (b − a), without forming 1 − q.
    constexpr double cquantile(double q, approximate_t) const {
        LEVER_PRE(q >= 0 && q <= 1);
        if (q >= 0.5) {
            return quantile(1.0 - q, approximate); // 1 − q exact
        }
        if (q == 0) {
            return high_;
        }
        return -probability::detail::interpolate(-high_, -low_, q);
    }

    friend constexpr bool operator==(uniform const&, uniform const&) = default;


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
    template <class... T, class log_pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pdf(T...) const = delete;
    template <class... T, class entropy_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void entropy(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double median(approximate_t) const { return median(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double skewness(approximate_t) const { return skewness(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    friend struct probability::detail::law_access;

    template <class G>
    constexpr double sample(G& g, approximate_t) const {
        return clamp(probability::detail::interpolate(low_, high_, random::uniform_real<double>(g)));
    }

    // b − a = (hi + lo) · 2^doubled exactly; on the halves (doubled = 1) when the difference would
    // overflow.
    struct difference {
        double hi, lo;
        int doubled;
    };
    constexpr difference width() const noexcept {
        namespace sd = probability::detail::sd;
        if (probability::detail::is_finite(high_ - low_)) {
            auto const [d, e] = sd::two_sum(high_, -low_);
            return {d, e, 0};
        }
        auto const [d, e] = sd::two_sum(floating_point_arithmetic::detail::unfused_mul(high_, 0.5), -floating_point_arithmetic::detail::unfused_mul(low_, 0.5));
        return {d, e, 1};
    }
    // A rounded value kept in [a, b) (the rounding may reach b).
    constexpr double clamp(double r) const noexcept {
        return r < high_ ? (r < low_ ? low_ : r) : probability::detail::next_below(high_);
    }

    double low_;
    double high_;
};

template <exact_real P>
class uniform<P> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = P;
    using mass_type = P; // not drawn yet
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        P lower = P(0);
        P upper = P(1);
    };

    constexpr explicit uniform(parameters q) : low_(q.lower), high_(q.upper) { LEVER_PRE(q.lower < q.upper); }

    constexpr P const& lower() const noexcept { return low_; }
    constexpr P const& upper() const noexcept { return high_; }
    constexpr sets::interval<P> support() const { return sets::interval<P>(low_, high_); }

    constexpr P mean() const { return P(low_ + high_) / P(2); }
    constexpr P median() const { return mean(); }
    constexpr P variance() const { return P(high_ - low_) * P(high_ - low_) / P(12); }
    constexpr P skewness() const { return P(0); }
    constexpr P excess_kurtosis() const { return P(-6) / P(5); }

    constexpr P pdf(P const& x) const {
        if (low_ <= x && x < high_) {
            return P(1) / P(high_ - low_);
        }
        return P(0);
    }
    constexpr P cdf(P const& x) const {
        if (x <= low_) {
            return P(0);
        }
        if (high_ <= x) {
            return P(1);
        }
        return P(x - low_) / P(high_ - low_);
    }
    constexpr P ccdf(P const& x) const { return P(1) - cdf(x); }
    constexpr P quantile(P const& p) const {
        LEVER_PRE(!(p < P(0)) && !(P(1) < p));
        return low_ + p * P(high_ - low_);
    }
    constexpr P cquantile(P const& q) const {
        LEVER_PRE(!(q < P(0)) && !(P(1) < q));
        return high_ - q * P(high_ - low_);
    }

    // P(I) = λ(I ∩ [a, b])/(b − a).
    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<P> const& set) const {
        auto const length = measure_theory::lebesgue<P>(intersection(set, support()));
        return measure_theory::extended_nonnegative<P>(P(length.value() / P(high_ - low_)));
    }

    friend constexpr bool operator==(uniform const&, uniform const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P median(approximate_t) const { return median(); }
    constexpr P skewness(approximate_t) const { return skewness(); }
    constexpr P pdf(P const& x, approximate_t) const { return pdf(x); }
    constexpr P cdf(P const& x, approximate_t) const { return cdf(x); }
    constexpr P ccdf(P const& x, approximate_t) const { return ccdf(x); }
    constexpr P quantile(P const& p, approximate_t) const { return quantile(p); }
    constexpr P cquantile(P const& q, approximate_t) const { return cquantile(q); }

    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }
    constexpr P excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    P low_;
    P high_;
};

// The law over double by default: laws::uniform({…}).
uniform(uniform<>::parameters) -> uniform<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
