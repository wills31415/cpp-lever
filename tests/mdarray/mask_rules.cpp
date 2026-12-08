// The rules of comparisons and masks, refused at compile time (design/decisions.md S22): == stays
// the equality of two arrays; a mask is not one truth value; a truth value is not a number; a sum of
// truth values is refused in both worlds; integers of different signedness have no lossy common
// value; named expressions and the two worlds mixed are refused, as in S19 and S21. Each refusal is
// the absence of the operation, so the traits say it.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace {

using reals = lever::mdarray<double, lever::dims<1>>;
using ints = lever::mdarray<int, lever::dims<1>>;
using naturals = lever::mdarray<unsigned, lever::dims<1>>;
using truth_array = lever::mdarray<bool, lever::dims<1>>;
using real_mask = decltype(std::declval<reals const&>() < std::declval<reals const&>());

// Whole arrays: the types of the comparisons.
static_assert(std::is_same_v<decltype(std::declval<reals const&>() == std::declval<reals const&>()), bool>);
static_assert(std::is_same_v<decltype(std::declval<reals const&>() != std::declval<reals const&>()), bool>);
static_assert(lever::detail::md::expression<real_mask> && std::is_same_v<real_mask::value_type, bool>);
static_assert(std::is_same_v<decltype(lever::mdarray(std::declval<real_mask>())), truth_array>);

// A mask is not one truth value: neither converted nor tested.
static_assert(!std::is_constructible_v<bool, real_mask> && !std::is_convertible_v<real_mask, bool>);
template <class T>
concept testable = requires(T&& t) {
    static_cast<T&&>(t) ? 1 : 0;
};
static_assert(!testable<real_mask> && !testable<truth_array>);

template <class A>
concept summable = requires(A&& a) { lever::sum(static_cast<A&&>(a)); };
template <class A>
concept multipliable = requires(A&& a) { lever::prod(static_cast<A&&>(a)); };
template <class A>
concept countable = requires(A&& a) { lever::count(static_cast<A&&>(a)); };
template <class A>
concept every_testable = requires(A&& a) { lever::all(static_cast<A&&>(a)); };
template <class A>
concept located = requires(A&& a) { lever::argmin(static_cast<A&&>(a)); };

// A sum or a product of truth values is refused: count them; all, any and count take truth values.
static_assert(!summable<real_mask> && !multipliable<real_mask> && !summable<truth_array&>);
static_assert(countable<real_mask> && every_testable<truth_array&> && !countable<reals&> && !every_testable<ints&>);
static_assert(located<reals&> && located<real_mask> && located<real_mask&>);
static_assert(summable<decltype(std::declval<real_mask>() * std::declval<reals const&>())>, "an Iverson bracket");

template <class A, class B>
concept comparable = requires(A&& a, B&& b) { static_cast<A&&>(a) < static_cast<B&&>(b); };
template <class A, class B>
concept conjoinable = requires(A&& a, B&& b) { static_cast<A&&>(a) && static_cast<B&&>(b); };
template <class A>
concept negatable = requires(A&& a) { !static_cast<A&&>(a); };
template <class A, class B>
concept elementwise_equal = requires(A&& a, B&& b) { lever::equal(static_cast<A&&>(a), static_cast<B&&>(b)); };

// A truth value compares only with a truth value; the connectives take truth values.
static_assert(comparable<reals&, double> && comparable<ints&, unsigned> && comparable<truth_array&, bool>);
static_assert(!comparable<reals&, bool> && !comparable<truth_array&, int> && !elementwise_equal<truth_array&, int>);
static_assert(conjoinable<real_mask, truth_array&> && conjoinable<real_mask, bool> && negatable<truth_array&>);
static_assert(!conjoinable<reals&, reals&> && !conjoinable<real_mask, int> && !negatable<reals&> && !negatable<ints&>);
// Static extents that differ, as for every elementwise operation.
static_assert(!comparable<lever::mdarray<double, lever::extents<std::size_t, 2>>&, lever::mdarray<double, lever::extents<std::size_t, 3>>&>);

template <class C, class A, class B>
concept selectable = requires(C&& c, A&& a, B&& b) {
    lever::where(static_cast<C&&>(c), static_cast<A&&>(a), static_cast<B&&>(b));
};
template <class A, class B>
concept lesser = requires(A&& a, B&& b) { lever::min(static_cast<A&&>(a), static_cast<B&&>(b)); };

// where's condition is a mask, never one truth value (a == b is the equality of the arrays).
static_assert(selectable<real_mask, reals&, double> && selectable<truth_array&, int, reals&>);
static_assert(!selectable<bool, reals&, reals&> && !selectable<reals&, reals&, reals&> && !selectable<ints&, ints&, int>);
// The common value loses nothing: integers of different signedness in an unsigned type are refused.
static_assert(lesser<ints&, int> && lesser<ints&, long long> && lesser<naturals&, unsigned> && lesser<naturals&, long long>);
static_assert(!lesser<ints&, unsigned> && !lesser<naturals&, int> && !selectable<real_mask, ints&, unsigned>);
static_assert(!lesser<truth_array&, int> && lesser<truth_array&, bool>);
static_assert(std::is_same_v<decltype(lever::mdarray(lever::min(std::declval<ints const&>(), 0.5))), reals>);

// Named expressions are operands like named arrays (S26; S19 refused them).
static_assert(countable<real_mask&> && every_testable<real_mask const&> && selectable<real_mask&, double, double>);
static_assert(negatable<real_mask&> && elementwise_equal<real_mask&, real_mask>);

// argmin and argmax along one axis only (a position along it).
template <class A, class B>
concept located_along_two = requires(A const& a, B const& b) { lever::argmin(a, b); };
static_assert(!located_along_two<lever::mdaxis<lever::axes::tags::i>, lever::mdaxis<lever::axes::tags::j>>);
// Between brackets, argmin and argmax take one axis (S26); sum takes several.
template <class R, class... A>
concept reduces_along = requires(R const& r, A const&... a) { r[a...]; };
using axis_i = lever::mdaxis<lever::axes::tags::i>;
using axis_j = lever::mdaxis<lever::axes::tags::j>;
static_assert(reduces_along<decltype(lever::argmin), axis_i> && !reduces_along<decltype(lever::argmin), axis_i, axis_j>);
static_assert(reduces_along<decltype(lever::sum), axis_i, axis_j> && !reduces_along<decltype(lever::sum), axis_i, axis_i>);

// The index notation: each concept takes the arrays as template parameters.
template <class R, class I, class N, class T>
constexpr bool indexed_rules(R& x, I& n, N& u, T& m) {
    auto [i, j] = lever::axis<2>();
    // Comparisons at each position, == included; written into truth values.
    static_assert(requires { m[i] = x[i] < x[i]; });
    static_assert(requires { m[i] = x[i] == 0.5; });
    static_assert(requires { m[i] = !(x[i] != x[i]) && x[i] >= 0.0; });
    static_assert(requires { m[i] = n[i] < 0u; } && requires { m[i] = u[i] == -1; });
    // A truth value is not a number: not written into numbers, not compared with a number.
    static_assert(!requires { x[i] = x[i] < 1.0; });
    static_assert(!requires { m[i] = x[i] < true; } && !requires { m[i] = m[i] == 1; });
    static_assert(!requires { m[i] = x[i] && m[i]; } && !requires { m[i] = !x[i]; });
    // Iverson brackets.
    static_assert(requires { x[i] = (x[i] > 0.0) * x[i]; });
    // A sum of truth values is refused, implicit or explicit; all, any, count take truth values.
    static_assert(!std::is_convertible_v<decltype(x[i] < x[i]), bool>, "if (x[i] < y[i]): a sum of booleans");
    static_assert(!requires { lever::sum[i](x[i] < 0.0); } && !requires { lever::prod[i](m[i]); });
    static_assert(!requires { lever::count[i](x[i]); } && !requires { lever::all[i](n[i]); });
    static_assert(requires { lever::count[i](x[i] < 0.0); } && requires { lever::any[i](m[i]); });
    static_assert(requires { x[i] = 1.0 * lever::count[j](x[j] < x[i]); });
    // argmin and argmax along one axis, of ordered values, into signed positions.
    static_assert(requires { lever::argmax[j](x[j] * x[i]); } && !requires { n[i] = lever::argmax[j](x[j]); },
                  "a std::ptrdiff_t into an int: narrowing");
    // where, min, max: arrays and axes; max(i, j) of two axes is the larger position (S26), the
    // reduction along them is max[i, j](…).
    static_assert(requires { x[i] = lever::where(x[i] > 0.0, x[i], 0.0); });
    static_assert(requires { x[i] = lever::where(i > 2, 1.0, x[i]); });
    static_assert(!requires { x[i] = lever::where(true, x[i], 0.0); });
    static_assert(requires { x[i] = lever::max(x[i], 0.0); } && requires { n[i] = lever::min(n[i], n[i] * 2); });
    static_assert(!requires { n[i] = lever::min(n[i], 0u); }, "int and unsigned: no lossless common value");
    static_assert(requires { double{lever::max[i, j](x[i] * x[j])}; });
    static_assert(requires { x[i] = 1.0 * lever::max(i, j) * x[j]; });
    // The two worlds do not mix; named expressions are refused.
    static_assert(!requires { m[i] = x < x[i]; } && !requires { x[i] = lever::where(x < x, x[i], 0.0); });
    static_assert(!requires { x[i] = lever::max(x, x[i]); });
    static_assert(!requires(decltype(x[i] < 0.0)& named) { m[i] = named && m[i]; });
    static_assert(!requires(decltype(x[i] < 0.0)& named) { lever::count[i](named); });
    static_assert(!requires(decltype(x[i] < 0.0)& named) { x[i] = lever::where(named, x[i], 0.0); });
    return true;
}

} // namespace

int main() {
    reals x(3);
    ints n(3);
    naturals u(3);
    truth_array m(3);
    LEVER_TEST_CHECK(indexed_rules(x, n, u, m));
    return LEVER_TEST_RESULT();
}
