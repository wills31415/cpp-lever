// The protocol of families on which a function applies pointwise (design/decisions.md S53): a family
// — an array, a view, an expression, an axis of lever::mdarray; a random variable of
// lever::probability; a type of the user — defines
//
//     lever_map(f, x…)      // the image of the family by f: f at each of its points, its own way
//
// found by argument-dependent lookup, at instantiation: the order of the includes does not matter,
// and no library includes another. f is a pure functor (S37: `using lever_pure = void`); one argument
// at least is a family, the others are scalars. The functions of <lever/elementary_functions> and
// <lever/special_functions> give each function one overload for every argument with which lever_map
// applies, so a family receives them all; lever::pointwise<F, X…> tells whether it does.
#pragma once

namespace lever {

namespace detail::pointwise {

void lever_map() = delete; // the protocol's name, found through the arguments only

template <class F, class... X>
concept mappable = requires(F const& f, X&&... x) { lever_map(f, static_cast<X&&>(x)...); };

template <class F, class... X>
    requires mappable<F, X...>
constexpr decltype(auto) map(F const& f, X&&... x) {
    return lever_map(f, static_cast<X&&>(x)...);
}

} // namespace detail::pointwise

// Whether the functor F applies pointwise to the arguments X…: some family among them defines
// lever_map for them.
template <class F, class... X>
concept pointwise = detail::pointwise::mappable<F, X...>;

} // namespace lever
