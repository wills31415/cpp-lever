// lever::sets::discrete_order<T>: whether the values of T are the integers, so that an interval with
// bounds of type T is a set of integers (]0, 3] = [1, 3] = {1, 2, 3}), not of real numbers. The
// machine integers are (bool is no number); a type of integers declares itself by a specialization
// beside its definition, which every user of the type therefore sees:
//
//     template <> struct lever::sets::discrete_order<lever::integer> : std::true_type {};
//
// Every other type of bounds (rational, floating point) denotes points of the real line.
#pragma once

#include <concepts>
#include <type_traits>

namespace lever::sets {

template <class T>
struct discrete_order : std::bool_constant<std::integral<T> && !std::same_as<std::remove_cv_t<T>, bool>> {};

template <class T>
inline constexpr bool discrete_order_v = discrete_order<std::remove_cv_t<T>>::value;

} // namespace lever::sets
