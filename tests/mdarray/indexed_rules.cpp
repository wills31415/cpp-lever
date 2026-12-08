// The rules of the index notation, refused at compile time (design/decisions.md S21): the guards,
// the lengths, named expressions and targets, the two worlds, narrowing, the identity of axes.
// Each refusal is the absence of the operation, so the traits say it.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace {

using matrix = lever::mdarray<double, lever::dims<2>>;
using vector = lever::mdarray<double, lever::dims<1>>;
using small = lever::mdarray<double, lever::extents<std::size_t, 2, 3>>;
using integers = lever::mdarray<int, lever::dims<1>>;

template <class A, class B>
constexpr bool same(A const&, B const&) {
    return std::is_same_v<A, B>;
}

// Identity: each call gives new axes, in a function, a template and constant evaluation.
template <class T>
constexpr bool distinct_axes(T) {
    auto t = lever::axis();
    auto u = lever::axis();
    auto [a, b] = lever::axis<2>();
    auto [c, d, e] = lever::axis<3>();
    return !same(t, u) && !same(a, b) && !same(a, c) && !same(t, a) && !same(d, e) && !same(c, lever::axes::i);
}
static_assert(distinct_axes(1) && distinct_axes(1.0));
using axis_type = decltype(lever::axis());
static_assert(!std::is_copy_constructible_v<axis_type> && !std::is_move_constructible_v<axis_type> &&
              !std::is_copy_assignable_v<axis_type> && std::is_empty_v<axis_type>);

// No unary plus on an axis (+i is reserved), a unary minus.
template <class A>
concept has_unary_plus = requires(A const& a) { +a; };
template <class A>
concept has_unary_minus = requires(A const& a) { -a; };
static_assert(!has_unary_plus<lever::mdaxis<lever::axes::tags::i>> && has_unary_minus<lever::mdaxis<lever::axes::tags::i>>);

// Each concept takes the arrays as template parameters: an invalid statement makes it false.
template <class M, class V>
constexpr bool rules(M& mat, V& vec) {
    using namespace lever::axes;
    // Valid statements.
    static_assert(requires { mat[i, k] = mat[i, j] * mat[j, k]; });
    static_assert(requires { vec[i] = lever::sum[j](mat[i, j]); });
    static_assert(requires { vec[i] = vec[i] / lever::sum[j](vec[j]); });
    static_assert(requires { mat[i, j] = vec[i] * vec[j]; });
    static_assert(requires { mat[i, j] += vec[i]; });
    // Guard (1): an axis absent on the left appears only once on the right.
    static_assert(!requires { vec[i] = mat[i, j]; });
    static_assert(!requires { mat[i, j] += vec[k]; });
    // No guard (2) any more (design/decisions.md S26): j twice in a function argument and once
    // elsewhere is summed where all its occurrences meet, outside the function.
    auto const f = lever::vectorize([](double x) { return x; });
    static_assert(requires { vec[i] = f(mat[i, j] * vec[j]) * vec[j]; });
    static_assert(requires { vec[i] = f(mat[i, j]) * vec[j]; });
    // Guard (3): an axis bound by a reduction reused on the left or outside it.
    static_assert(!requires { mat[i, j] = lever::sum[j](mat[i, j]); });
    static_assert(!requires { vec[i] = lever::sum[j](mat[i, j]) * vec[j]; });
    // Lengths: an axis that labels no dimension of an array.
    static_assert(!requires { vec[i] = vec[i] * (j + j); });
    // A whole array does not mix with the index notation.
    static_assert(!requires { vec[i] = vec * vec[i]; });
    static_assert(!requires { vec[i] + mat; });
    // A name closes its axes (S26): a named expression is its value with every axis summed — usable
    // when its axes close (i twice), refused when they do not (i once); a named target is refused.
    static_assert(!requires(decltype(vec[i] * 2)& named) { vec[i] = named; });
    static_assert(!requires(decltype(vec[i] * 2)& named) { named + vec[i]; });
    static_assert(!requires(decltype(vec[i])& target) { target = vec[i] * 2; });
    static_assert(requires(decltype(vec[i] * vec[i])& named) { static_cast<double>(named); });
    static_assert(requires(decltype(vec[i] * vec[i])& named) { vec[j] = named * vec[j]; });
    // No arithmetic on axes inside brackets, no unary plus.
    static_assert(!requires { vec[i + 1]; });
    // Rank: as many slots as dimensions.
    static_assert(!requires { mat[i]; } && !requires { vec[i, j]; });
    return true;
}

template <class M, class I>
constexpr bool narrowing(M& mat, I& ints) {
    using namespace lever::axes;
    static_assert(requires { mat[i, j] = 1.0; });
    static_assert(!requires { ints[i] = mat[i, 0] * 2; }, "double into int: refused (S19)");
    // Exact conversions (S26, F2): an int is exactly a double, a double is not an int.
    static_assert(requires { mat[i, j] = ints[i] * ints[j]; } && requires { mat[i, i] = 1; });
    static_assert(!requires { ints[i] = mat[i, 0]; } && !requires { ints[i] = mat[i, 0] < 1.0; },
                  "double into int, a truth value into a number: refused");
    static_assert(requires { ints[i] = ints[i] * 2; });
    return true;
}

template <class S>
constexpr bool static_extents_rule(S& a) {
    using namespace lever::axes;
    static_assert(!requires { a[i, j] = a[j, i]; }, "2 x 3 against 3 x 2: refused at compile time");
    static_assert(requires { a[i, j] = a[i, j] * 2; });
    static_assert(!requires { a[i, i] = 1.0; }, "the diagonal of a 2 x 3 array");
    return true;
}

} // namespace

int main() {
    matrix m(3, 3);
    vector v(3);
    small s;
    integers n(3);
    LEVER_TEST_CHECK(rules(m, v));
    LEVER_TEST_CHECK(narrowing(m, n));
    LEVER_TEST_CHECK(static_extents_rule(s));
    return LEVER_TEST_RESULT();
}
