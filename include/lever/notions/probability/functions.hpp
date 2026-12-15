// The functions of the library on random variables, as on arrays (design/decisions.md S26, S35, S48):
// the image of a family by a function. A random variable is a family indexed by the outcomes ω ∈ Ω, an
// array a family indexed by positions; the operations are the same, each family evaluates them its
// way (an array in one loop over its positions, a variable at an outcome).
//
//     namespace proba = lever::probability;
//     proba::variable const X(omega, proba::laws::normal({.mean = 0, .stddev = 1}));
//     auto const Z = lever::exp(X) / (1.0 + lever::exp(X));    // the logistic function of X
//     auto const A = X > 0.0;                                   // an event, {ω : X(ω) > 0}
//     auto const E = lever::equal(N, 3);                        // the event {ω : N(ω) = 3}
//     auto const Y = lever::where(A, X, 0.0);                   // max(X, 0)
//     auto const N = lever::cast<double>(B);                    // a variable of integers, as doubles
//     double const p = proba::probability(A, g, 100000, lever::approximate);   // P(X > 0), estimated
//
// The elementary functions (<lever/elementary_functions>: exp, exp2, expm1, log, log2, log10, log1p, sin,
// cos, tan, atan; atan2 and pow of two variables, or of a variable and a constant) apply to variables
// through the protocol lever_map (S53): X(ω) ↦ f(X(ω)), correctly rounded as on numbers. Evaluated at
// an outcome as every expression of variables; a variable that occurs twice has the same value (R2).
#pragma once

#include <lever/notions/core/pointwise.hpp>
#include <lever/elementary_functions> // lever::exp(X) with <lever/probability> alone: probability depends on elementary
#include <lever/notions/probability/variable.hpp>

#include <concepts>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

namespace detail::variable_functions {

// A constant of the value type T, held as a variable that does not depend on ω.
template <class T, class C>
constexpr probability::detail::constant<T> constant_of(C c) {
    return {probability::detail::constant_value<T>(c)};
}

// where(A, X, Y): X(ω) where A holds, Y(ω) elsewhere.
template <class A, class X, class Y>
class choice {
public:
    using value_type = typename X::value_type;

    constexpr choice(A a, X x, Y y, probability::space const* omega)
        : a_(static_cast<A&&>(a)), x_(static_cast<X&&>(x)), y_(static_cast<Y&&>(y)), space_(omega) {}

    constexpr value_type operator()(probability::outcome const& w) const
        requires requires(A const& a, X const& x, Y const& y) { a(w); x(w); y(w); }
    {
        LEVER_PRE(w.of() == space_);
        return a_(w) ? x_(w) : y_(w);
    }
    constexpr value_type operator()(probability::outcome const& w, approximate_t) const {
        LEVER_PRE(w.of() == space_);
        return a_(w, approximate) ? x_(w, approximate) : y_(w, approximate);
    }
    template <random::source G>
        requires requires(choice const& c, probability::outcome const& w) { c(w); }
    constexpr value_type operator()(G&& g) const {
        return (*this)(probability::outcome(*space_, g));
    }
    template <random::source G>
    constexpr value_type operator()(G&& g, approximate_t) const {
        return (*this)(probability::outcome(*space_, g), approximate);
    }
    constexpr probability::space const* of() const noexcept { return space_; }

private:
    A a_;
    X x_;
    Y y_;
    probability::space const* space_;
};

// An operand of where: a variable, or a constant of the value type.
template <class T, class V>
constexpr auto operand(V const& v) {
    if constexpr (probability::detail::random_variable<V>) {
        return v;
    } else {
        return constant_of<T>(v);
    }
}

} // namespace detail::variable_functions

template <class A, class X, class Y>
struct probability::detail::is_random_variable<lever::detail::variable_functions::choice<A, X, Y>> : std::true_type {};

// Random variables under the protocol lever_map (<lever/notions/core/pointwise.hpp>, design/decisions.md S53):
// the image of a variable by a pure functor f is the variable ω ↦ f(X(ω)), a node of its expression,
// evaluated at an outcome as every expression of variables; with two variables of one space, or a
// variable and a constant of its value type. So every function of lever/elementary_functions applies to
// variables (S48); an approximate functor (lever_approximate: the special functions) is refused, its
// tag could not reach the evaluation.
namespace probability::detail {

template <class F, class... V>
concept variable_function = !requires { typename F::lever_approximate; } && requires(F const& f, V... v) { f(v...); };

template <class F, class X>
    requires random_variable<X> && variable_function<F, typename std::remove_cvref_t<X>::value_type>
constexpr auto lever_map(F const&, X const& x) {
    return expression<op_call<F>, std::remove_cvref_t<X>>(x, x.of());
}

template <class F, class X, class Y>
    requires same_values<X, Y> && variable_function<F, typename std::remove_cvref_t<X>::value_type,
                                                    typename std::remove_cvref_t<X>::value_type>
constexpr auto lever_map(F const&, X const& x, Y const& y) {
    return combine<op_call<F>>(x, y);
}

template <class F, class X, class C>
    requires constant_for<X, C> && variable_function<F, typename std::remove_cvref_t<X>::value_type,
                                                     typename std::remove_cvref_t<X>::value_type>
constexpr auto lever_map(F const&, X const& x, C c) {
    return with_constant<op_call<F>>(x, c);
}

template <class F, class C, class X>
    requires constant_for<X, C> && variable_function<F, typename std::remove_cvref_t<X>::value_type,
                                                     typename std::remove_cvref_t<X>::value_type>
constexpr auto lever_map(F const&, C c, X const& x) {
    return constant_with<op_call<F>>(c, x);
}

} // namespace probability::detail

// The variables themselves live in lever::probability, where(…) in lever::detail::variable_functions:
// the protocol is found from each.
namespace probability {
using detail::lever_map;
}
namespace detail::variable_functions {
using probability::detail::lever_map;
}

// The events {X = Y} and {X ≠ Y}, Y a variable or a constant: lever::equal(N, 3) is {ω : N(ω) = 3}.
// `==` stays the equality of two variables, a bool (design/decisions.md S22, S48): N == 3 is refused.
#define LEVER_VARIABLE_EQUALITY(name, op)                                                                   \
    template <class X, class Y>                                                                             \
        requires probability::detail::same_values<X, Y>                                                     \
    constexpr auto name(X const& x, Y const& y) {                                                           \
        return probability::detail::combine<probability::detail::op>(x, y);                                 \
    }                                                                                                       \
    template <class X, class C>                                                                             \
        requires probability::detail::constant_for<X, C>                                                    \
    constexpr auto name(X const& x, C c) {                                                                  \
        return probability::detail::with_constant<probability::detail::op>(x, c);                           \
    }                                                                                                       \
    template <class C, class X>                                                                             \
        requires probability::detail::constant_for<X, C>                                                    \
    constexpr auto name(C c, X const& x) {                                                                  \
        return probability::detail::constant_with<probability::detail::op>(c, x);                           \
    }
LEVER_VARIABLE_EQUALITY(equal, op_equal)
LEVER_VARIABLE_EQUALITY(not_equal, op_not_equal)
#undef LEVER_VARIABLE_EQUALITY

// static_cast<T> of the values (rule F2 of design/decisions.md S26, as lever::cast on arrays).
template <class T, class X>
    requires probability::detail::random_variable<X>
constexpr auto cast(X const& x) {
    return probability::detail::expression<probability::detail::op_cast<T>, X>(x, x.of());
}

// X where the event A holds, Y elsewhere; X or Y may be a constant of the other's value type.
template <class A, class X, class Y>
    requires probability::detail::event<A> &&
             (probability::detail::random_variable<X> || probability::detail::random_variable<Y>)
constexpr auto where(A const& a, X const& x, Y const& y) {
    if constexpr (probability::detail::random_variable<X>) {
        using T = typename X::value_type;
        auto const second = detail::variable_functions::operand<T>(y);
        if constexpr (probability::detail::random_variable<Y>) {
            static_assert(std::same_as<T, typename Y::value_type>, "where: X and Y have one value type");
            LEVER_PRE(a.of() == x.of() && a.of() == y.of());
        } else {
            LEVER_PRE(a.of() == x.of());
        }
        return detail::variable_functions::choice<A, X, std::remove_cvref_t<decltype(second)>>(a, x, second, a.of());
    } else {
        using T = typename Y::value_type;
        LEVER_PRE(a.of() == y.of());
        auto const first = detail::variable_functions::constant_of<T>(x);
        return detail::variable_functions::choice<A, std::remove_cvref_t<decltype(first)>, Y>(a, first, y, a.of());
    }
}

} // namespace lever

LEVER_FPA_PROTECTED_END
