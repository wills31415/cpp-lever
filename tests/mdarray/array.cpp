// The owning array and its views (design/decisions.md S19): construction, element access, a
// regular type (deep copy, assignment, equality), views of lvalues only.
#include <lever/notions/mdarray/mdarray.hpp>
#include <lever/notions/mdarray/view.hpp>
#include <lever/rational>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>

namespace {

using D2 = lever::dims<2>;
using E23 = lever::extents<std::size_t, 2, 3>;
using M = lever::mdarray<double, D2>;
using M23 = lever::mdarray<double, E23>;
using L = lever::mdarray<double, D2, lever::layout_left>;

// Static extents: no allocation, entirely constexpr.
constexpr bool fixed() {
    M23 a{{1, 2, 3}, {4, 5, 6}};
    M23 b = a; // deep copy
    b[1, 2] = 7;
    if (a[1, 2] != 6 || b[1, 2] != 7 || a == b) return false;
    b = a;
    if (!(a == b) || a.size() != 6 || a.extent(1) != 3) return false;
    M23 z; // zeros
    for (double x : z)
        if (x != 0) return false;
    return M23(E23(), 2.5)[0, 1] == 2.5;
}
static_assert(fixed());
static_assert(sizeof(M23) <= 6 * sizeof(double) + 2 * sizeof(std::size_t));

// Dynamic extents: the heap, constexpr too (transient allocation).
constexpr bool dynamic() {
    M a{{1, 2, 3}, {4, 5, 6}};
    if (a.extent(0) != 2 || a.extent(1) != 3 || a[1, 0] != 4) return false;
    M b(3, 2);
    if (b.size() != 6 || b[2, 1] != 0) return false;
    b = a; // takes the shape of a
    if (!(b == a) || b.extent(0) != 2) return false;
    M c(lever::detail::md::move(b)); // b is left empty
    return c == a && b.empty() && b.extent(0) == 0;
}
static_assert(dynamic());

// Equality across layouts: the same extents and the same element at every position.
constexpr bool layouts() {
    L l(D2(2, 3));
    M r(D2(2, 3));
    for (std::size_t i = 0; i < 2; ++i)
        for (std::size_t j = 0; j < 3; ++j) l[i, j] = r[i, j] = static_cast<double>(10 * i + j);
    if (!(l == r) || l.data()[1] != 10 || r.data()[1] != 1) return false;
    l[1, 1] = 0;
    return !(l == r) && !(M(D2(2, 3)) == M(D2(3, 2)));
}
static_assert(layouts());

// Views: from lvalue arrays only (a view of a temporary would dangle), mutable from a mutable array.
using V = lever::mdarray_view<double, D2>;
using CV = lever::mdarray_view<double const, D2>;
static_assert(std::is_convertible_v<M&, V> && std::is_convertible_v<M&, CV> && std::is_convertible_v<M const&, CV>);
static_assert(!std::is_convertible_v<M const&, V> && !std::is_convertible_v<M&&, CV> && !std::is_convertible_v<M, CV>);
static_assert(std::is_convertible_v<V, CV> && !std::is_convertible_v<CV, V>);
template <class A>
concept view_of_temporary = requires(A&& a) { static_cast<A&&>(a).view(); };
static_assert(!view_of_temporary<M> && view_of_temporary<M&>);
static_assert(std::is_trivially_copyable_v<V>);

// The rank-1 literal does not exist ({3}: one element or the extent 3?).
static_assert(!std::is_constructible_v<lever::mdarray<double, lever::dims<1>>, std::initializer_list<double>>);
// Elements are not narrowed: an array of doubles does not become an array of ints.
static_assert(std::is_constructible_v<lever::mdarray<double, D2>, lever::mdarray<float, D2> const&>);
static_assert(!std::is_constructible_v<lever::mdarray<int, D2>, M const&>);
static_assert(!std::is_convertible_v<lever::mdarray<float, D2> const&, M>);

// A regular type.
static_assert(std::is_copy_constructible_v<M> && std::is_nothrow_move_constructible_v<M> &&
              std::is_nothrow_move_assignable_v<M>);

} // namespace

int main() {
    LEVER_TEST_CHECK(fixed() && dynamic() && layouts());

    // A view writes into the array; a transposed view reads it column by column.
    M a{{1, 2, 3}, {4, 5, 6}};
    V v = a;
    v[0, 2] = 30;
    LEVER_TEST_CHECK(a[0, 2] == 30);
    lever::mdarray_view<double const, D2, lever::layout_left> const t(a.data(), 3, 2);
    LEVER_TEST_CHECK(t[2, 0] == 30 && t[0, 1] == 4 && t.extent(0) == 3);
    // A strided view: the second column.
    std::size_t const s[1] = {3};
    lever::mdarray_view<double, lever::dims<1>, lever::layout_stride> column(
        a.data() + 1, lever::layout_stride::mapping<lever::dims<1>>(lever::dims<1>(2), s));
    LEVER_TEST_CHECK(column[0] == 2 && column[1] == 5 && column.size() == 2);
    // A copy of a view is an array of its own.
    M b(t);
    LEVER_TEST_CHECK(b.extent(0) == 3 && b[2, 0] == 30);
    b[2, 0] = 0;
    LEVER_TEST_CHECK(a[0, 2] == 30);
    lever::mdarray deduced(t);
    static_assert(std::is_same_v<decltype(deduced), M>);
    LEVER_TEST_CHECK(deduced[2, 0] == 30 && deduced[1, 1] == 5);
    // contains: always checked.
    LEVER_TEST_CHECK(a.contains(1, 2) && !a.contains(2, 0) && !a.contains(-1, 0));

    // Elements of a closed exact type, on the heap.
    using Q = lever::rational;
    lever::mdarray<Q, D2> q{{Q(1, 3), Q(2)}, {Q(-1, 2), Q(0)}};
    auto r = q;
    r[0, 0] = Q(1, 6);
    LEVER_TEST_CHECK(q[0, 0] == Q(1, 3) && r[0, 0] == Q(1, 6) && !(q == r));
    r.fill(Q(5, 7));
    LEVER_TEST_CHECK(r[1, 1] == Q(5, 7) && r.size() == 4);
    return LEVER_TEST_RESULT();
}
