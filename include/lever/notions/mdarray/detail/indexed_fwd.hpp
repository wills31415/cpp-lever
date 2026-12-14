// What arrays and views need to know of the index notation to offer m[i, j] (design/decisions.md
// S21); its definitions are in <lever/notions/mdarray/indexed.hpp>. Internal.
#pragma once

#include <lever/notions/mdarray/axes.hpp>
#include <lever/notions/mdarray/detail/base.hpp>

#include <type_traits>

namespace lever::detail::md {

// Marks the nodes of the index notation (leaves m[i, j], operations, reductions along axes).
struct indexed_tag {};

template <class T>
concept indexed = std::is_base_of_v<indexed_tag, std::remove_cvref_t<T>>;

// The arguments of m[…] in the index notation: integers and axes, at least one axis.
template <class S>
concept slot_argument = index_integer<std::remove_cvref_t<S>> || axis_like<S>;

template <class... S>
concept with_axes = (slot_argument<S> && ...) && (axis_like<S> || ...);

// The leaf m[i, 0, k] of a view (borrowed) or of a temporary array (owned): indexed.hpp.
template <class View, class... S>
constexpr auto make_borrowed_leaf(View const& view, S const&... slots);
template <class Array, class... S>
constexpr auto make_owned_leaf(Array&& array, S const&... slots);

// (a + b)[i, j]: a whole-array expression read at the positions of the axes (indexed.hpp).
template <class Expression, class... S>
constexpr auto make_expression_leaf(Expression&& e, S const&... slots);

// vectorize(f)(x[i], …): indexed.hpp.
template <class F, class... T>
constexpr auto make_function_node(F const& f, T&&... t);

} // namespace lever::detail::md
