// The elementary functions on arrays and in the index notation (design/decisions.md S26, point 4; S35):
// each function of <lever/elementary.hpp> applied pointwise — the image of a family by a function.
//
//     a = lever::exp(x);                   ≡   a[i] = lever::exp(x[i]);   ≡   a[i] = lever::exp(x)[i];
//     r = lever::atan2(y, x);  c = lever::pow(x, 2.0);  h[i, j] = lever::exp(-(i + j) * 0.5);
//
// A header of its own, included on purpose (as <lever/elementary/certified.hpp>): it pulls the
// arrays, which the users of the functions on numbers do not pay. Each result is the function's on
// every element — correctly rounded for float and double — evaluated in the one loop of the
// statement, as any expression (lazy; a named one is a live formula). Through lever::vectorize, in
// both worlds: whole arrays, views and expressions (with scalars), or the index notation (with axes,
// whose values are their positions).
#pragma once

#include <lever/elementary.hpp>
#include <lever/mdarray.hpp>

namespace lever {

namespace detail::elementary_arrays {

// An operand that makes the call pointwise: an array, a view, an expression, or the index notation.
template <class T>
concept family = md::array_like<T> || md::expression<T> || md::indexed<T> || md::axis_like<T>;

} // namespace detail::elementary_arrays

// Each function is a pure functor (lever_pure): an occurrence repeated in a statement, reading the
// same values, is computed once per element (design/decisions.md S37).
#define LEVER_ELEMENTARY_POINTWISE_UNARY(name)                                                                  \
    namespace detail::elementary_arrays {                                                                       \
    struct name##_function {                                                                                    \
        using lever_pure = void;                                                                                \
        template <class X>                                                                                      \
        constexpr auto operator()(X const& x) const {                                                           \
            return lever::name(x);                                                                              \
        }                                                                                                       \
    };                                                                                                          \
    }                                                                                                           \
    template <class A>                                                                                          \
        requires detail::elementary_arrays::family<A>                                                           \
    constexpr auto name(A&& a) {                                                                                \
        return lever::vectorize(detail::elementary_arrays::name##_function{})(detail::md::forward<A>(a));       \
    }

#define LEVER_ELEMENTARY_POINTWISE_BINARY(name)                                                                 \
    namespace detail::elementary_arrays {                                                                       \
    struct name##_function {                                                                                    \
        using lever_pure = void;                                                                                \
        template <class X, class Y>                                                                             \
        constexpr auto operator()(X const& x, Y const& y) const {                                               \
            return lever::name(x, y);                                                                           \
        }                                                                                                       \
    };                                                                                                          \
    }                                                                                                           \
    template <class A, class B>                                                                                 \
        requires(detail::elementary_arrays::family<A> || detail::elementary_arrays::family<B>)                  \
    constexpr auto name(A&& a, B&& b) {                                                                         \
        return lever::vectorize(detail::elementary_arrays::name##_function{})(detail::md::forward<A>(a),        \
                                                                              detail::md::forward<B>(b));       \
    }

LEVER_ELEMENTARY_POINTWISE_UNARY(exp)
LEVER_ELEMENTARY_POINTWISE_UNARY(exp2)
LEVER_ELEMENTARY_POINTWISE_UNARY(expm1)
LEVER_ELEMENTARY_POINTWISE_UNARY(log)
LEVER_ELEMENTARY_POINTWISE_UNARY(log2)
LEVER_ELEMENTARY_POINTWISE_UNARY(log10)
LEVER_ELEMENTARY_POINTWISE_UNARY(log1p)
LEVER_ELEMENTARY_POINTWISE_UNARY(sin)
LEVER_ELEMENTARY_POINTWISE_UNARY(cos)
LEVER_ELEMENTARY_POINTWISE_UNARY(tan)
LEVER_ELEMENTARY_POINTWISE_UNARY(atan)
LEVER_ELEMENTARY_POINTWISE_BINARY(pow)
LEVER_ELEMENTARY_POINTWISE_BINARY(atan2)

#undef LEVER_ELEMENTARY_POINTWISE_UNARY
#undef LEVER_ELEMENTARY_POINTWISE_BINARY

} // namespace lever
