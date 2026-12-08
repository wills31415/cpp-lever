// What the reducers mean for arrays and axes (design/decisions.md S26, S28): the hooks of the objects
// lever::sum, prod, min, max, all, any, count, argmin and argmax of <lever/core/reducers.hpp>.
//
//     double s = lever::sum(x);                  // Σ of the elements of a whole array
//     r[i] = lever::sum[j](a[i, j]);             // Σ along j, in the index notation
//     double t = lever::sum[i, j](m[i, j]);      // along two axes
//     r[i] = lever::argmax[j](a[i, j]);          // along one axis only
//     auto n = lever::count[i](x[i] == y[i]);    // of truth values
//     c = lever::max(a, 0.0);  y[i] = lever::max(x[i], 0.0);   // elementwise, a NaN wins
//     h[i, j] = lever::max(i, j);                // the larger of two positions (axes as values)
//
// Between brackets, always axes (an array's, a reduction's); between parentheses, values. The
// meanings are those of <lever/mdarray/reduce.hpp> (whole arrays, a fixed order), of
// <lever/mdarray/mask.hpp> (truth values, extrema) and of <lever/mdarray/indexed.hpp> (along axes).
// Each refusal names its rule (<lever/core/reducers.hpp> says how).
#pragma once

#include <lever/core/reducers.hpp>
#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/detail/typelist.hpp>
#include <lever/mdarray/indexed.hpp>
#include <lever/mdarray/mask.hpp>
#include <lever/mdarray/reduce.hpp>

#include <type_traits>

namespace lever::detail::reducers {

// --- Whole arrays ----------------------------------------------------------------------------------

// Σ and Π, in the order of the pairwise tree.
template <class A>
    requires(md::reducible<A> && !md::truth_reduction<A> && requires(md::reduction_value_t<A> const& x) { x + x; })
constexpr auto lever_reduce(sum_kind, A&& a) {
    return md::sum_of(md::forward<A>(a));
}
template <class A>
    requires(md::reducible<A> && !md::truth_reduction<A> && requires(md::reduction_value_t<A> const& x) { x * x; })
constexpr auto lever_reduce(prod_kind, A&& a) {
    return md::prod_of(md::forward<A>(a));
}
template <class A>
    requires md::truth_reduction<A>
refusal<struct a_sum_of_truth_values_is_refused_count_them_with_lever_count> lever_reduce(sum_kind, A&&);
template <class A>
    requires md::truth_reduction<A>
refusal<struct a_product_of_truth_values_is_refused_use_lever_all> lever_reduce(prod_kind, A&&);

// The least and the greatest element; a NaN wins.
template <class A>
    requires(md::reducible<A> && requires(md::reduction_value_t<A> const& x) { x < x; })
constexpr auto lever_reduce(min_kind, A&& a) {
    return md::min_of(md::forward<A>(a));
}
template <class A>
    requires(md::reducible<A> && requires(md::reduction_value_t<A> const& x) { x < x; })
constexpr auto lever_reduce(max_kind, A&& a) {
    return md::max_of(md::forward<A>(a));
}

// Of truth values (S22): every one holds, some one holds, how many hold.
template <class A>
    requires md::truth_reduction<A>
constexpr bool lever_reduce(all_kind, A&& a) {
    return md::all_of(md::forward<A>(a));
}
template <class A>
    requires md::truth_reduction<A>
constexpr bool lever_reduce(any_kind, A&& a) {
    return md::any_of(md::forward<A>(a));
}
template <class A>
    requires md::truth_reduction<A>
constexpr auto lever_reduce(count_kind, A&& a) {
    return md::count_of(md::forward<A>(a));
}
template <class Kind, class A>
    requires((std::is_same_v<Kind, all_kind> || std::is_same_v<Kind, any_kind> || std::is_same_v<Kind, count_kind>) &&
             md::reducible<A> && !md::truth_reduction<A>)
refusal<struct all_any_and_count_take_truth_values_compare_the_elements_first> lever_reduce(Kind, A&&);

// The position of the least and of the greatest element.
template <class A>
    requires md::ordered_reduction<A>
constexpr auto lever_reduce(argmin_kind, A&& a) {
    return md::argmin_of(md::forward<A>(a));
}
template <class A>
    requires md::ordered_reduction<A>
constexpr auto lever_reduce(argmax_kind, A&& a) {
    return md::argmax_of(md::forward<A>(a));
}

// A named expression is refused (S19): reduce the expression where it is written.
template <class Kind, class A>
    requires md::refused_reduction<A>
refusal<struct a_named_expression_is_refused_reduce_the_expression_where_it_is_written> lever_reduce(Kind, A&&);

// --- Elementwise min and max: arrays, views, expressions and scalars, or the index notation -----

template <class A, class B>
    requires(md::elementwise_operands<md::lesser_op, A, B> ||
             (md::indexed_call<A, B> && md::indexed_applies<md::lesser_op, A, B>))
constexpr auto lever_reduce(min_kind, A&& a, B&& b) {
    return md::lesser_of(md::forward<A>(a), md::forward<B>(b));
}
template <class A, class B>
    requires(md::elementwise_operands<md::greater_of_op, A, B> ||
             (md::indexed_call<A, B> && md::indexed_applies<md::greater_of_op, A, B>))
constexpr auto lever_reduce(max_kind, A&& a, B&& b) {
    return md::greater_of(md::forward<A>(a), md::forward<B>(b));
}
template <class Kind, class A, class B>
    requires((std::is_same_v<Kind, min_kind> || std::is_same_v<Kind, max_kind>) &&
             (md::refused_operands<A, B> || md::refused_indexed_operands<A, B>))
refusal<struct a_named_expression_is_refused_write_the_expression_where_it_is_used> lever_reduce(Kind, A&&, B&&);
template <class Kind, class A, class B>
    requires((std::is_same_v<Kind, min_kind> || std::is_same_v<Kind, max_kind>) && md::mixed_worlds<A, B>)
refusal<struct a_whole_array_does_not_mix_with_the_index_notation_index_it_a_i_j> lever_reduce(Kind, A&&, B&&);

// --- Along axes: the brackets ----------------------------------------------------------------------

template <class Kind, class... A>
    requires((md::axis_like<A> && ...) && md::distinct_axes<A...> && (!md::is_arg_kind<Kind> || sizeof...(A) == 1))
constexpr auto lever_reduce_along(Kind, A const&...) noexcept {
    return md::axis_reducer<Kind, md::tlist<typename A::id_type...>>{};
}
template <class Kind, class... A>
    requires((md::axis_like<A> && ...) && !md::distinct_axes<A...>)
refusal<struct an_axis_appears_twice_between_the_brackets_of_a_reduction> lever_reduce_along(Kind, A const&...);
template <class Kind, class... A>
    requires((md::axis_like<A> && ...) && md::distinct_axes<A...> && md::is_arg_kind<Kind> && sizeof...(A) > 1)
refusal<struct argmin_and_argmax_take_one_axis_nest_them_for_several> lever_reduce_along(Kind, A const&...);

} // namespace lever::detail::reducers
