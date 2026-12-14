// Means shared by the headers of mdarray (design/decisions.md S19). Internal.
//
// The standard headers that would provide these are avoided on purpose: <utility> costs about
// 100 M instructions of compile time more than <type_traits> for std::move, std::forward and
// std::declval (GCC 14), and the library keeps its probe light (S19, compile time).
#pragma once

#include <cstddef>
#include <type_traits>

namespace lever::detail::md {

template <class T>
constexpr T&& forward(std::remove_reference_t<T>& t) noexcept {
    return static_cast<T&&>(t);
}

template <class T>
constexpr std::remove_reference_t<T>&& move(T&& t) noexcept {
    return static_cast<std::remove_reference_t<T>&&>(t);
}

// Declared, never defined: for unevaluated operands only.
template <class T>
std::add_rvalue_reference_t<T> declval() noexcept;

// An integer that can index an array: not bool, not a character type.
template <class T>
concept index_integer =
    std::is_integral_v<T> && !std::is_same_v<std::remove_cv_t<T>, bool> && !std::is_same_v<std::remove_cv_t<T>, char> &&
    !std::is_same_v<std::remove_cv_t<T>, wchar_t> && !std::is_same_v<std::remove_cv_t<T>, char8_t> &&
    !std::is_same_v<std::remove_cv_t<T>, char16_t> && !std::is_same_v<std::remove_cv_t<T>, char32_t>;

// The largest value of an integer type, without <limits>.
template <class T>
constexpr std::make_unsigned_t<T> largest() noexcept {
    using U = std::make_unsigned_t<T>;
    if constexpr (std::is_signed_v<T>) {
        return static_cast<U>(static_cast<U>(~U(0)) >> 1);
    } else {
        return static_cast<U>(~U(0));
    }
}

// value ≥ 0 and value representable in To (the comparison of std::in_range, without <utility>).
template <class To, class From>
constexpr bool fits(From value) noexcept {
    if constexpr (std::is_signed_v<From>) {
        if (value < 0) return false;
    }
    return static_cast<std::make_unsigned_t<From>>(value) <= largest<To>();
}

// Marks the lazy expressions of whole arrays (expression.hpp).
struct expression_tag {};

template <class T>
concept expression = std::is_base_of_v<expression_tag, std::remove_cvref_t<T>>;

} // namespace lever::detail::md

// The operators of arrays live in this namespace, which only the arrays, views and expressions
// associate with (by a base class): argument-dependent lookup finds them for those types alone,
// never for the other types of lever (expression.hpp).
namespace lever::detail::mdops {
struct operand {};
} // namespace lever::detail::mdops
