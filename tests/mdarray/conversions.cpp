// From the index notation to an array, explicit conversions and exact ones (design/decisions.md S26:
// E and F2): lever::make_mdarray[i, j](…), lever::cast<T>(…), and the rule that a value is written
// into an element only when the conversion is exact for every value of its type.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>

namespace {

using reals = lever::mdarray<double, lever::dims<1>>;
using matrix = lever::mdarray<double, lever::dims<2>>;
using wide_ints = lever::mdarray<long long, lever::dims<1>>;
using floats = lever::mdarray<float, lever::dims<1>>;
using three = lever::mdarray<double, lever::extents<std::size_t, 3>>;

// make_mdarray: the brackets name the axes of the result, in the order of its dimensions; lengths
// from the arrays, static when theirs are.
void families() {
    auto [i, j] = lever::axis<2>();
    reals a(3), b(4);
    for (std::size_t k = 0; k < 3; ++k) a[k] = static_cast<double>(k);
    for (std::size_t k = 0; k < 4; ++k) b[k] = 10.0 * static_cast<double>(k);

    auto const outer = lever::make_mdarray[i, j](a[i] + b[j]);    // (aᵢ + bⱼ)ᵢⱼ, 3 × 4
    static_assert(std::is_same_v<std::remove_cvref_t<decltype(outer)>::value_type, double>);
    LEVER_TEST_CHECK(outer.extent(0) == 3 && outer.extent(1) == 4);
    auto const transposed = lever::make_mdarray[j, i](outer[i, j]);
    LEVER_TEST_CHECK(transposed.extent(0) == 4 && transposed.extent(1) == 3);
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 4; ++c) {
            LEVER_TEST_CHECK(outer[r, c] == a[r] + b[c]);
            LEVER_TEST_CHECK(transposed[c, r] == outer[r, c]);
        }

    // A product Ax as a new array (j summed), and the diagonal.
    matrix m(3, 3);
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 3; ++c) m[r, c] = static_cast<double>(3 * r + c);
    auto const product = lever::make_mdarray[i](m[i, j] * a[j]);
    auto const diagonal = lever::make_mdarray[i](m[i, i]);
    for (std::size_t r = 0; r < 3; ++r) {
        LEVER_TEST_CHECK(product[r] == m[r, 1] * 1.0 + m[r, 2] * 2.0);
        LEVER_TEST_CHECK(diagonal[r] == m[r, r]);
    }

    // A static extent stays static.
    three s(lever::extents<std::size_t, 3>{});
    auto const doubled = lever::make_mdarray[i](s[i] * 2.0);
    static_assert(std::remove_cvref_t<decltype(doubled)>::extents_type::static_extent(0) == 3);
}

// make_mdarray follows the rules of a statement: the brackets hold distinct axes, each labelling a
// dimension of some array; an axis outside the brackets is summed (guard 1 included).
template <class A, class I, class J>
concept builds = requires(A const& a, I const& i, J const& j) { lever::make_mdarray[i, j](a[i]); };
template <class A, class I, class J>
concept builds_sum = requires(A const& a, I const& i, J const& j) { lever::make_mdarray[i](a[i, j]); };
using axis_i = lever::mdaxis<lever::axes::tags::i>;
using axis_j = lever::mdaxis<lever::axes::tags::j>;
static_assert(!builds<reals, axis_i, axis_j>, "j labels no dimension: its length is unknown");
static_assert(!builds_sum<matrix, axis_i, axis_j>, "j appears once and is not in the brackets: guard 1");
template <class I>
concept repeated = requires(I const& i) { lever::make_mdarray[i, i]; };
static_assert(!repeated<axis_i>);

// cast: the visible conversion, in both worlds.
void casts() {
    auto [i] = lever::axis<1>();
    wide_ints n(3);
    for (std::size_t k = 0; k < 3; ++k) n[k] = (1LL << 60) + static_cast<long long>(k);
    reals x(3);
    x = lever::cast<double>(n);
    LEVER_TEST_CHECK(x[2] == static_cast<double>((1LL << 60) + 2));
    x[i] = lever::cast<double>(n[i] - (1LL << 60));
    LEVER_TEST_CHECK(x[2] == 2.0);
    floats f(3);
    f = lever::cast<float>(x * 0.1);
    LEVER_TEST_CHECK(f[1] == static_cast<float>(0.1));
}

// The exact rule: an int is exactly a double; an int64, a double into a float, a double into an int
// or a truth value into a number are not.
template <class To, class From>
concept writes = requires(To& to, From const& from) { to = from + 0; };
static_assert(writes<reals, lever::mdarray<int, lever::dims<1>>>);
static_assert(!writes<reals, wide_ints> && !writes<floats, reals>);
static_assert(!writes<lever::mdarray<int, lever::dims<1>>, reals>);
template <class To, class From>
concept writes_mask = requires(To& to, From const& from) { to = from < 1.0; };
static_assert(!writes_mask<reals, reals>);

constexpr bool diagonal_of_ones() {
    auto [i] = lever::axis<1>();
    three s(lever::extents<std::size_t, 3>{});
    s[i] = 1; // an int written into doubles: exact
    return s[0] == 1.0 && s[2] == 1.0;
}
static_assert(diagonal_of_ones());

} // namespace

int main() {
    families();
    casts();
    return LEVER_TEST_RESULT();
}
