// The product measure (design/decisions.md S81): μ₁ ⊗ … ⊗ μₙ, the measure on the product of the spaces
// whose value on a product of sets is the product of the measures of the factors,
// (μ ⊗ ν)(A × B) = μ(A) · ν(B) — which determines it, for σ-finite measures (Folland, Real Analysis,
// 2nd ed., 1999, §2.5; Fubini–Tonelli).
//
//     namespace meas = lever::measure_theory;
//     auto const area = meas::product(meas::lebesgue<rational>, meas::lebesgue<rational>);   // λ ⊗ λ
//     area(sets::product(sets::interval<rational>(0, 2), sets::interval<rational>(0, 3)));   // 6
//     auto const volume = meas::power<3>(meas::lebesgue<rational>);                          // λ³
//     meas::product(P, Q);                    // for laws: the joint law of two independent variables
//
// One notion, as for the sets (notions/sets/product.hpp):
// - the power is a product: power<n>(μ) is the product of n measures μ, and measures what
//   product(μ, …, μ) measures, with the same masses;
// - the product is associative: a factor that is itself a product is spliced in, so that
//   product(product(μ, ν), ρ) is product(μ, ν, ρ);
// - a product measure takes a product of sets however it is written — sets::product(a, b, c) or
//   sets::power<3>(a) —, and the product of one measure is that measure.
//
// The masses multiply in [0, +∞] with 0 · ∞ = 0 (notions/measure_theory/extended.hpp): a set that one
// factor does not see has no mass, whatever the others — (λ ⊗ δ₀)(ℝ × {1}) = ∞ · 0 = 0.
//
// The factors are measures with the same ring of masses, each on its own family of sets: a
// product_measure<F> holds a family F of measures, a std::tuple of measures of different types or a
// std::array of n measures of one type (what power gives). Costs: μ(A) asks each factor once.
#pragma once

#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/measure_theory/measure.hpp>
#include <lever/notions/sets/product.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace lever::measure_theory {

template <class F>
class product_measure;

namespace detail {

template <class T>
inline constexpr bool is_product_measure = false;
template <class F>
inline constexpr bool is_product_measure<product_measure<F>> = true;

// A family of n ≥ 2 measures with the same ring of masses, and the family of their sets.
template <class F>
struct measures_of {
    static constexpr bool valid = false;
};
template <measure M, measure... N>
    requires(sizeof...(N) >= 1) && (std::same_as<typename M::mass_type, typename N::mass_type> && ...)
struct measures_of<std::tuple<M, N...>> {
    static constexpr bool valid = true;
    using mass_type = typename M::mass_type;
    using sets_type = std::tuple<typename M::set_type, typename N::set_type...>;
};
template <measure M, std::size_t n>
    requires(n >= 2)
struct measures_of<std::array<M, n>> {
    static constexpr bool valid = true;
    using mass_type = typename M::mass_type;
    using sets_type = std::array<typename M::set_type, n>;
};

} // namespace detail

template <class F>
class product_measure : public additive_extension {
    static_assert(detail::measures_of<F>::valid,
                  "a product measure holds a std::tuple or a std::array of at least two measures with the same ring of masses");
    static constexpr std::size_t factors = std::tuple_size_v<F>;

public:
    using family_type = F;
    using set_type = sets::product_set<typename detail::measures_of<F>::sets_type>;
    using mass_type = typename detail::measures_of<F>::mass_type;
    using additive_extension::operator();

    // The product of the measures of the family, in their order.
    constexpr explicit product_measure(F const& family) : family_(family) {}

    constexpr F const& family() const noexcept { return family_; }

    // (μ₁ ⊗ … ⊗ μₙ)(A₁ × … × Aₙ) = μ₁(A₁) ⋯ μₙ(Aₙ), for a product of the sets that the factors measure,
    // however its family is written.
    template <class G>
        requires(std::tuple_size_v<G> == factors)
    constexpr extended_nonnegative<mass_type> operator()(sets::product_set<G> const& set) const
        requires requires(F const& family, G const& sets_family) { std::get<0>(family)(std::get<0>(sets_family)); }
    {
        return mass(set.family(), std::make_index_sequence<factors>());
    }

private:
    template <class G, std::size_t... i>
    constexpr extended_nonnegative<mass_type> mass(G const& sets_family, std::index_sequence<i...>) const {
        return (std::get<i>(family_)(std::get<i>(sets_family)) * ...);
    }

    F family_;
};

namespace detail {

// The factors of a measure, as a tuple: those of a product, or the measure alone.
template <measure M>
constexpr std::tuple<M> factors_of(M const& mu) {
    return std::tuple<M>(mu);
}
template <class F>
constexpr auto factors_of(product_measure<F> const& mu) {
    return std::tuple_cat(mu.family());
}

// The product of the measures of a tuple; of one measure, the measure.
template <class M>
constexpr M product_of(std::tuple<M> const& one) {
    return std::get<0>(one);
}
template <class... M>
    requires(sizeof...(M) >= 2)
constexpr product_measure<std::tuple<M...>> product_of(std::tuple<M...> const& family) {
    return product_measure<std::tuple<M...>>(family);
}

template <std::size_t n, class M, std::size_t... i>
constexpr std::array<M, n> copies(M const& mu, std::index_sequence<i...>) {
    return {((void)i, mu)...};
}
template <class T, std::size_t... i>
constexpr auto repeated(T const& family, std::index_sequence<i...>) {
    return std::tuple_cat(((void)i, family)...);
}

} // namespace detail

// μ₁ ⊗ … ⊗ μₙ. The factors that are products are spliced in: the product is associative. Of one
// measure, the measure itself.
template <measure M, measure... N>
constexpr auto product(M const& first, N const&... others) {
    return detail::product_of(std::tuple_cat(detail::factors_of(first), detail::factors_of(others)...));
}

// μ^⊗n = μ ⊗ … ⊗ μ, n ≥ 1: the product of n measures μ, which measures what product(μ, …, μ) measures.
template <std::size_t n, measure M>
    requires(n >= 1)
constexpr auto power(M const& mu) {
    if constexpr (n == 1) {
        return mu;
    } else if constexpr (detail::is_product_measure<M>) {
        return detail::product_of(detail::repeated(detail::factors_of(mu), std::make_index_sequence<n>()));
    } else {
        return product_measure<std::array<M, n>>(detail::copies<n>(mu, std::make_index_sequence<n>()));
    }
}

} // namespace lever::measure_theory
