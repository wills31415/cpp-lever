// lever::undecidable: the exception thrown when a result that was not decided is used as if it
// were (charter §1: no implicit conversion to bool except for proven or refuted, otherwise
// lever::undecidable; §2.1: a comparison that cannot be decided says so). It reports a limit of the
// computation, neither a bug of the caller nor a value absent from a type: a comparison of two
// overlapping enclosures read as a bool, an operation whose argument may lie outside its domain
// (the square root of a number known to lie in [−1, 4]), the correct rounding of a number known too
// loosely to decide it.
//
// It derives from std::exception directly, not from lever::outside_domain: a result absent from the
// domain of an operation (charter §4.4, case 3: lever::outside_domain) and a result not decided are
// distinct outcomes, and `catch (lever::outside_domain const&)` must not take one for the other. It also
// keeps <stdexcept> (413 M instructions of compile time, design/decisions.md S6) out of this library.
#pragma once

#include <exception>

namespace lever {

class undecidable : public std::exception {
public:
    char const* what() const noexcept override {
        return "lever::undecidable: a result that was not decided was used as if it were";
    }
};

} // namespace lever
