// lever::cast<T>(…) (design/decisions.md S26, F2): static_cast<T> of each element, in both worlds —
// the visible conversion, which may lose what the exact conversions of an assignment never lose.
//
//     x = lever::cast<double>(n);          // n of int64: rounded to doubles, as written
//     x[i] = lever::cast<double>(n[i]);    // the same in the index notation
//     f = lever::cast<float>(x);           // doubles rounded to floats
//
// Any conversion static_cast allows; the guarantee of the result is that of static_cast<T> on the
// elements.
#pragma once

#include <lever/notions/mdarray/detail/base.hpp>
#include <lever/notions/mdarray/expression.hpp>
#include <lever/notions/mdarray/indexed.hpp>
#include <lever/notions/mdarray/mask.hpp>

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
template <class T, class A, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>
    requires detail::md::refused_indexed_operands<A>
void cast(A&&) = delete;

} // namespace lever
