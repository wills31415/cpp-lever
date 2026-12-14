// lever::outside_domain (design/decisions.md S27; charter §4.4, case 3): the exception thrown when the
// result of an operation is absent from its type — a conversion of ±∞ or NaN to an integer, the
// inverse of zero, the square root of a number certainly negative. Not a bug of the caller (that is a
// narrow contract, LEVER_PRE) and not a limit of the computation (lever::undecidable): the value does
// not exist.
//
// It derives from std::exception, as lever::undecidable and lever::shape_mismatch do, and not from
// std::domain_error: <stdexcept> costs 413 M instructions of compile time under GCC (it includes
// <string>), and a type of the same name as the standard's, which it does not derive from, would
// mislead a catch (std::domain_error const&). what() is the message given, a string literal.
#pragma once

#include <exception>

namespace lever {

class outside_domain : public std::exception {
public:
    explicit outside_domain(char const* message) noexcept : message_(message) {}
    char const* what() const noexcept override { return message_; }

private:
    char const* message_;
};

} // namespace lever
