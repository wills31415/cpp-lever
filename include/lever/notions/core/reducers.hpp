// The reducers of the library (design/decisions.md S26, S28): lever::sum, prod, min, max, all, any,
// count, argmin and argmax, objects whose parentheses take values and whose brackets take axes.
//
//     double s = lever::sum(x);                  // Σ of the elements of a whole array (mdarray)
//     r[i] = lever::sum[j](a[i, j]);             // Σ along j, in the index notation (mdarray)
//     h[i, j] = lever::max(i, j);                // the larger of two positions (mdarray)
//     auto m = lever::max(x, lever::certified<double>(0));   // of two certified numbers (certified)
//
// One object per name for the whole library: a name of namespace lever cannot be both an object and
// a function, so the meanings come from the libraries, each through a hook found by argument-dependent
// lookup in namespace lever::detail::reducers:
//
//     lever_reduce(Kind, arguments…)        what lever::sum(arguments…) means for those arguments
//     lever_reduce_along(Kind, axes…)       what lever::sum[axes…] means
//
// A hook that refuses returns lever::detail::reducers::refusal<Why>, Why a type that names the rule:
// the object's overload is then deleted with Why among its template arguments, so the message names
// the rule (printed by GCC and Clang with the deleted candidate) and the traits say it
// (`requires { lever::sum(a > 0); }` is false). Without a library that gives a meaning, a call matches
// nothing.
//
// The objects are not found by argument-dependent lookup: write lever::min (or a using-declaration),
// as for std::ranges::min. Inside namespace lever they hide a local variable of the same name under
// GCC's -Wshadow and MSVC's C4459: the library names its locals otherwise.
#pragma once

namespace lever {

namespace detail::reducers {

struct sum_kind {};
struct prod_kind {};
struct min_kind {};
struct max_kind {};
struct all_kind {};
struct any_kind {};
struct count_kind {};
struct argmin_kind {};
struct argmax_kind {};

// The answer of a hook that refuses: Why names the rule.
template <class Why>
struct refusal {
    using why = Why;
};
template <class T>
inline constexpr bool is_refusal = false;
template <class Why>
inline constexpr bool is_refusal<refusal<Why>> = true;

template <class T>
T&& declval() noexcept;

template <class Kind, class... A>
concept has_meaning = requires(A&&... a) { lever_reduce(Kind{}, static_cast<A&&>(a)...); };
template <class Kind, class... A>
using meaning_t = decltype(lever_reduce(Kind{}, declval<A>()...));
template <class Kind, class... A>
concept has_axes_meaning = requires(A const&... a) { lever_reduce_along(Kind{}, a...); };
template <class Kind, class... A>
using axes_meaning_t = decltype(lever_reduce_along(Kind{}, declval<A const&>()...));

template <class Kind>
struct reducer {
    template <class... A>
        requires(has_meaning<Kind, A...> && !is_refusal<meaning_t<Kind, A...>>)
    constexpr decltype(auto) operator()(A&&... a) const {
        return lever_reduce(Kind{}, static_cast<A&&>(a)...);
    }
    template <class... A, class Why = typename meaning_t<Kind, A...>::why>
        requires(has_meaning<Kind, A...> && is_refusal<meaning_t<Kind, A...>>)
    void operator()(A&&...) const = delete;

    template <class... A>
        requires(sizeof...(A) > 0 && has_axes_meaning<Kind, A...> && !is_refusal<axes_meaning_t<Kind, A...>>)
    constexpr auto operator[](A const&... a) const {
        return lever_reduce_along(Kind{}, a...);
    }
    template <class... A, class Why = typename axes_meaning_t<Kind, A...>::why>
        requires(sizeof...(A) > 0 && has_axes_meaning<Kind, A...> && is_refusal<axes_meaning_t<Kind, A...>>)
    void operator[](A const&...) const = delete;
};

} // namespace detail::reducers

inline constexpr detail::reducers::reducer<detail::reducers::sum_kind> sum{};
inline constexpr detail::reducers::reducer<detail::reducers::prod_kind> prod{};
inline constexpr detail::reducers::reducer<detail::reducers::min_kind> min{};
inline constexpr detail::reducers::reducer<detail::reducers::max_kind> max{};
inline constexpr detail::reducers::reducer<detail::reducers::all_kind> all{};
inline constexpr detail::reducers::reducer<detail::reducers::any_kind> any{};
inline constexpr detail::reducers::reducer<detail::reducers::count_kind> count{};
inline constexpr detail::reducers::reducer<detail::reducers::argmin_kind> argmin{};
inline constexpr detail::reducers::reducer<detail::reducers::argmax_kind> argmax{};

} // namespace lever
