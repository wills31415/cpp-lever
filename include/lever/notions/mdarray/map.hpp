// Arrays, views, expressions and axes under the protocol lever_map (<lever/notions/core/pointwise.hpp>,
// design/decisions.md S53): the image of a family by a pure functor is lever::vectorize(f) applied to
// it — an expression evaluated in the one loop of its statement, or a node of the index notation. So
// the functions of lever/elementary_functions and lever/special_functions apply to arrays with the headers of the two
// libraries, in any order.
#pragma once

#include <lever/notions/core/pointwise.hpp>
#include <lever/notions/mdarray/expression.hpp>
#include <lever/notions/mdarray/indexed.hpp>

namespace lever::detail::mdops {

// Found through lever::detail::mdops::operand, the base of every family of mdarray.
template <class F, class... A>
    requires((md::array_like<A> || md::expression<A> || md::indexed<A> || md::axis_like<A>) || ...) &&
            requires(F const& f, A&&... a) { lever::vectorize(f)(md::forward<A>(a)...); }
constexpr auto lever_map(F const& f, A&&... a) {
    return lever::vectorize(f)(md::forward<A>(a)...);
}

} // namespace lever::detail::mdops
