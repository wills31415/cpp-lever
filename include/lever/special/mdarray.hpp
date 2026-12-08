// The special functions on arrays and in the index notation (design/decisions.md S26, point 4; S35):
// each function of <lever/special.hpp> applied pointwise, asked for with lever::approximate as on
// numbers (S27).
//
//     p = lever::erfc(x, lever::approximate);          ≡   p[i] = lever::erfc(x[i], lever::approximate);
//     g[i] = lever::gamma_p(a[i], x[i], lever::approximate);
//
// A header of its own, included on purpose: it pulls the arrays. Each result is the function's on
// every element, within its published bound, evaluated in the one loop of the statement.
#pragma once

#include <lever/core/approximate.hpp>
#include <lever/mdarray.hpp>
#include <lever/special.hpp>

namespace lever {

namespace detail::special_arrays {

template <class T>
concept family = md::array_like<T> || md::expression<T> || md::indexed<T> || md::axis_like<T>;

} // namespace detail::special_arrays

// Each function is a pure functor (lever_pure): an occurrence repeated in a statement, reading the
// same values, is computed once per element (design/decisions.md S37).
#define LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                   \
    namespace detail::special_arrays {                                                                          \
    struct name##_function {                                                                                    \
        using lever_pure = void;                                                                                \
        template <class... X>                                                                                   \
        constexpr auto operator()(X const&... x) const {                                                        \
            return lever::name(x..., lever::approximate);                                                       \
        }                                                                                                       \
    };                                                                                                          \
    }

#define LEVER_SPECIAL_POINTWISE_UNARY(name)                                                                     \
    LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                       \
    template <class A>                                                                                          \
        requires detail::special_arrays::family<A>                                                              \
    constexpr auto name(A&& a, approximate_t) {                                                                 \
        return lever::vectorize(detail::special_arrays::name##_function{})(detail::md::forward<A>(a));          \
    }

#define LEVER_SPECIAL_POINTWISE_BINARY(name)                                                                    \
    LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                       \
    template <class A, class B>                                                                                 \
        requires(detail::special_arrays::family<A> || detail::special_arrays::family<B>)                        \
    constexpr auto name(A&& a, B&& b, approximate_t) {                                                          \
        return lever::vectorize(detail::special_arrays::name##_function{})(detail::md::forward<A>(a),           \
                                                                           detail::md::forward<B>(b));          \
    }

#define LEVER_SPECIAL_POINTWISE_TERNARY(name)                                                                   \
    LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                       \
    template <class A, class B, class C>                                                                        \
        requires(detail::special_arrays::family<A> || detail::special_arrays::family<B> ||                      \
                 detail::special_arrays::family<C>)                                                             \
    constexpr auto name(A&& a, B&& b, C&& c, approximate_t) {                                                   \
        return lever::vectorize(detail::special_arrays::name##_function{})(                                     \
            detail::md::forward<A>(a), detail::md::forward<B>(b), detail::md::forward<C>(c));                   \
    }

LEVER_SPECIAL_POINTWISE_UNARY(erf)
LEVER_SPECIAL_POINTWISE_UNARY(erfc)
LEVER_SPECIAL_POINTWISE_UNARY(erf_inv)
LEVER_SPECIAL_POINTWISE_UNARY(erfc_inv)
LEVER_SPECIAL_POINTWISE_UNARY(tgamma)
LEVER_SPECIAL_POINTWISE_UNARY(lgamma)
LEVER_SPECIAL_POINTWISE_UNARY(digamma)
LEVER_SPECIAL_POINTWISE_BINARY(beta)
LEVER_SPECIAL_POINTWISE_BINARY(lbeta)
LEVER_SPECIAL_POINTWISE_BINARY(gamma_p)
LEVER_SPECIAL_POINTWISE_BINARY(gamma_q)
LEVER_SPECIAL_POINTWISE_BINARY(gamma_p_inv)
LEVER_SPECIAL_POINTWISE_BINARY(gamma_q_inv)
LEVER_SPECIAL_POINTWISE_BINARY(cyl_bessel_i)
LEVER_SPECIAL_POINTWISE_TERNARY(ibeta)
LEVER_SPECIAL_POINTWISE_TERNARY(ibetac)
LEVER_SPECIAL_POINTWISE_TERNARY(ibeta_inv)
LEVER_SPECIAL_POINTWISE_TERNARY(ibetac_inv)

#undef LEVER_SPECIAL_POINTWISE_FUNCTOR
#undef LEVER_SPECIAL_POINTWISE_UNARY
#undef LEVER_SPECIAL_POINTWISE_BINARY
#undef LEVER_SPECIAL_POINTWISE_TERNARY

} // namespace lever
