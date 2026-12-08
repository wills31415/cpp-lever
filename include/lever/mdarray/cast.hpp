// lever::cast<T>(…) (design/decisions.md S26, F2): static_cast<T> of each element, in both worlds —
// the visible conversion, which may lose what the exact conversions of an assignment never lose.
//
//     x = lever::cast<double>(n);          // n of int64: rounded to doubles, as written
//     x[i] = lever::cast<double>(n[i]);    // the same in the index notation
//     f = lever::cast<float>(x);           // doubles rounded to floats
//
// Any conversion static_cast allows; the guarantee of the result is that of static_cast<T> on the
// elements. A named expression is refused (S19).
#pragma once

#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/expression.hpp>
#include <lever/mdarray/indexed.hpp>
#include <lever/mdarray/mask.hpp>

namespace lever {

namespace detail::md {

template <class T>
struct cast_op {
    template <class A>
    constexpr auto operator()(A const& a) const -> decltype(static_cast<T>(a)) {
        return static_cast<T>(a);
    }
};

} // namespace detail::md

template <class T, class A>
    requires detail::md::elementwise_operands<detail::md::cast_op<T>, A>
constexpr auto cast(A&& a) {
    return detail::md::make_elementwise(detail::md::cast_op<T>{}, detail::md::forward<A>(a));
}
template <class T, class A>
    requires(detail::md::indexed_call<A> && detail::md::indexed_applies<detail::md::cast_op<T>, A>)
constexpr auto cast(A&& a) {
    return detail::md::make_indexed_node(detail::md::cast_op<T>{}, detail::md::forward<A>(a));
}
template <class T, class A, class a_named_expression_is_refused_write_the_expression_where_it_is_used = void>
    requires(detail::md::refused_operands<A> || detail::md::refused_indexed_operands<A>)
void cast(A&&) = delete;

} // namespace lever
