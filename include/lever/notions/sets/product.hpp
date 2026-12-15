// The cartesian product of sets (design/decisions.md S80): A₁ × … × Aₙ, the set of the points
// (x₁, …, xₙ) with xᵢ ∈ Aᵢ.
//
//     namespace sets = lever::sets;
//     auto const r = sets::product(sets::interval<int>(0, 2), sets::interval<int>(0, 3));   // [0, 2] × [0, 3]
//     r.contains(1, 2);                                       // (1, 2) ∈ r
//     r.contains(std::array{1, 2});  r.contains(std::tuple{1, 2});   // the same point
//     sets::power<3>(sets::interval<int>(0, 1));              // [0, 1]³
//     intersection(r, other);  difference(r, other);          // a product; finitely many disjoint products
//
// One notion, as in mathematics:
// - the power is a product: power<n>(A) is the product of n sets A, and equal to product(A, …, A);
// - the product is associative: a factor that is itself a product is spliced in, so that
//   product(product(A, B), C) is product(A, B, C), and a product is one flat list of factors;
// - the set does not choose the type of its points: a point is whatever has n coordinates — the
//   coordinates themselves (r.contains(x, y)), a tuple, a pair, an array, any type that gives its
//   coordinates as the standard library's tuples do. As an interval takes any number that compares
//   with its bounds, and with the same honesty: (x₁, …, xₙ) ∈ A₁ × … × Aₙ is the conjunction of the
//   xᵢ ∈ Aᵢ, a bool, or a lever::tribool when one of them may not be decided.
//
// The factors are any sets — intervals of different bounds (a part of ℝ × ℤ), finite unions, other
// families: a set type gives membership, emptiness, inclusion, intersection, equality, and the empty
// set as its default value. A product of one set is that set.
//
// Normal form: a product with an empty factor is empty, and the empty product has all its factors
// empty; `==` is the equality of sets, whether the factors are written out or repeated.
//
// The products of sets of semirings are a semiring (notions/sets/semiring.hpp): the intersection is
// taken factor by factor, and the difference is the disjoint union, over k, of the
// (A₁ ∩ B₁) × … × (A_{k−1} ∩ B_{k−1}) × D × A_{k+1} × … × Aₙ for D a piece of A_k ∖ B_k — at most the sum of
// the numbers of pieces of the factors' differences (2n for n intervals).
//
// A product_set<F> holds a family F of sets: a std::tuple of sets of different types, or a
// std::array of n sets of one type (what power gives). Its factors are read as those of a tuple
// (structured bindings: auto const& [i, j] = r). Costs: every operation asks each factor once.
#pragma once

#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/logic/tribool.hpp>
#include <lever/notions/sets/finite_union.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace lever::sets {

template <class F>
class product_set;

namespace detail {

// A type of sets, as a factor: regular (its default value the empty set), with emptiness, inclusion
// and intersection.
template <class S>
concept factor = std::regular<S> && requires(S const& a, S const& b) {
    { a.is_empty() } -> std::convertible_to<bool>;
    { a.subset_of(b) } -> std::convertible_to<bool>;
    { intersection(a, b) } -> std::convertible_to<S>;
};

template <class T>
inline constexpr bool is_product = false;
template <class F>
inline constexpr bool is_product<product_set<F>> = true;

// A family of n ≥ 2 factors: a std::tuple or a std::array of sets.
template <class F>
inline constexpr bool is_family = false;
template <factor... S>
    requires(sizeof...(S) >= 2)
inline constexpr bool is_family<std::tuple<S...>> = true;
template <factor S, std::size_t n>
    requires(n >= 2)
inline constexpr bool is_family<std::array<S, n>> = true;

// What has n coordinates, as the standard library's tuples.
template <class P, std::size_t n>
concept point_of_arity = requires { std::tuple_size<std::remove_cvref_t<P>>::value; } &&
                         std::tuple_size<std::remove_cvref_t<P>>::value == n;

// The conjunction of memberships: a bool when all are, a tribool otherwise.
template <class... M>
constexpr auto all_of(M const&... memberships) {
    if constexpr ((std::same_as<M, bool> && ...)) {
        return (memberships && ...);
    } else {
        return (tribool(memberships) && ...);
    }
}

} // namespace detail

template <class F>
class product_set {
    static_assert(detail::is_family<F>, "a product holds a std::tuple or a std::array of at least two sets");
    static constexpr std::size_t factors = std::tuple_size_v<F>;

public:
    using family_type = F;

    // The empty set.
    constexpr product_set() = default;

    // The product of the sets of the family, in their order.
    constexpr explicit product_set(F const& family) : family_(family) { normalize(); }

    constexpr F const& family() const noexcept { return family_; }

    // The product of the whole spaces of the factors (each a line: interval::entire()).
    static constexpr product_set entire()
        requires requires { std::tuple_element_t<0, F>::entire(); }
    {
        return whole(std::make_index_sequence<factors>());
    }

    constexpr bool is_empty() const noexcept { return std::get<0>(family_).is_empty(); }

    // (x₁, …, xₙ) ∈ A₁ × … × Aₙ, the coordinates given one by one …
    template <class... X>
        requires(sizeof...(X) == factors && sizeof...(X) >= 2)
    constexpr auto contains(X const&... x) const {
        return contains_all(std::forward_as_tuple(x...), std::make_index_sequence<factors>());
    }
    // … or as one point that has n coordinates: a tuple, a pair, an array.
    template <detail::point_of_arity<factors> P>
    constexpr auto contains(P const& point) const {
        return contains_all(point, std::make_index_sequence<factors>());
    }

    // A ⊆ B: A is empty, or each factor of A is in that of B.
    constexpr bool subset_of(product_set const& other) const {
        return is_empty() || every(other, std::make_index_sequence<factors>(), [](auto const& a, auto const& b) { return a.subset_of(b); });
    }

    // The equality of sets; of products whose families are written differently too (power<2>(A) and
    // product(A, A)).
    friend constexpr bool operator==(product_set const& first, product_set const& second) {
        return first.every(second, std::make_index_sequence<factors>(), [](auto const& a, auto const& b) { return a == b; });
    }
    template <class G>
        requires(!std::same_as<F, G>) && (std::tuple_size_v<G> == factors)
    friend constexpr bool operator==(product_set const& first, product_set<G> const& second) {
        return first.every(second, std::make_index_sequence<factors>(), [](auto const& a, auto const& b) { return a == b; });
    }

    // A ∩ B: the product of the intersections of the factors.
    friend constexpr product_set intersection(product_set const& first, product_set const& second) {
        return first.meet(second, std::make_index_sequence<factors>());
    }

    // A ∖ B: finitely many products, disjoint (see the head of this file).
    friend constexpr finite_union<product_set> difference(product_set const& first, product_set const& second)
        requires requires(F const& family) { difference(std::get<0>(family), std::get<0>(family)); }
    {
        if (first.is_empty() || second.is_empty()) {
            return finite_union<product_set>(first);
        }
        std::size_t most = 0;
        first.count_pieces(second, std::make_index_sequence<factors>(), most);
        lever::detail::buffer<product_set> pieces(most);
        std::size_t kept = 0;
        first.cut(second, std::make_index_sequence<factors>(), pieces.data(), kept);
        return detail::union_access::of_disjoint(static_cast<lever::detail::buffer<product_set>&&>(pieces), kept);
    }

    // The i-th factor, as std::get<i> of a tuple.
    template <std::size_t i>
    friend constexpr std::tuple_element_t<i, F> const& get(product_set const& p) noexcept {
        return std::get<i>(p.family_);
    }

private:
    template <class>
    friend class product_set;

    // An empty factor empties the product: then every factor is empty.
    constexpr void normalize() {
        bool const empty = std::apply([](auto const&... s) { return (s.is_empty() || ...); }, family_);
        if (empty) {
            family_ = F{};
        }
    }

    template <std::size_t... i>
    static constexpr product_set whole(std::index_sequence<i...>) {
        return product_set(F{std::tuple_element_t<i, F>::entire()...});
    }

    template <class P, std::size_t... i>
    constexpr auto contains_all(P const& point, std::index_sequence<i...>) const {
        using std::get;
        return detail::all_of(get<i>(family_).contains(get<i>(point))...);
    }

    template <class G, std::size_t... i, class Each>
    constexpr bool every(product_set<G> const& other, std::index_sequence<i...>, Each each) const {
        return (each(std::get<i>(family_), std::get<i>(other.family_)) && ...);
    }

    template <std::size_t... i>
    constexpr product_set meet(product_set const& other, std::index_sequence<i...>) const {
        return product_set(F{intersection(std::get<i>(family_), std::get<i>(other.family_))...});
    }

    // The k-th term of the difference: the factors before k met with those of B, a piece of A_k ∖ B_k
    // at k, the factors of A after k.
    template <std::size_t k, std::size_t i, class D>
    constexpr std::tuple_element_t<i, F> term(product_set const& other, D const& piece) const {
        if constexpr (i < k) {
            return intersection(std::get<i>(family_), std::get<i>(other.family_));
        } else if constexpr (i == k) {
            return piece;
        } else {
            return std::get<i>(family_);
        }
    }
    template <std::size_t k, std::size_t... i>
    constexpr void cut_at(product_set const& other, std::index_sequence<i...>, product_set* pieces, std::size_t& kept) const {
        for (auto const& piece : difference(std::get<k>(family_), std::get<k>(other.family_))) {
            product_set const made(F{term<k, i>(other, piece)...});
            if (!made.is_empty()) {
                pieces[kept++] = made;
            }
        }
    }
    template <std::size_t... k>
    constexpr void cut(product_set const& other, std::index_sequence<k...> indices, product_set* pieces, std::size_t& kept) const {
        (cut_at<k>(other, indices, pieces, kept), ...);
    }
    template <std::size_t... k>
    constexpr void count_pieces(product_set const& other, std::index_sequence<k...>, std::size_t& most) const {
        auto const pieces_of = [](auto const& u) { return static_cast<std::size_t>(u.end() - u.begin()); };
        most = (pieces_of(difference(std::get<k>(family_), std::get<k>(other.family_))) + ...);
    }

    F family_{};
};

namespace detail {

// The factors of a set, as a tuple: those of a product, or the set alone.
template <factor S>
constexpr std::tuple<S> factors_of(S const& set) {
    return std::tuple<S>(set);
}
template <class F>
constexpr auto factors_of(product_set<F> const& set) {
    return std::tuple_cat(set.family());
}

// The product of the sets of a tuple; of one set, the set.
template <class S>
constexpr S product_of(std::tuple<S> const& one) {
    return std::get<0>(one);
}
template <class... S>
    requires(sizeof...(S) >= 2)
constexpr product_set<std::tuple<S...>> product_of(std::tuple<S...> const& family) {
    return product_set<std::tuple<S...>>(family);
}

template <std::size_t n, class S, std::size_t... i>
constexpr std::array<S, n> copies(S const& set, std::index_sequence<i...>) {
    return {((void)i, set)...};
}
template <class T, std::size_t... i>
constexpr auto repeated(T const& family, std::index_sequence<i...>) {
    return std::tuple_cat(((void)i, family)...);
}

} // namespace detail

// A₁ × … × Aₙ. The factors that are products are spliced in: the product is associative. Of one set,
// the set itself.
template <class A, class... B>
    requires((detail::factor<A> || detail::is_product<A>) && ... && (detail::factor<B> || detail::is_product<B>))
constexpr auto product(A const& first, B const&... others) {
    return detail::product_of(std::tuple_cat(detail::factors_of(first), detail::factors_of(others)...));
}

// Aⁿ = A × … × A, n ≥ 1: the product of n sets A, equal to product(A, …, A).
template <std::size_t n, class A>
    requires(n >= 1) && (detail::factor<A> || detail::is_product<A>)
constexpr auto power(A const& set) {
    if constexpr (n == 1) {
        return set;
    } else if constexpr (detail::is_product<A>) {
        return detail::product_of(detail::repeated(detail::factors_of(set), std::make_index_sequence<n>()));
    } else {
        return product_set<std::array<A, n>>(detail::copies<n>(set, std::make_index_sequence<n>()));
    }
}

} // namespace lever::sets

// The factors of a product, as those of a tuple.
template <class F>
struct std::tuple_size<lever::sets::product_set<F>> : std::tuple_size<F> {};
template <std::size_t i, class F>
struct std::tuple_element<i, lever::sets::product_set<F>> : std::tuple_element<i, F> {};
