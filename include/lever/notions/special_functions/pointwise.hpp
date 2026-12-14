// The special functions on families (design/decisions.md S26, S35, S53): each function of
// <lever/special_functions> applied pointwise to any family that defines the protocol lever_map
// (<lever/notions/core/pointwise.hpp>), asked for with lever::approximate as on numbers (S27).
//
//     p = lever::erfc(x, lever::approximate);          ≡   p[i] = lever::erfc(x[i], lever::approximate);
//     g[i] = lever::gamma_p(a[i], x[i], lever::approximate);
//
// Each result is the function's on every point, within its published bound. The functors are pure
// (S37) and marked approximate (lever_approximate): a family whose evaluation carries the request of
// the reference — a random variable, S48 — refuses them until the tag can reach its evaluation.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/pointwise.hpp>
#include <lever/notions/special_functions/bessel.hpp>
#include <lever/notions/special_functions/beta.hpp>
#include <lever/notions/special_functions/error_function.hpp>
#include <lever/notions/special_functions/gamma.hpp>
#include <lever/notions/special_functions/incomplete_gamma.hpp>

namespace lever {

#define LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                   \
    namespace detail::special_functions {                                                                       \
    struct name##_function {                                                                                    \
        using lever_pure = void;                                                                                \
        using lever_approximate = void;                                                                         \
        template <class... X>                                                                                   \
            requires requires(X const&... x) { lever::name(x..., lever::approximate); }                         \
        constexpr auto operator()(X const&... x) const {                                                        \
            return lever::name(x..., lever::approximate);                                                       \
        }                                                                                                       \
    };                                                                                                          \
    }

#define LEVER_SPECIAL_POINTWISE_UNARY(name)                                                                     \
    LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                       \
    template <class A>                                                                                          \
        requires pointwise<detail::special_functions::name##_function, A>                                       \
    constexpr auto name(A&& a, approximate_t) {                                                                 \
        return detail::pointwise::map(detail::special_functions::name##_function{}, static_cast<A&&>(a));       \
    }

#define LEVER_SPECIAL_POINTWISE_BINARY(name)                                                                    \
    LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                       \
    template <class A, class B>                                                                                 \
        requires pointwise<detail::special_functions::name##_function, A, B>                                    \
    constexpr auto name(A&& a, B&& b, approximate_t) {                                                          \
        return detail::pointwise::map(detail::special_functions::name##_function{}, static_cast<A&&>(a),        \
                                      static_cast<B&&>(b));                                                     \
    }

#define LEVER_SPECIAL_POINTWISE_TERNARY(name)                                                                   \
    LEVER_SPECIAL_POINTWISE_FUNCTOR(name)                                                                       \
    template <class A, class B, class C>                                                                        \
        requires pointwise<detail::special_functions::name##_function, A, B, C>                                 \
    constexpr auto name(A&& a, B&& b, C&& c, approximate_t) {                                                   \
        return detail::pointwise::map(detail::special_functions::name##_function{}, static_cast<A&&>(a),        \
                                      static_cast<B&&>(b), static_cast<C&&>(c));                                \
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
