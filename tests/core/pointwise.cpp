// The protocol lever_map (<lever/notions/core/pointwise.hpp>, design/decisions.md S53) from outside the
// library: a family of the user — here a pair of values — that defines lever_map receives every
// function of lever/elementary_functions and lever/special_functions, with nothing in the library knowing it; a type that
// does not is refused, as a family whose functor does not apply to its values.
#include <lever/notions/core/approximate.hpp>
#include <lever/elementary_functions>
#include <lever/special_functions>

#include "../support/check.hpp"

#include <concepts>

namespace user {

// A family of two points.
struct pair {
    double first, second;
};

// The image of a pair: the functor at each point; with a scalar, the scalar at both.
template <class F>
    requires requires(F const& f, double x) { { f(x) } -> std::convertible_to<double>; }
constexpr pair lever_map(F const& f, pair const& p) {
    return {f(p.first), f(p.second)};
}
template <class F>
    requires requires(F const& f, double x) { { f(x, x) } -> std::convertible_to<double>; }
constexpr pair lever_map(F const& f, pair const& p, double c) {
    return {f(p.first, c), f(p.second, c)};
}

struct opaque {}; // no lever_map: not a family

} // namespace user

template <class X>
concept has_exp = requires(X const& x) { lever::exp(x); };
template <class X>
concept has_erf = requires(X const& x) { lever::erf(x, lever::approximate); };

static_assert(lever::pointwise<lever::detail::elementary_functions::exp_function, user::pair>);
static_assert(has_exp<user::pair> && has_erf<user::pair> && !has_exp<user::opaque> && !has_erf<user::opaque>);

constexpr bool at_compile_time() {
    user::pair const p = lever::exp(user::pair{0.0, 1.0});
    return p.first == 1.0 && p.second == lever::exp(1.0);
}
static_assert(at_compile_time());

int main() {
    user::pair const x{0.5, 2.0};
    user::pair const e = lever::exp(x), s = lever::sin(x), q = lever::pow(x, 3.0);
    LEVER_TEST_CHECK(e.first == lever::exp(0.5) && e.second == lever::exp(2.0));
    LEVER_TEST_CHECK(s.first == lever::sin(0.5) && q.second == 8.0);
    user::pair const r = lever::erf(x, lever::approximate);
    LEVER_TEST_CHECK(r.first == lever::erf(0.5, lever::approximate) && r.second == lever::erf(2.0, lever::approximate));
    return LEVER_TEST_RESULT();
}
