// The discrete uniform law on {a, …, b} (a ≤ b integers): P(X = k) = 1/n, n = b − a + 1.
//
//   namespace laws = lever::probability::laws;
//   laws::discrete_uniform const die({.lower = 1, .upper = 6});             // over double
//   die.pmf(3, lever::approximate); die.cdf(4, lever::approximate); die.quantile(0.5); die.mean();
//   laws::discrete_uniform<lever::rational> const exact({.lower = 1, .upper = 6});
//   exact.cdf(4) == rational(2, 3); exact(sets::interval<std::int64_t>(2, 3)) == rational(1, 3);
//
// Over double (the guarantee of each function, charter §2.1; forward bounds in ulps of the exact
// value v, measured against mpmath on the reference vectors, design/decisions.md S23):
//   mean (a + b)/2, variance (n² − 1)/12        correctly rounded (exact rationals, rounded once)
//   pmf, cdf, ccdf                              |y − v| < 0.51 ulp(v) (quotients of exact
//                                               double-double values, rounded once)
//   log_pmf, entropy (log n)                    |y − v| < 1 ulp(v)
//   quantile(p), median                         exact: the least k with F(k) ≥ p, for the true law
//                                               (p n computed exactly, on 128 bits)
// Over an exact ordered field P (lever::rational): every function exact, in P; the law is a measure
// of measure_theory (L(I), the probability of an interval of ℤ). Draws: exact, uniform_int of random
// (consumption: that of uniform_int).
//
// Contracts: a ≤ b; quantile(p) for p in [0, 1] (narrow, LEVER_PRE, never noexcept). quantile(0) is
// a, the least point of the support (inf{k : F(k) ≥ 0} would be −∞). Costs: O(1), the moments
// over double O(1) big-integer operations.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/sets/interval.hpp>

#include <bit>
#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class discrete_uniform;

namespace detail {

// n − 1 = b − a, as an unsigned word (no overflow).
template <class I>
constexpr std::uint64_t span_of(I a, I b) noexcept {
    using U = std::make_unsigned_t<I>;
    return static_cast<std::uint64_t>(static_cast<U>(static_cast<U>(b) - static_cast<U>(a)));
}

} // namespace detail

template <floating_real P, law_integer I>
class discrete_uniform<P, I> {
public:
    using real_type = P;
    using value_type = I;

    struct parameters {
        I lower = 0;
        I upper = 0;
    };

    constexpr explicit discrete_uniform(parameters q) : low_(q.lower), high_(q.upper) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.lower <= q.upper);
    }

    constexpr I lower() const noexcept { return low_; }
    constexpr I upper() const noexcept { return high_; }
    constexpr sets::interval<I> support() const { return sets::interval<I>(low_, high_); }

    constexpr double mean() const {
        using probability::detail::exact_value;
        return ((exact_value::of(low_) + exact_value::of(high_)) / exact_value::of(2)).rounded();
    }
    constexpr double variance() const {
        using probability::detail::exact_value;
        exact_value const n = exact_value::of(span()) + exact_value::of(1);
        return ((n * n - exact_value::of(1)) / exact_value::of(12)).rounded();
    }
    // The lower median: a + ⌊(b − a)/2⌋.
    constexpr I median() const noexcept { return offset_by(span() / 2); }
    constexpr double entropy(approximate_t) const noexcept {
        auto const [n, n_lo] = count();
        return probability::detail::log_dd(n, n_lo);
    }

    constexpr double pmf(I k, approximate_t) const noexcept {
        if (k < low_ || k > high_) {
            return 0;
        }
        auto const [n, n_lo] = count();
        return probability::detail::divide(1.0, 0.0, n, n_lo);
    }
    constexpr double log_pmf(I k, approximate_t) const noexcept {
        if (k < low_ || k > high_) {
            return -probability::detail::infinity;
        }
        return 0.0 - entropy(approximate); // +0 for a law of one point (not −0)
    }
    // P(X ≤ k) = (k − a + 1)/n.
    constexpr double cdf(I k, approximate_t) const noexcept {
        if (k < low_) {
            return 0;
        }
        if (k >= high_) {
            return 1;
        }
        auto const [m, m_lo] = probability::detail::exact_split(detail::span_of(low_, k) + 1);
        auto const [n, n_lo] = count();
        return probability::detail::divide(m, m_lo, n, n_lo);
    }
    // P(X > k) = (b − k)/n.
    constexpr double ccdf(I k, approximate_t) const noexcept {
        if (k < low_) {
            return 1;
        }
        if (k >= high_) {
            return 0;
        }
        auto const [m, m_lo] = probability::detail::exact_split(detail::span_of(k, high_));
        auto const [n, n_lo] = count();
        return probability::detail::divide(m, m_lo, n, n_lo);
    }
    // The least k with P(X ≤ k) ≥ p: a + ⌈p n⌉ − 1 (p n exactly: p = m 2^e, m n on 128 bits).
    constexpr I quantile(double p) const {
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 0) {
            return low_;
        }
        if (p == 1) {
            return high_;
        }
        std::uint64_t const b = std::bit_cast<std::uint64_t>(p);
        auto const biased = static_cast<int>(b >> 52);
        std::uint64_t const m = (b & 0x000fffffffffffffull) | (biased == 0 ? 0 : 0x0010000000000000ull);
        int const s = biased == 0 ? 1074 : 1075 - biased; // p = m 2^−s, s > 0
        // m n, n = span + 1 ≤ 2^64: {low, high} words.
        std::uint64_t const span_value = span();
        big_integers::detail::double_word product{0, m}; // n = 2^64
        if (span_value != ~std::uint64_t{0}) {
            product = big_integers::detail::multiply(m, span_value + 1);
        }
        // ⌈m n 2^−s⌉ ≥ 1 (p > 0).
        std::uint64_t whole = 0;
        bool exact = false;
        if (s >= 128) {
            exact = product.low == 0 && product.high == 0;
        } else if (s >= 64) {
            whole = product.high >> (s - 64);
            exact = product.low == 0 && (s == 64 || (product.high << (128 - s)) == 0);
        } else {
            whole = (product.low >> s) | (product.high << (64 - s));
            exact = (product.low << (64 - s)) == 0;
        }
        std::uint64_t const ceiling = whole + (exact ? 0 : 1);
        return offset_by(ceiling - 1);
    }

    friend constexpr bool operator==(discrete_uniform const&, discrete_uniform const&) = default;


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class pmf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void pmf(T...) const = delete;
    template <class... T, class cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cdf(T...) const = delete;
    template <class... T, class ccdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void ccdf(T...) const = delete;
    template <class... T, class log_pmf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pmf(T...) const = delete;
    template <class... T, class entropy_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void entropy(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr I median(approximate_t) const { return median(); }
    constexpr I quantile(double p, approximate_t) const { return quantile(p); }

private:
    friend struct probability::detail::law_access;

    template <class G>
    constexpr I sample(G& g) const {
        return random::uniform_int(low_, high_, g);
    }

    constexpr std::uint64_t span() const noexcept { return detail::span_of(low_, high_); }
    constexpr I offset_by(std::uint64_t d) const noexcept {
        using U = std::make_unsigned_t<I>;
        return static_cast<I>(static_cast<U>(static_cast<U>(low_) + static_cast<U>(d)));
    }
    // n = b − a + 1, up to 2^64, as an exact double-double.
    constexpr probability::detail::double_double count() const noexcept {
        if (span() == ~std::uint64_t{0}) {
            return {0x1p64, 0.0};
        }
        return probability::detail::exact_split(span() + 1);
    }

    I low_;
    I high_;
};

template <exact_real P, law_integer I>
class discrete_uniform<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        I lower = 0;
        I upper = 0;
    };

    constexpr explicit discrete_uniform(parameters q) : low_(q.lower), high_(q.upper) { LEVER_PRE(q.lower <= q.upper); }

    constexpr I lower() const noexcept { return low_; }
    constexpr I upper() const noexcept { return high_; }
    constexpr sets::interval<I> support() const { return sets::interval<I>(low_, high_); }

    // n = b − a + 1.
    constexpr P count() const { return P(P(high_) - P(low_)) + P(1); }
    constexpr P mean() const { return P(P(low_) + P(high_)) / P(2); }
    constexpr P variance() const { return P(count() * count() - P(1)) / P(12); }
    constexpr I median() const { return quantile(P(1) / P(2)); }

    constexpr P pmf(I k) const {
        if (k < low_ || k > high_) {
            return P(0);
        }
        return P(1) / count();
    }
    constexpr P cdf(I k) const {
        if (k < low_) {
            return P(0);
        }
        if (k >= high_) {
            return P(1);
        }
        return P(P(P(k) - P(low_)) + P(1)) / count();
    }
    constexpr P ccdf(I k) const { return P(1) - cdf(k); }
    // The least k with F(k) ≥ p, p in [0, 1]; quantile(0) = a.
    constexpr I quantile(P const& p) const {
        LEVER_PRE(!(p < P(0)) && !(P(1) < p));
        std::uint64_t const d = probability::detail::smallest_true(
            std::uint64_t{0}, std::uint64_t{0}, detail::span_of(low_, high_),
            [&](std::uint64_t offset) { return !(cdf(offset_by(offset)) < p); });
        return offset_by(d);
    }

    // The probability of an interval of ℤ.
    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(discrete_uniform const&, discrete_uniform const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr I median(approximate_t) const { return median(); }
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& p, approximate_t) const { return quantile(p); }

    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    template <class G>
    constexpr I sample(G& g) const {
        return random::uniform_int(low_, high_, g);
    }

    constexpr I offset_by(std::uint64_t d) const noexcept {
        using U = std::make_unsigned_t<I>;
        return static_cast<I>(static_cast<U>(static_cast<U>(low_) + static_cast<U>(d)));
    }

    I low_;
    I high_;
};

// The law over double by default: laws::discrete_uniform({…}).
discrete_uniform(discrete_uniform<>::parameters) -> discrete_uniform<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
