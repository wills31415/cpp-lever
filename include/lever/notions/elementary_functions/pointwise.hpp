// The elementary functions on families (design/decisions.md S26, S35, S53): each function of
// <lever/elementary_functions> applied pointwise to any family that defines the protocol lever_map
// (<lever/notions/core/pointwise.hpp>) — arrays, views, expressions and the index notation of lever::mdarray,
// random variables of lever::probability, a type of the user — with no header beyond the libraries'.
//
//     a = lever::exp(x);                   ≡   a[i] = lever::exp(x[i]);   (x an array)
//     auto const Z = lever::exp(X) / (1.0 + lever::exp(X));             (X a random variable)
//     r = lever::atan2(y, x);  c = lever::pow(x, 2.0);
//
// Each result is the function's on every point — correctly rounded for float and double — evaluated
// the family's way. The functors are pure (lever_pure, S37): an occurrence repeated in a statement,
// reading the same values, is computed once per element.
#pragma once

#include <lever/notions/core/pointwise.hpp>
#include <lever/notions/elementary_functions/exponential.hpp>
#include <lever/notions/elementary_functions/hyperbolic.hpp>
#include <lever/notions/elementary_functions/trigonometric.hpp>

namespace lever {

#define LEVER_ELEMENTARY_POINTWISE_UNARY(name)                                                                  \
    namespace detail::elementary_functions {                                                                    \
    struct name##_function {                                                                                    \
        using lever_pure = void;                                                                                \
        template <class X>                                                                                      \
            requires requires(X const& x) { lever::name(x); }                                                   \
        constexpr auto operator()(X const& x) const {                                                           \
            return lever::name(x);                                                                              \
        }                                                                                                       \
    };                                                                                                          \
    }                                                                                                           \
    template <class A>                                                                                          \
        requires pointwise<detail::elementary_functions::name##_function, A>                                    \
    constexpr auto name(A&& a) {                                                                                \
        return detail::pointwise::map(detail::elementary_functions::name##_function{}, static_cast<A&&>(a));    \
    }

#define LEVER_ELEMENTARY_POINTWISE_BINARY(name)                                                                 \
    namespace detail::elementary_functions {                                                                    \
    struct name##_function {                                                                                    \
        using lever_pure = void;                                                                                \
        template <class X, class Y>                                                                             \
            requires requires(X const& x, Y const& y) { lever::name(x, y); }                                    \
        constexpr auto operator()(X const& x, Y const& y) const {                                               \
            return lever::name(x, y);                                                                           \
        }                                                                                                       \
    };                                                                                                          \
    }                                                                                                           \
    template <class A, class B>                                                                                 \
        requires pointwise<detail::elementary_functions::name##_function, A, B>                                 \
    constexpr auto name(A&& a, B&& b) {                                                                         \
        return detail::pointwise::map(detail::elementary_functions::name##_function{}, static_cast<A&&>(a),     \
                                      static_cast<B&&>(b));                                                     \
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
LEVER_ELEMENTARY_POINTWISE_UNARY(asin)
LEVER_ELEMENTARY_POINTWISE_UNARY(acos)
LEVER_ELEMENTARY_POINTWISE_UNARY(atan)
LEVER_ELEMENTARY_POINTWISE_UNARY(sinh)
LEVER_ELEMENTARY_POINTWISE_UNARY(cosh)
LEVER_ELEMENTARY_POINTWISE_UNARY(tanh)
LEVER_ELEMENTARY_POINTWISE_UNARY(asinh)
LEVER_ELEMENTARY_POINTWISE_UNARY(acosh)
LEVER_ELEMENTARY_POINTWISE_UNARY(atanh)
LEVER_ELEMENTARY_POINTWISE_BINARY(pow)
LEVER_ELEMENTARY_POINTWISE_BINARY(atan2)

#undef LEVER_ELEMENTARY_POINTWISE_UNARY
#undef LEVER_ELEMENTARY_POINTWISE_BINARY

} // namespace lever
