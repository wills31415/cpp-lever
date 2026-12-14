// Shapes known at run time (design/decisions.md S19, S46): the extent whose value is known only at run
// time, and the exception an operation between operands of different run-time shapes raises; the
// protocol of families stored row by row (S51), which lets each library read another's without
// including it.
#pragma once

#include <concepts>
#include <cstddef>
#include <exception>
#include <type_traits>

namespace lever {

// An extent known only at run time (the value of std::dynamic_extent, without <span>).
inline constexpr std::size_t dynamic_extent = static_cast<std::size_t>(-1);

// Raised by an operation between operands whose run-time extents do not fit (`a + b` of arrays, the
// product of matrices): the result is absent (charter §4.4, case 3). Checked always: one comparison
// per dimension, negligible beside the operation. Static extents that do not fit are refused at
// compile time instead.
class shape_mismatch : public std::exception {
public:
    char const* what() const noexcept override { return "lever: operands of shapes that do not fit"; }
};

// The protocol of a family stored contiguously, row by row (design/decisions.md S51): a type that
// declares it, `static constexpr bool lever_row_major = true;`, and offers the static members rank()
// and static_extent(r), and the members extent(r) and data() — a pointer to its first element, the
// others following in row-major order — is seen as an array without copy (lever::as_mdarray,
// <lever/notions/mdarray/view.hpp>). An honest opt-in (charter §4.6): the declaration is the type's promise.
// lever::matrix declares it.
template <class T>
concept contiguous_row_major = requires(T& x, std::size_t r) {
    requires std::remove_cvref_t<T>::lever_row_major;
    { std::remove_cvref_t<T>::rank() } -> std::convertible_to<std::size_t>;
    { std::remove_cvref_t<T>::static_extent(r) } -> std::convertible_to<std::size_t>;
    { x.extent(r) } -> std::convertible_to<std::size_t>;
    requires std::is_pointer_v<decltype(x.data())>;
};

} // namespace lever
