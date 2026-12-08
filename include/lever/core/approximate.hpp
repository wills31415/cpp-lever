// lever::approximate (design/decisions.md S27; charter §2.1): the tag that asks for a guarantee weaker
// than the reference. Without a tag, an operation gives the reference guarantee — correctly rounded
// over floating-point types, exact over an exact field; with lever::approximate, its published bound.
// While the reference does not exist, the call without a tag is refused at compile time, by a deleted
// overload that names the rule:
//
//     double a = lever::exp(x);                      // correctly rounded (the reference)
//     double b = lever::erf(x, lever::approximate);  // within its published bound
//     double c = lever::erf(x);                      // refused: no correctly rounded erf yet
//
// The tag is a value, so a generic algorithm takes the guarantee it is asked for and passes it on.
#pragma once

namespace lever {

struct approximate_t {
    explicit approximate_t() = default;
};

inline constexpr approximate_t approximate{};

} // namespace lever
