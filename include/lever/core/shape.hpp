// Shapes known at run time (design/decisions.md S19, S46): the extent whose value is known only at run
// time, and the exception an operation between operands of different run-time shapes raises.
#pragma once

#include <cstddef>
#include <exception>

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

} // namespace lever
