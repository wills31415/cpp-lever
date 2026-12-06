// Lists of types, for the algebra of axes at compile time (design/decisions.md S21). Internal.
#pragma once

#include <cstddef>
#include <type_traits>

namespace lever::detail::md {

template <class... T>
struct tlist {
    static constexpr std::size_t size = sizeof...(T);
};

template <class... L>
struct tconcat;
template <>
struct tconcat<> {
    using type = tlist<>;
};
template <class... A>
struct tconcat<tlist<A...>> {
    using type = tlist<A...>;
};
template <class... A, class... B, class... Rest>
struct tconcat<tlist<A...>, tlist<B...>, Rest...> {
    using type = typename tconcat<tlist<A..., B...>, Rest...>::type;
};
template <class... L>
using tconcat_t = typename tconcat<L...>::type;

// The number of occurrences of X in L.
template <class X, class L>
inline constexpr std::size_t tcount = 0;
template <class X, class... T>
inline constexpr std::size_t tcount<X, tlist<T...>> = (std::size_t{std::is_same_v<X, T>} + ... + 0);

template <class X, class L>
inline constexpr bool tcontains = tcount<X, L> > 0;

// Without repetition, in the order of first appearance.
template <class Done, class Todo>
struct tunique_impl;
template <class... D>
struct tunique_impl<tlist<D...>, tlist<>> {
    using type = tlist<D...>;
};
template <class... D, class X, class... Rest>
struct tunique_impl<tlist<D...>, tlist<X, Rest...>> {
    using type = typename tunique_impl<std::conditional_t<tcontains<X, tlist<D...>>, tlist<D...>, tlist<D..., X>>,
                                       tlist<Rest...>>::type;
};
template <class L>
using tunique_t = typename tunique_impl<tlist<>, L>::type;

// The elements of L absent from S (repetitions kept).
template <class L, class S>
struct tminus;
template <class... T, class S>
struct tminus<tlist<T...>, S> {
    using type = tconcat_t<std::conditional_t<tcontains<T, S>, tlist<>, tlist<T>>...>;
};
template <class L, class S>
using tminus_t = typename tminus<L, S>::type;

// The elements of L present in S (repetitions kept).
template <class L, class S>
struct tintersect;
template <class... T, class S>
struct tintersect<tlist<T...>, S> {
    using type = tconcat_t<std::conditional_t<tcontains<T, S>, tlist<T>, tlist<>>...>;
};
template <class L, class S>
using tintersect_t = typename tintersect<L, S>::type;

// The place of X in L (the first one); L.size if absent.
template <class X, class L>
struct tindex;
template <class X>
struct tindex<X, tlist<>> {
    static constexpr std::size_t value = 0;
};
template <class X, class Y, class... T>
struct tindex<X, tlist<Y, T...>> {
    static constexpr std::size_t value = std::is_same_v<X, Y> ? 0 : 1 + tindex<X, tlist<T...>>::value;
};
template <class X, class L>
inline constexpr std::size_t tindex_v = tindex<X, L>::value;

// The first element of a nonempty list.
template <class L>
struct tfirst;
template <class X, class... T>
struct tfirst<tlist<X, T...>> {
    using type = X;
};

// The last element of a nonempty list.
template <class L>
struct tlast;
template <class X>
struct tlast<tlist<X>> {
    using type = X;
};
template <class X, class Y, class... T>
struct tlast<tlist<X, Y, T...>> {
    using type = typename tlast<tlist<Y, T...>>::type;
};

// The places in Axes of the elements of L, as an array (one unused slot when L is empty).
template <class Axes, class L>
struct places;
template <class Axes, class... T>
struct places<Axes, tlist<T...>> {
    static constexpr std::size_t value[sizeof...(T) == 0 ? 1 : sizeof...(T)] = {tindex_v<T, Axes>...};
};

} // namespace lever::detail::md
