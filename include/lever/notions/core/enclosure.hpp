// The protocol of enclosures (design/decisions.md S53): a type that declares
// `using lever_enclosure_bounds = F;` and `using lever_enclosure_access = A;`, offers x.lower() and
// x.upper() (values of F), and whose access builds it from two bounds, A::from_bounds(low, high), is an
// enclosure over F for the functions of the library — lever::exp(x) of <lever/elementary_functions> —
// without the domain of the functions including the type's. The access is the type's own, in a detail
// namespace: an enclosure is born from an exact value or from a computation of the library (S14), never
// from bounds a user states. lever::certified<F> declares it.
#pragma once

#include <concepts>
#include <type_traits>

namespace lever {

template <class X>
using enclosure_bounds_t = typename std::remove_cvref_t<X>::lever_enclosure_bounds;

template <class X>
using enclosure_access_t = typename std::remove_cvref_t<X>::lever_enclosure_access;

template <class X>
concept enclosure = requires(X const& x, enclosure_bounds_t<X> b) {
    { x.lower() } -> std::convertible_to<enclosure_bounds_t<X>>;
    { x.upper() } -> std::convertible_to<enclosure_bounds_t<X>>;
    { enclosure_access_t<X>::from_bounds(b, b) } -> std::same_as<std::remove_cvref_t<X>>;
};

} // namespace lever
