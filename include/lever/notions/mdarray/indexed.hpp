// The index notation (design/decisions.md S21): statements written with axes, as on the
// blackboard; the left-hand side decides which axes are summed.
//
//     using namespace lever::axes;
//     c[i, k] = a[i, j] * b[j, k];          // j absent on the left: summed (a matrix product)
//     y[i] = A[i, j] * x[j] + b[i];         double n2 = x[i] * x[i];      double t = A[i, i];
//     A[i, i] = 1.0;  y[i, j] *= w[i];      r[i] = lever::sum[j](a[i, j]);
//     h[i, j] = 1.0 / (i + j + 1);          s[i, j] = e[k, k] * lever::kronecker(i, j);
//     m[i] = x[i] < y[i];                   n = lever::count[i](x[i] == y[i]);   (a + b)[i, j]
//
// The left-hand side decides: an axis present on the left is never summed, it is a loop axis,
// elementwise through every operation; an axis absent on the left is summed over the smallest
// subexpression that holds all its occurrences, whatever the operations (S26: guard (2) of S21, a
// pair in an argument of a function with occurrences elsewhere, is removed: the place of the sum is
// defined; `vectorize(f)(x[j] * y[j]) * z[j]` sums outside f). A scalar has a left-hand side without axes
// (`double s = …`). An axis of the left absent on the right is broadcast (`y[i] = 0.0`); an axis
// repeated on the left denotes the diagonal (`A[i, i] = 1.0`). Guards, refused at compile time,
// each with a message naming its rule: (1) an axis absent on the left appears at least twice on
// the right (otherwise reduce it explicitly, `lever::sum[j](…)`): a forgotten axis is never summed
// silently; (3) an axis bound by a reduction appears neither on the left nor outside the reduction;
// every axis labels a dimension of some array (its length), and static
// extents labelled by one axis agree. Dynamic extents labelled by one axis that differ throw
// lever::shape_mismatch, checked once per statement (the result does not exist, charter §4.4).
// Comparisons give truth values at each position (S22, <lever/notions/mdarray/mask.hpp>); a sum of truth
// values, implicit or explicit, is refused: lever::count, all and any say what is meant.
//
// Lazy, used where written: `a[i, j] * b[j, k]` is an expression of its statement, computed by the
// assignment to `c[i, k]`, by the conversion to a scalar, or by a reduction, in one loop nest
// without temporary arrays. It borrows the arrays it reads (a temporary array is moved into it).
// A name closes its axes (S26): `auto e = x[j] * y[j];` is Σⱼ xⱼyⱼ, computed where e is used — as a
// scalar in a statement, or `double s = e;` —, and a named expression whose axes cannot close
// (`auto e = a[j];`, j once) is refused at its use; a named target `auto t = c[i, k];` is refused.
//
// Sums are taken in a fixed order (charter §2.3): the terms in row-major order of the summed axes
// (in the order of their first appearance), combined by the pairwise tree of
// <lever/notions/mdarray/reduce.hpp>, whose leaves are blocks of at most 128 terms: R2 by construction.
// Aliasing between the target and the operands (charter §2.1) is detected once per statement: an
// operand that reads the target's storage elsewhere than at the element written makes the
// statement compute into a temporary first. A value is written only into elements it converts to
// without narrowing (S19): `A[i, i] = 1.0`, not `= 1`, for an array of doubles.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/reducers.hpp>
#include <lever/notions/mdarray/axes.hpp>
#include <lever/notions/mdarray/detail/base.hpp>
#include <lever/notions/mdarray/detail/indexed_fwd.hpp>
#include <lever/notions/mdarray/detail/typelist.hpp>
#include <lever/notions/mdarray/expression.hpp>
#include <lever/notions/mdarray/extents.hpp>
#include <lever/notions/mdarray/mdarray.hpp>
#include <lever/notions/mdarray/reduce.hpp>
#include <lever/notions/mdarray/view.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

// The independence hint asks Clang for vectorization, and Clang warns where it is impossible (a
// sum in the loop, elements that are not machine numbers): expected.
#if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wpass-failed"
#endif

namespace lever {

namespace detail::md {

// --- The data of a statement: positions and lengths of its axes ---------------------------------

template <std::size_t A>
struct axis_positions {
    std::ptrdiff_t v[A == 0 ? 1 : A]{};
};

template <std::size_t A>
struct axis_lengths {
    std::ptrdiff_t n[A == 0 ? 1 : A]{};
    bool known[A == 0 ? 1 : A]{};

    // Every dimension an axis labels has its length (L5 of the old design): the result does not
    // exist otherwise.
    constexpr void bind(std::size_t place, std::ptrdiff_t length) {
        if (known[place]) {
            if (n[place] != length) throw shape_mismatch();
        } else {
            n[place] = length;
            known[place] = true;
        }
    }
};

// The static facts of a statement: its axes (the left-hand side's first), the axes summed
// implicitly, the occurrences of the right-hand side outside explicit reductions; Small: every
// sum and product of the statement has at most pairwise_block terms (one leaf of the pairwise
// tree, computed inline: the statement's loops then make no call, and the compiler keeps the
// operands in registers; measured 4.5 times faster on sums of 3 terms, S21).
// Statics: the static extents labelled by the axes (static_length), which fix the length of a sum
// at compile time (3 × 3 tensors: unrolled).
template <class Axes, class Summed, class Root, class Statics = tlist<>, bool Small = false>
struct context {
    using axes = Axes;
    using summed = Summed;
    using root = Root;
    using statics = Statics;
    static constexpr std::size_t size = Axes::size;
    static constexpr bool small = Small;
    using small_context = context<Axes, Summed, Root, Statics, true>;
};

// --- Slots of a bracket ----------------------------------------------------------------------------

template <class Id>
struct axis_slot {
    using id = Id;
};
struct fixed_slot {};

template <class S>
struct slot_of {
    using type = fixed_slot;
};
template <class S>
    requires axis_like<S>
struct slot_of<S> {
    using type = axis_slot<typename std::remove_cvref_t<S>::id_type>;
};

template <class Slot>
struct slot_axes {
    using type = tlist<>;
};
template <class Id>
struct slot_axes<axis_slot<Id>> {
    using type = tlist<Id>;
};

template <class Id, std::size_t E>
struct static_length {
    using id = Id;
    static constexpr std::size_t value = E;
};

// The static extents labelled by the axes of a bracket, from dimension R on.
template <class Extents, std::size_t R, class... Slots>
struct leaf_static_lengths {
    using type = tlist<>;
};
template <class Extents, std::size_t R, class First, class... Rest>
struct leaf_static_lengths<Extents, R, First, Rest...> {
    using rest = typename leaf_static_lengths<Extents, R + 1, Rest...>::type;
    using type = rest;
};
template <class Extents, std::size_t R, class Id, class... Rest>
struct leaf_static_lengths<Extents, R, axis_slot<Id>, Rest...> {
    using rest = typename leaf_static_lengths<Extents, R + 1, Rest...>::type;
    static constexpr std::size_t extent = Extents::static_extent(R);
    using type = std::conditional_t<extent == dynamic_extent, rest, tconcat_t<tlist<static_length<Id, extent>>, rest>>;
};

// --- Common base of the nodes --------------------------------------------------------------------

template <class Node>
class indexed_base;
template <class Source, class Extents, class Layout, class... Slots>
class indexed_leaf;
template <class T>
class indexed_scalar;
template <class Id>
class indexed_axis;
template <class Op, class... Children>
class indexed_node;

// Anything else is a scalar, the same at every position. A whole array does not mix with the
// index notation (the two worlds: index it, a[i, j]).
template <class T>
concept indexed_scalar_operand = !indexed<T> && !axis_like<T> && !array_like<T> && !expression<T> &&
                                 !is_extents<std::remove_cvref_t<T>> && !is_mdposition<std::remove_cvref_t<T>> &&
                                 !is_mddisplacement<std::remove_cvref_t<T>>;

// Whether a named expression of the index notation closes its axes (S26: a name closes its axes):
// as the right-hand side of a statement without axes, it breaks no rule — every axis summed, each at
// least twice (guard 1). Defined below, with the rules of a statement.
template <class Node>
struct closes_its_axes;

// A named expression that closes its axes: in a statement it is its value, a scalar.
template <class T>
concept closable = indexed<T> && std::is_lvalue_reference_v<T> && closes_its_axes<std::remove_cvref_t<T>>::value;

// An expression of the index notation written in the statement, a named one that closes its axes, or
// an axis (a name, taken as its positions).
template <class T>
concept indexed_operand = (indexed<T> && !std::is_lvalue_reference_v<T>) || closable<T> || axis_like<T>;

template <class T>
concept indexed_operand_rhs = indexed_operand<T> || indexed_scalar_operand<T>;

template <class... T>
concept indexed_operands = (indexed_operand<T> || ...) && (indexed_operand_rhs<T> && ...);

// A named expression that does not close its axes (`auto e = a[j];`: j once): refused, with the rule.
template <class T>
concept named_indexed = indexed<T> && std::is_lvalue_reference_v<T> && !closes_its_axes<std::remove_cvref_t<T>>::value;

template <class... T>
concept refused_indexed_operands = (named_indexed<T> || ...) && ((indexed_operand_rhs<T> || named_indexed<T>) && ...);

template <class... T>
concept mixed_worlds = ((indexed<T> || axis_like<T>) || ...) && ((array_like<T> || expression<T>) || ...);

template <class Node>
constexpr auto evaluate_scalar(Node const& node);

template <class T>
constexpr auto to_indexed(T&& t) {
    using U = std::remove_cvref_t<T>;
    if constexpr (indexed<U> && std::is_lvalue_reference_v<T>) {
        // A named expression closes its axes (S26): its value, computed here, once per statement.
        using value_type = std::remove_cvref_t<decltype(evaluate_scalar(t))>;
        return indexed_scalar<value_type>(evaluate_scalar(t));
    } else if constexpr (indexed<U>) {
        return U(md::move(t));
    } else if constexpr (axis_like<U>) {
        return indexed_axis<typename U::id_type>();
    } else {
        return indexed_scalar<U>(md::forward<T>(t));
    }
}

template <class T>
using indexed_t = decltype(to_indexed(declval<T>()));

template <class T>
using indexed_value_t = typename indexed_t<T>::value_type;

template <class Op, class... T>
concept indexed_applies = requires(Op const& op, indexed_value_t<T> const&... v) { op(v...); };

// Integers of different signedness (S26, F1), as for whole arrays: two operands of the index
// notation (arrays, expressions, axes) are refused; a scalar adopts the other's integer type when it
// fits (narrow contract).
template <class A, class B>
concept indexed_signedness_trap =
    indexed_operand<A> && indexed_operand<B> && unsigned_trap<indexed_value_t<A>, indexed_value_t<B>>;

template <class Other, class T>
constexpr decltype(auto) adopt_indexed(T&& t) {
    if constexpr (indexed_scalar_operand<T> && indexed_operand<Other> &&
                  unsigned_trap<std::remove_cvref_t<T>, indexed_value_t<Other>>) {
        return adopted<indexed_value_t<Other>>(t);
    } else {
        return md::forward<T>(t);
    }
}

template <class Op, class... T>
constexpr auto make_indexed_node(Op op, T&&... t) {
    return indexed_node<Op, indexed_t<T>...>(md::move(op), to_indexed(md::forward<T>(t))...);
}

template <class Ctx, class Node, class P, class L>
constexpr decltype(auto) evaluate(Node const& node, P const& positions, L const& lengths);

template <class Node>
constexpr auto evaluate_scalar(Node const& node);

// A value the conversion of an expression to a scalar may produce (not an array, an expression or
// an axis).
template <class T>
concept scalar_target = !indexed<T> && !axis_like<T> && !array_like<T> && !expression<T> && !std::is_reference_v<T>;

// The verdict of a statement: 0 if valid, otherwise the rule it breaks (statement, below).
template <class Lhs, class LhsStatic, class Rhs>
struct statement;

template <class Lhs, class LhsStatic, class Rhs>
inline constexpr int verdict = statement<Lhs, LhsStatic, Rhs>::verdict;

template <class Node>
struct closes_its_axes {
    static constexpr bool value = verdict<tlist<>, tlist<>, Node> == 0;
};

// The deleted overloads of a statement that breaks a rule: the name of the template parameter is
// the message (printed by GCC; shown by Clang in the note on the deleted declaration).
#define LEVER_MDARRAY_REFUSED_STATEMENTS(declaration, applies, condition)                                        \
    template <class R, class an_axis_bound_by_a_reduction_appears_again_on_the_left_or_outside_it = void>         \
        requires(applies && (condition) == 1)                                                                     \
    declaration = delete;                                                                                         \
    template <class R,                                                                                            \
              class an_axis_absent_on_the_left_appears_once_on_the_right_write_it_on_the_left_or_reduce_it = void> \
        requires(applies && (condition) == 2)                                                                     \
    declaration = delete;                                                                                         \
    template <class R, class an_axis_labels_no_dimension_of_an_array_its_length_is_unknown = void>               \
        requires(applies && (condition) == 4)                                                                     \
    declaration = delete;                                                                                         \
    template <class R, class an_axis_labels_static_extents_that_differ = void>                                   \
        requires(applies && (condition) == 5)                                                                     \
    declaration = delete;                                                                                         \
    template <class R, class a_sum_of_truth_values_is_refused_use_lever_count_all_or_any = void>                  \
        requires(applies && (condition) == 6)                                                                     \
    declaration = delete;

// --- Positions and counts written into floating point (design/decisions.md S26 A.4, F2; S38) -------
//
// An integer is written into a floating-point element only if the conversion is exact for every
// value (F2). Positions and counts are bounded by the lengths: the range of an expression of axes,
// integer constants, +, −, ×, min, max, δ and counts is computed once per statement,
// and the statement writes into doubles when it lies within ±2⁵³ (±2²⁴ for float; narrow contract:
// LEVER_PRE). a[i] = i, h[i, j] = i + j, c[i] = lever::count[j](a[i, j] > 0) write into doubles.

// [lo, hi], or not representable in std::ptrdiff_t (ok false).
struct position_range {
    std::ptrdiff_t lo = 0;
    std::ptrdiff_t hi = 0;
    bool ok = true;
};

namespace position_arithmetic {

inline constexpr std::ptrdiff_t most = PTRDIFF_MAX;
inline constexpr std::ptrdiff_t least = PTRDIFF_MIN;

constexpr bool add(std::ptrdiff_t a, std::ptrdiff_t b, std::ptrdiff_t& r) noexcept {
    if ((b > 0 && a > most - b) || (b < 0 && a < least - b)) return false;
    r = a + b;
    return true;
}
constexpr std::uint64_t magnitude(std::ptrdiff_t a) noexcept {
    return a < 0 ? std::uint64_t(0) - static_cast<std::uint64_t>(a) : static_cast<std::uint64_t>(a);
}
constexpr bool multiply(std::ptrdiff_t a, std::ptrdiff_t b, std::ptrdiff_t& r) noexcept {
    if (a == 0 || b == 0) {
        r = 0;
        return true;
    }
    std::uint64_t const ma = magnitude(a), mb = magnitude(b);
    if (ma > UINT64_MAX / mb) return false;
    std::uint64_t const m = ma * mb;
    bool const negative = (a < 0) != (b < 0);
    if (negative) {
        if (m > magnitude(least)) return false;
        r = m == magnitude(least) ? least : -static_cast<std::ptrdiff_t>(m);
    } else {
        if (m > static_cast<std::uint64_t>(most)) return false;
        r = static_cast<std::ptrdiff_t>(m);
    }
    return true;
}

constexpr position_range sum(position_range a, position_range b) noexcept {
    position_range r;
    r.ok = a.ok && b.ok && add(a.lo, b.lo, r.lo) && add(a.hi, b.hi, r.hi);
    return r;
}
constexpr position_range negation(position_range a) noexcept {
    if (!a.ok || a.lo == least) return {0, 0, false};
    return {-a.hi, -a.lo, true};
}
constexpr position_range product(position_range a, position_range b) noexcept {
    if (!a.ok || !b.ok) return {0, 0, false};
    std::ptrdiff_t p[4]{};
    if (!multiply(a.lo, b.lo, p[0]) || !multiply(a.lo, b.hi, p[1]) || !multiply(a.hi, b.lo, p[2]) ||
        !multiply(a.hi, b.hi, p[3])) {
        return {0, 0, false};
    }
    position_range r{p[0], p[0], true};
    for (std::ptrdiff_t const x : p) {
        r.lo = x < r.lo ? x : r.lo;
        r.hi = x > r.hi ? x : r.hi;
    }
    return r;
}

// The operations whose range follows from their operands' (0: none).
template <class Op>
inline constexpr int kind = 0;
template <>
inline constexpr int kind<add_op> = 1;
template <>
inline constexpr int kind<subtract_op> = 2;
template <>
inline constexpr int kind<multiply_op> = 3;
template <>
inline constexpr int kind<negate_op> = 4;
template <>
inline constexpr int kind<lesser_op> = 5;
template <>
inline constexpr int kind<greater_of_op> = 6;

template <class Op, class... R>
constexpr position_range combine(R... r) noexcept {
    position_range const x[]{r...};
    if constexpr (kind<Op> == 4) {
        return negation(x[0]);
    } else if constexpr (kind<Op> == 1) {
        return sum(x[0], x[1]);
    } else if constexpr (kind<Op> == 2) {
        return sum(x[0], negation(x[1]));
    } else if constexpr (kind<Op> == 3) {
        return product(x[0], x[1]);
    } else if constexpr (kind<Op> == 5) {
        return {x[0].lo < x[1].lo ? x[0].lo : x[1].lo, x[0].hi < x[1].hi ? x[0].hi : x[1].hi, x[0].ok && x[1].ok};
    } else {
        return {x[0].lo > x[1].lo ? x[0].lo : x[1].lo, x[0].hi > x[1].hi ? x[0].hi : x[1].hi, x[0].ok && x[1].ok};
    }
}

// The number of terms of a reduction along Bound: the product of their lengths.
template <class Axes, class L, class... Ids>
constexpr position_range terms(tlist<Ids...>, L const& lengths) noexcept {
    position_range r{1, 1, true};
    ((r.ok = r.ok && multiply(r.hi, lengths.n[tindex_v<Ids, Axes>], r.hi)), ...);
    r.lo = r.hi;
    return r;
}

// Every integer of the range is a value of the floating-point type F.
template <class F>
constexpr bool fits_exactly(position_range r) noexcept {
    if (!r.ok) return false;
    constexpr int digits = std::numeric_limits<F>::digits;
    if constexpr (digits >= 63) {
        return true;
    } else {
        constexpr std::uint64_t limit = std::uint64_t(1) << digits;
        return magnitude(r.lo) <= limit && magnitude(r.hi) <= limit;
    }
}

} // namespace position_arithmetic

// A node whose values are positions or counts: its range is known from the lengths.
template <class Node, class Axes, class L>
concept position_valued = requires(Node const& n, L const& l) {
    { n.template range<Axes>(l) } -> std::same_as<position_range>;
};

// The statement Lhs = Rhs writes positions or counts into floating-point elements T: no implicit sum
// (its range would depend on the focus), every node a position or a count.
template <class T, class Lhs, class LhsStatic, class Rhs>
concept positions_into_floating =
    std::is_floating_point_v<T> && std::is_integral_v<typename Rhs::value_type> &&
    !std::is_same_v<typename Rhs::value_type, bool> && statement<Lhs, LhsStatic, Rhs>::summed::size == 0 &&
    position_valued<Rhs, typename statement<Lhs, LhsStatic, Rhs>::ctx::axes,
                    axis_lengths<statement<Lhs, LhsStatic, Rhs>::ctx::size>>;

template <class Node>
class indexed_base : public indexed_tag, public mdops::operand {
public:
    // A left-hand side without axes: `double s = x[i] * x[i];` (every axis is summed); the same for a
    // named expression, which closes its axes (S26): `auto e = x[j] * y[j]; double s = e;`.
    template <class T>
        requires(scalar_target<T> && verdict<tlist<>, tlist<>, Node> == 0 &&
                 converts_exactly<decltype(evaluate_scalar(declval<Node const&>())), T>)
    constexpr operator T() const {
        return T{evaluate_scalar(static_cast<Node const&>(*this))};
    }
    // A count or a position into a floating-point number, within its exact integers (S38).
    template <class T>
        requires(scalar_target<T> && verdict<tlist<>, tlist<>, Node> == 0 &&
                 !converts_exactly<decltype(evaluate_scalar(declval<Node const&>())), T> &&
                 positions_into_floating<T, tlist<>, tlist<>, Node>)
    constexpr operator T() const {
        Node const& node = static_cast<Node const&>(*this);
        using ctx = typename statement<tlist<>, tlist<>, Node>::ctx;
        axis_lengths<ctx::size> lengths;
        node.template bind<typename ctx::axes>(lengths);
        LEVER_PRE(position_arithmetic::fits_exactly<T>(node.template range<typename ctx::axes>(lengths)));
        return static_cast<T>(evaluate_scalar(node));
    }

    LEVER_MDARRAY_REFUSED_STATEMENTS(operator R() const, scalar_target<R>, (verdict<tlist<>, tlist<>, Node>))
};

// --- Leaves --------------------------------------------------------------------------------------

// The elements of a view, borrowed (the array outlives the statement).
template <class T>
struct borrowed {
    T* pointer;
    constexpr T* data() const noexcept { return pointer; }
    static constexpr bool is_owned = false;
};

// A temporary array, moved into the expression, which owns it: never the target's storage.
template <class Array>
struct owned {
    Array array;
    constexpr typename Array::element_type const* data() const noexcept { return array.data(); }
    static constexpr bool is_owned = true;
};

// m[i, 0, k]: the elements p[o + Σ_a pos(axis_a) · s_a], the integers folded into o.
template <class Source, class Extents, class Layout, class... Slots>
class indexed_leaf : public indexed_base<indexed_leaf<Source, Extents, Layout, Slots...>> {
public:
    using element_type = std::remove_pointer_t<decltype(declval<Source const&>().data())>;
    using value_type = std::remove_cv_t<element_type>;
    using occurrences = tconcat_t<typename slot_axes<Slots>::type...>;
    using children = tlist<>;
    using bound = tlist<>;
    using provided = tunique_t<occurrences>;
    using static_lengths = typename leaf_static_lengths<Extents, 0, Slots...>::type;
    using layout_type = Layout;
    static constexpr bool is_function = false;
    static constexpr std::size_t axis_count = occurrences::size;
    static constexpr bool writable = !Source::is_owned && !std::is_const_v<element_type>;
    static constexpr bool is_owned_leaf = Source::is_owned;

    // The slots of the view's dimensions: integers (narrow contract: each lies in its dimension)
    // and axes.
    template <class Mapping, class... S>
        requires(sizeof...(S) == sizeof...(Slots) && sizeof...(S) > 0)
    constexpr indexed_leaf(Source source, Mapping const& mapping, S const&... slots) : source_(md::move(source)) {
        std::size_t rank = 0, axis = 0;
        (place_slot(mapping, rank++, axis, slots), ...);
    }

    constexpr indexed_leaf(indexed_leaf const&) = default;
    constexpr indexed_leaf(indexed_leaf&&) = default;
    indexed_leaf& operator=(indexed_leaf const&) & = delete;
    constexpr ~indexed_leaf() = default;

    template <class Ctx, class P, class L>
    LEVER_MDARRAY_INLINE constexpr element_type& compute(P const& positions, L const&) const {
        return source_.data()[offset_ + displacement<typename Ctx::axes>(positions)];
    }

    // The place, in the elements, of the positions of the axes of the statement (Axes).
    template <class Axes, class P>
    constexpr std::ptrdiff_t displacement(P const& positions) const noexcept {
        std::ptrdiff_t d = 0;
        for (std::size_t a = 0; a < axis_count; ++a) d += positions.v[places<Axes, occurrences>::value[a]] * stride_[a];
        return d;
    }

    template <class Axes, class L>
    constexpr void bind(L& lengths) const {
        for (std::size_t a = 0; a < axis_count; ++a) lengths.bind(places<Axes, occurrences>::value[a], extent_[a]);
    }

    // The step of each axis of the statement in the elements (a repeated axis: the sum of its
    // strides, the diagonal).
    template <class Axes>
    constexpr void steps(std::ptrdiff_t* out) const noexcept {
        for (std::size_t k = 0; k < Axes::size; ++k) out[k] = 0;
        for (std::size_t a = 0; a < axis_count; ++a) out[places<Axes, occurrences>::value[a]] += stride_[a];
    }

    // The first element read, and one past the last (an empty range when an extent is 0).
    constexpr element_type* first() const noexcept { return source_.data() + offset_; }
    constexpr element_type* end() const noexcept {
        std::ptrdiff_t last = 0;
        for (std::size_t a = 0; a < axis_count; ++a) {
            if (extent_[a] == 0) return first();
            last += (extent_[a] - 1) * stride_[a];
        }
        return first() + last + 1;
    }

    template <class F>
    constexpr void for_each_leaf(F&& f) const {
        f(*this);
    }

    // The same elements, read only (the left-hand side of a compound assignment, reread).
    constexpr auto reread() const {
        using reader = indexed_leaf<borrowed<element_type const>, Extents, Layout, Slots...>;
        return reader(borrowed<element_type const>{source_.data()}, *this);
    }

    // --- The target of a statement: m[i, j] = … ------------------------------------------------

    template <class R>
        requires(writable && indexed_operand_rhs<R> &&
                 verdict<tunique_t<occurrences>, static_lengths, indexed_t<R>> == 0 &&
                 (converts_exactly<indexed_value_t<R>, value_type> ||
                  positions_into_floating<value_type, tunique_t<occurrences>, static_lengths, indexed_t<R>>))
    constexpr void operator=(R&& rhs) && {
        assign(to_indexed(md::forward<R>(rhs)));
    }

    LEVER_MDARRAY_REFUSED_STATEMENTS(void operator=(R&&) &&, (writable && indexed_operand_rhs<R>),
                                     (verdict<tunique_t<occurrences>, static_lengths, indexed_t<R>>))

    // A named target is refused (S19), and a named expression whose axes cannot close (S26).
    template <class a_named_target_is_refused_write_m_i_j_equals_the_expression>
    void operator=(a_named_target_is_refused_write_m_i_j_equals_the_expression&&) & = delete;
    template <class R, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>
        requires named_indexed<R>
    void operator=(R&&) && = delete;

    // m[i, j] op= e is m[i, j] = m[i, j] op e (an axis of the left is never summed).
#define LEVER_MDARRAY_TARGET_COMPOUND(symbol, functor)                                                             \
    template <class R>                                                                                              \
        requires(writable && indexed_operand_rhs<R> &&                                                              \
                 requires(indexed_leaf&& target, R&& rhs) {                                                         \
                     md::move(target) = make_indexed_node(functor{}, target.reread(), md::forward<R>(rhs));         \
                 })                                                                                                 \
    constexpr void operator symbol##=(R&& rhs) && {                                                                 \
        md::move(*this) = make_indexed_node(functor{}, reread(), md::forward<R>(rhs));                              \
    }
    LEVER_MDARRAY_TARGET_COMPOUND(+, add_op)
    LEVER_MDARRAY_TARGET_COMPOUND(-, subtract_op)
    LEVER_MDARRAY_TARGET_COMPOUND(*, multiply_op)
    LEVER_MDARRAY_TARGET_COMPOUND(/, divide_op)
#undef LEVER_MDARRAY_TARGET_COMPOUND

private:
    template <class, class, class, class...>
    friend class indexed_leaf;

    // A reader of the same elements.
    template <class Other>
    constexpr indexed_leaf(Source source, Other const& other) : source_(md::move(source)), offset_(other.offset_) {
        for (std::size_t a = 0; a < axis_count; ++a) {
            stride_[a] = other.stride_[a];
            extent_[a] = other.extent_[a];
        }
    }

    template <class Mapping, class S>
    constexpr void place_slot(Mapping const& mapping, std::size_t rank, std::size_t& axis, S const& slot) {
        auto const extent = static_cast<std::ptrdiff_t>(mapping.extents().extent(rank));
        auto const stride = static_cast<std::ptrdiff_t>(mapping.stride(rank));
        if constexpr (axis_like<S>) {
            stride_[axis] = stride;
            extent_[axis] = extent;
            ++axis;
        } else {
            LEVER_PRE(fits<std::ptrdiff_t>(slot) && static_cast<std::ptrdiff_t>(slot) < extent);
            offset_ += static_cast<std::ptrdiff_t>(slot) * stride;
        }
    }

    template <class Rhs>
    constexpr void assign(Rhs const& rhs) const;
    template <class Ctx, class Lhs, class Outer, class Inner, class Rhs, class L>
    constexpr void write_rows(Rhs const& rhs, L const& lengths, std::size_t total) const;

    Source source_;
    std::ptrdiff_t offset_ = 0;
    std::ptrdiff_t stride_[axis_count == 0 ? 1 : axis_count]{};
    std::ptrdiff_t extent_[axis_count == 0 ? 1 : axis_count]{};
};

// The place of a slot among the axes of a statement; Axes::size for an integer.
template <class Axes, class Slot>
inline constexpr std::size_t slot_place = Axes::size;
template <class Axes, class Id>
inline constexpr std::size_t slot_place<Axes, axis_slot<Id>> = tindex_v<Id, Axes>;

// (a + b)[i, 0]: a whole-array expression, owned, read at the positions of the axes and at the
// integers (S22). Its operands are compared with the target as one range (aliasing): an overlap
// makes the statement compute into a temporary first.
template <class Expression, class... Slots>
class indexed_expression : public indexed_base<indexed_expression<Expression, Slots...>> {
    using extents_alias = typename Expression::extents_type;
    using index_alias = typename extents_alias::index_type;
    static constexpr std::size_t slot_count = sizeof...(Slots);

public:
    using value_type = typename Expression::value_type;
    using occurrences = tconcat_t<typename slot_axes<Slots>::type...>;
    using children = tlist<>;
    using bound = tlist<>;
    using provided = tunique_t<occurrences>;
    using static_lengths = typename leaf_static_lengths<extents_alias, 0, Slots...>::type;
    static constexpr bool is_function = false;

    template <class... S>
        requires(sizeof...(S) == slot_count)
    constexpr explicit indexed_expression(Expression&& e, S const&... slots) : expression_(md::move(e)) {
        std::size_t rank = 0;
        (place_slot(rank++, slots), ...);
    }
    constexpr indexed_expression(indexed_expression const&) = default;
    constexpr indexed_expression(indexed_expression&&) = default;

    template <class Ctx, class P, class L>
    constexpr value_type compute(P const& positions, L const&) const {
        constexpr std::size_t places_of[slot_count] = {slot_place<typename Ctx::axes, Slots>...};
        position<extents_alias> at{};
        for (std::size_t d = 0; d < slot_count; ++d) {
            if (places_of[d] == Ctx::axes::size) {
                at.values[d] = fixed_[d];
            } else {
                at.values[d] = static_cast<index_alias>(positions.v[places_of[d]]);
            }
        }
        return expression_.at(at);
    }
    template <class Axes, class L>
    constexpr void bind(L& lengths) const {
        constexpr std::size_t places_of[slot_count] = {slot_place<Axes, Slots>...};
        for (std::size_t d = 0; d < slot_count; ++d) {
            if (places_of[d] != Axes::size)
                lengths.bind(places_of[d], static_cast<std::ptrdiff_t>(expression_.extents().extent_unchecked(d)));
        }
    }
    template <class F>
    constexpr void for_each_leaf(F&& f) const {
        f(*this);
    }
    constexpr bool overlaps(void const* lo, void const* hi) const noexcept { return expression_.overlaps(lo, hi); }

private:
    template <class S>
    constexpr void place_slot(std::size_t d, S const& slot) {
        if constexpr (axis_like<S>) {
            static_cast<void>(d);
            static_cast<void>(slot);
        } else {
            LEVER_PRE(fits<index_alias>(slot) && static_cast<index_alias>(slot) < expression_.extents().extent_unchecked(d));
            fixed_[d] = static_cast<index_alias>(slot);
        }
    }

    Expression expression_;
    index_alias fixed_[slot_count]{};
};

// A scalar, the same at every position.
template <class T>
class indexed_scalar : public indexed_base<indexed_scalar<T>> {
public:
    using value_type = T;
    using occurrences = tlist<>;
    using children = tlist<>;
    using bound = tlist<>;
    using provided = tlist<>;
    using static_lengths = tlist<>;
    static constexpr bool is_function = false;

    constexpr explicit indexed_scalar(T v) : value_(md::move(v)) {}
    constexpr indexed_scalar(indexed_scalar const&) = default;
    constexpr indexed_scalar(indexed_scalar&&) = default;

    template <class Ctx, class P, class L>
    constexpr T const& compute(P const&, L const&) const noexcept {
        return value_;
    }
    template <class Axes, class L>
        requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
    constexpr position_range range(L const&) const noexcept {
        if constexpr (std::is_unsigned_v<T>) {
            if (value_ > static_cast<std::make_unsigned_t<std::ptrdiff_t>>(PTRDIFF_MAX)) return {0, 0, false};
        } else if constexpr (sizeof(T) > sizeof(std::ptrdiff_t)) {
            if (value_ > PTRDIFF_MAX || value_ < PTRDIFF_MIN) return {0, 0, false};
        }
        auto const v = static_cast<std::ptrdiff_t>(value_);
        return {v, v, true};
    }
    template <class Axes, class L>
    constexpr void bind(L&) const noexcept {}
    template <class F>
    constexpr void for_each_leaf(F&&) const noexcept {}

private:
    T value_;
};

// An axis taken as a value: its positions 0, …, n − 1, of a signed type (i − j is exact).
template <class Id>
class indexed_axis : public indexed_base<indexed_axis<Id>> {
public:
    using value_type = std::ptrdiff_t;
    using occurrences = tlist<Id>;
    using children = tlist<>;
    using bound = tlist<>;
    using provided = tlist<>;
    using static_lengths = tlist<>;
    static constexpr bool is_function = false;

    constexpr indexed_axis() noexcept = default;
    constexpr indexed_axis(indexed_axis const&) = default;
    constexpr indexed_axis(indexed_axis&&) noexcept = default;

    template <class Ctx, class P, class L>
    constexpr std::ptrdiff_t compute(P const& positions, L const&) const noexcept {
        return positions.v[tindex_v<Id, typename Ctx::axes>];
    }
    // Its positions: [0, n − 1].
    template <class Axes, class L>
    constexpr position_range range(L const& lengths) const noexcept {
        std::ptrdiff_t const n = lengths.n[tindex_v<Id, Axes>];
        return {0, n > 0 ? n - 1 : 0, true};
    }
    template <class Axes, class L>
    constexpr void bind(L&) const noexcept {}
    template <class F>
    constexpr void for_each_leaf(F&&) const noexcept {}
};

// δ: 1 where the positions of the two axes are equal, 0 elsewhere.
template <class First, class Second, class T>
class indexed_kronecker : public indexed_base<indexed_kronecker<First, Second, T>> {
public:
    using value_type = T;
    using occurrences = tlist<First, Second>;
    using children = tlist<>;
    using bound = tlist<>;
    using provided = tlist<>;
    using static_lengths = tlist<>;
    static constexpr bool is_function = false;

    constexpr indexed_kronecker() noexcept = default;
    constexpr indexed_kronecker(indexed_kronecker const&) = default;
    constexpr indexed_kronecker(indexed_kronecker&&) noexcept = default;

    template <class Ctx, class P, class L>
    constexpr T compute(P const& positions, L const&) const {
        using axes_list = typename Ctx::axes;
        return positions.v[tindex_v<First, axes_list>] == positions.v[tindex_v<Second, axes_list>] ? T(1) : T(0);
    }
    template <class Axes, class L>
        requires(std::is_integral_v<T> && !std::is_same_v<T, bool>)
    constexpr position_range range(L const&) const noexcept {
        return {0, 1, true};
    }
    template <class Axes, class L>
    constexpr void bind(L&) const noexcept {}
    template <class F>
    constexpr void for_each_leaf(F&&) const noexcept {}
};

// --- Operations ----------------------------------------------------------------------------------

// A function of the user (vectorize).
template <class F>
struct function_op {
    F f;
    static constexpr bool is_function = true;
    template <class... T>
    constexpr auto operator()(T const&... t) const -> decltype(f(t...)) {
        return f(t...);
    }
};
template <class F>
struct calls_a_function<function_op<F>> : std::true_type {}; // no forced vectorization (expression.hpp)

template <class Op>
inline constexpr bool op_is_function = requires { Op::is_function; };

template <class Op, class... Children>
class indexed_node : public indexed_base<indexed_node<Op, Children...>> {
public:
    using children = tlist<Children...>;
    using occurrences = tconcat_t<typename Children::occurrences...>;
    using bound = tconcat_t<typename Children::bound...>;
    using provided = tunique_t<tconcat_t<typename Children::provided...>>;
    using static_lengths = tconcat_t<typename Children::static_lengths...>;
    using value_type = std::remove_cvref_t<decltype(declval<Op const&>()(declval<typename Children::value_type const&>()...))>;
    static constexpr bool is_function = op_is_function<Op>;

    constexpr indexed_node(Op op, Children&&... c) : op_(md::move(op)), children_(md::move(c)...) {}
    constexpr indexed_node(indexed_node const&) = default;
    constexpr indexed_node(indexed_node&&) = default;

    template <class Ctx, class P, class L>
    LEVER_MDARRAY_INLINE constexpr auto compute(P const& positions, L const& lengths) const {
        return children_.apply([&](auto const&... c) { return op_(evaluate<Ctx>(c, positions, lengths)...); });
    }
    template <class Axes, class L>
        requires(position_arithmetic::kind<Op> != 0 && (position_valued<Children, Axes, L> && ...))
    constexpr position_range range(L const& lengths) const noexcept {
        return children_.apply(
            [&](auto const&... c) { return position_arithmetic::combine<Op>(c.template range<Axes>(lengths)...); });
    }
    template <class Axes, class L>
    constexpr void bind(L& lengths) const {
        children_.apply([&](auto const&... c) {
            (c.template bind<Axes>(lengths), ...);
            return 0;
        });
    }
    template <class F>
    constexpr void for_each_leaf(F&& f) const {
        children_.apply([&](auto const&... c) {
            (c.for_each_leaf(f), ...);
            return 0;
        });
    }

private:
    Op op_;
    operands<Children...> children_;
};

// --- Reductions along axes -----------------------------------------------------------------------

// The kinds of the reducers of <lever/notions/core/reducers.hpp>: Σ, Π, min, max; of truth values (S22),
// every one holds, some one holds, how many hold; the position of the least, of the greatest value
// along one axis.
using reducers::sum_kind;
using reducers::prod_kind;
using reducers::min_kind;
using reducers::max_kind;
using reducers::all_kind;
using reducers::any_kind;
using reducers::count_kind;
using reducers::argmin_kind;
using reducers::argmax_kind;

template <class Kind>
inline constexpr bool is_truth_kind =
    std::is_same_v<Kind, all_kind> || std::is_same_v<Kind, any_kind> || std::is_same_v<Kind, count_kind>;
template <class Kind>
inline constexpr bool is_arg_kind = std::is_same_v<Kind, argmin_kind> || std::is_same_v<Kind, argmax_kind>;

template <class Kind, class V>
struct reduced {
    using type = V;
};
template <class V>
struct reduced<sum_kind, V> {
    using type = std::remove_cvref_t<decltype(declval<V const&>() + declval<V const&>())>;
};
template <class V>
struct reduced<prod_kind, V> {
    using type = std::remove_cvref_t<decltype(declval<V const&>() * declval<V const&>())>;
};
template <class V>
struct reduced<all_kind, V> {
    using type = bool;
};
template <class V>
struct reduced<any_kind, V> {
    using type = bool;
};
// A number of positions, and a position along an axis: of the signed type of the axes' positions.
template <class V>
struct reduced<count_kind, V> {
    using type = std::ptrdiff_t;
};
template <class V>
struct reduced<argmin_kind, V> {
    using type = std::ptrdiff_t;
};
template <class V>
struct reduced<argmax_kind, V> {
    using type = std::ptrdiff_t;
};

// The terms a reduction of this kind takes: truth values for all, any and count; never truth values
// for sum and prod (a sum of booleans is refused: count them); ordered values for the others.
template <class Kind, class V>
constexpr bool takes_terms() noexcept {
    if constexpr (is_truth_kind<Kind>) {
        return std::is_same_v<V, bool>;
    } else if constexpr (std::is_same_v<Kind, sum_kind> || std::is_same_v<Kind, prod_kind>) {
        return !std::is_same_v<V, bool>;
    } else {
        return requires(V const& x) { x < x; };
    }
}

// The reduction of f(positions) along the axes Along of the statement: their positions in
// row-major order (the order of Along); sums and products by the pairwise tree, min and max in
// that order (a NaN wins).
// The static extent labelled by the axis Id among Statics, or dynamic_extent.
template <class Id, class Statics>
struct static_length_of {
    static constexpr std::size_t value = dynamic_extent;
};
template <class Id, class First, class... Rest>
struct static_length_of<Id, tlist<First, Rest...>> {
    static constexpr std::size_t value =
        std::is_same_v<typename First::id, Id> ? First::value : static_length_of<Id, tlist<Rest...>>::value;
};

// The number of terms of a reduction along Along, when every length is static; 0 otherwise.
template <class Statics, class Along>
struct static_total;
template <class Statics, class... Id>
struct static_total<Statics, tlist<Id...>> {
    static constexpr bool known = ((static_length_of<Id, Statics>::value != dynamic_extent) && ...);
    static constexpr std::size_t value = known ? (std::size_t{1} * ... * static_length_of<Id, Statics>::value) : 0;
};

template <class Kind, class Ctx, class Along, class P, class L, class F>
LEVER_MDARRAY_INLINE constexpr auto reduce_along(P const& positions, L const& lengths, F const& f) {
    constexpr std::size_t axis_count = Along::size;
    constexpr auto const& where = places<typename Ctx::axes, Along>::value;
    constexpr std::size_t known_total = static_total<typename Ctx::statics, Along>::value;
    std::size_t total = known_total;
    if constexpr (known_total == 0) {
        total = 1;
        for (std::size_t k = 0; k < axis_count; ++k) total *= static_cast<std::size_t>(lengths.n[where[k]]);
    }
    auto const term = [&f, &lengths, start = positions](std::size_t t) -> decltype(auto) {
        P q = start;
        if constexpr (axis_count == 1) {
            static_cast<void>(lengths);
            q.v[where[0]] = static_cast<std::ptrdiff_t>(t);
        } else {
            for (std::size_t k = axis_count; k-- > 0;) {
                auto const n = static_cast<std::size_t>(lengths.n[where[k]]);
                q.v[where[k]] = static_cast<std::ptrdiff_t>(t % n);
                t /= n;
            }
        }
        return f(q);
    };
    using value_alias = std::remove_cvref_t<decltype(f(positions))>;
    using result = typename reduced<Kind, value_alias>::type;
    if constexpr (std::is_same_v<Kind, sum_kind> || std::is_same_v<Kind, prod_kind>) {
        using op_type = std::conditional_t<std::is_same_v<Kind, sum_kind>, add_op, multiply_op>;
        if (total == 0) return std::is_same_v<Kind, sum_kind> ? result() : result(1);
        if constexpr (Ctx::small) {
            return pairwise_leaf<result>(term, 0, total, op_type{});
        } else {
            return pairwise<result>(term, 0, total, op_type{});
        }
    } else if constexpr (std::is_same_v<Kind, all_kind>) {
        bool every = true;
        for (std::size_t t = 0; t < total && every; ++t) every = term(t);
        return every;
    } else if constexpr (std::is_same_v<Kind, any_kind>) {
        bool some = false;
        for (std::size_t t = 0; t < total && !some; ++t) some = term(t);
        return some;
    } else if constexpr (std::is_same_v<Kind, count_kind>) {
        std::ptrdiff_t holding = 0;
        for (std::size_t t = 0; t < total; ++t) {
            if (term(t)) ++holding;
        }
        return holding;
    } else if constexpr (is_arg_kind<Kind>) {
        // The first position in order (one axis); a NaN wins, the first one (S22).
        LEVER_PRE(total > 0);
        std::size_t best = 0;
        value_alias extreme = term(0);
        for (std::size_t t = 1; t < total && !is_nan_value(extreme); ++t) {
            value_alias const candidate = term(t);
            bool better = is_nan_value(candidate);
            if constexpr (std::is_same_v<Kind, argmin_kind>) {
                better = better || candidate < extreme;
            } else {
                better = better || extreme < candidate;
            }
            if (better) {
                best = t;
                extreme = candidate;
            }
        }
        return static_cast<result>(best);
    } else {
        LEVER_PRE(total > 0);
        result m = term(0);
        for (std::size_t t = 1; t < total; ++t) {
            if constexpr (std::is_same_v<Kind, min_kind>) {
                m = minimum_op{}(m, static_cast<result>(term(t)));
            } else {
                m = maximum_op{}(m, static_cast<result>(term(t)));
            }
        }
        return m;
    }
}

// Every sum and product of a statement has at most pairwise_block terms: the product of the
// lengths of its summed and bound axes bounds each of them.
template <class Ctx, class Lhs, class L>
constexpr bool small_sums(L const& lengths) noexcept {
    using reduced_axes = tminus_t<typename Ctx::axes, Lhs>;
    constexpr auto const& where = places<typename Ctx::axes, reduced_axes>::value;
    std::size_t total = 1;
    for (std::size_t k = 0; k < reduced_axes::size; ++k) {
        total *= static_cast<std::size_t>(lengths.n[where[k]]);
        if (total > pairwise_block) return false;
    }
    return true;
}

template <class Kind, class Bound, class Child>
class indexed_reduction : public indexed_base<indexed_reduction<Kind, Bound, Child>> {
public:
    using children = tlist<Child>;
    using occurrences = tminus_t<typename Child::occurrences, Bound>;
    using bound = tconcat_t<typename Child::bound, Bound>;
    using provided = typename Child::provided;
    using static_lengths = typename Child::static_lengths;
    using value_type = typename reduced<Kind, typename Child::value_type>::type;
    static constexpr bool is_function = false;

    constexpr explicit indexed_reduction(Child&& child) : child_(md::move(child)) {}
    constexpr indexed_reduction(indexed_reduction const&) = default;
    constexpr indexed_reduction(indexed_reduction&&) = default;

    template <class Ctx, class P, class L>
    LEVER_MDARRAY_INLINE constexpr auto compute(P const& positions, L const& lengths) const {
        return reduce_along<Kind, Ctx, Bound>(positions, lengths,
                                              [&](P const& q) -> decltype(auto) { return evaluate<Ctx>(child_, q, lengths); });
    }
    // A count of N terms: [0, N]. (A sum of positions has no length to run over: an axis gets its
    // length from an array, which is data.)
    template <class Axes, class L>
        requires std::is_same_v<Kind, count_kind>
    constexpr position_range range(L const& lengths) const noexcept {
        position_range const n = position_arithmetic::terms<Axes>(Bound{}, lengths);
        return {0, n.hi, n.ok};
    }
    template <class Axes, class L>
    constexpr void bind(L& lengths) const {
        child_.template bind<Axes>(lengths);
    }
    template <class F>
    constexpr void for_each_leaf(F&& f) const {
        child_.for_each_leaf(f);
    }

private:
    Child child_;
};

// --- The implicit sums: at the focus of each summed axis -----------------------------------------

// The children of a node, as a list (leaves have none).
template <class Node>
struct children_of {
    using type = typename Node::children;
};

// Node is the focus of the summed axis Id: it holds all its occurrences, and no child holds them
// all (the smallest subexpression that holds them).
template <class Id, class Node, class Root>
struct is_focus;
template <class Id, class Node, class Root, class Children>
struct is_focus_impl;
template <class Id, class Node, class Root, class... C>
struct is_focus_impl<Id, Node, Root, tlist<C...>> {
    static constexpr std::size_t total = tcount<Id, Root>;
    static constexpr bool value =
        tcount<Id, typename Node::occurrences> == total && ((tcount<Id, typename C::occurrences> < total) && ...);
};
template <class Id, class Node, class Root>
struct is_focus : is_focus_impl<Id, Node, Root, typename Node::children> {};

template <class Node, class Ctx, class Summed>
struct focus_impl;
template <class Node, class Ctx, class... S>
struct focus_impl<Node, Ctx, tlist<S...>> {
    using type = tconcat_t<std::conditional_t<is_focus<S, Node, typename Ctx::root>::value, tlist<S>, tlist<>>...>;
};
template <class Node, class Ctx>
using focus_t = typename focus_impl<Node, Ctx, typename Ctx::summed>::type;

template <class Ctx, class Node, class P, class L>
LEVER_MDARRAY_INLINE constexpr decltype(auto) evaluate(Node const& node, P const& positions, L const& lengths) {
    using here = focus_t<Node, Ctx>;
    if constexpr (here::size == 0) {
        return node.template compute<Ctx>(positions, lengths);
    } else {
        return reduce_along<sum_kind, Ctx, here>(
            positions, lengths, [&](P const& q) -> decltype(auto) { return node.template compute<Ctx>(q, lengths); });
    }
}

// --- The rules of a statement --------------------------------------------------------------------

// A summed axis whose terms are truth values (its focus is of type bool): a sum of booleans, refused
// (S22): lever::count, all or any say what is meant.
template <class Node, class Root, class Summed>
struct sums_truth_values;
template <class Node, class Root, class Summed, class Children>
struct sums_truth_values_impl;
template <class Node, class Root, class... S, class... C>
struct sums_truth_values_impl<Node, Root, tlist<S...>, tlist<C...>> {
    static constexpr bool value =
        (std::is_same_v<typename Node::value_type, bool> && (is_focus<S, Node, Root>::value || ...)) ||
        (sums_truth_values<C, Root, tlist<S...>>::value || ...);
};
template <class Node, class Root, class Summed>
struct sums_truth_values : sums_truth_values_impl<Node, Root, Summed, typename Node::children> {};

// Static extents labelled by one axis agree.
template <class A, class B>
inline constexpr bool lengths_agree = !std::is_same_v<typename A::id, typename B::id> || A::value == B::value;
template <class L>
struct static_lengths_ok;
template <>
struct static_lengths_ok<tlist<>> {
    static constexpr bool value = true;
};
template <class X, class... Rest>
struct static_lengths_ok<tlist<X, Rest...>> {
    static constexpr bool value = (lengths_agree<X, Rest> && ...) && static_lengths_ok<tlist<Rest...>>::value;
};

template <class L, class S>
inline constexpr bool disjoint = tintersect_t<L, S>::size == 0;
template <class L, class S>
inline constexpr bool included = tminus_t<L, S>::size == 0;

template <class Root, class... S>
constexpr bool each_twice(tlist<S...>) noexcept {
    return ((tcount<S, Root> >= 2) && ...);
}

template <class Lhs, class LhsStatic, class Rhs>
struct statement {
    using root = typename Rhs::occurrences;
    using bound = tunique_t<typename Rhs::bound>;
    using summed = tminus_t<tunique_t<root>, Lhs>;
    using axes = tunique_t<tconcat_t<Lhs, root, bound>>;
    using ctx = context<axes, summed, root, tconcat_t<LhsStatic, typename Rhs::static_lengths>>;
    using provided = tunique_t<tconcat_t<Lhs, typename Rhs::provided>>;

    static constexpr bool bound_ok = disjoint<bound, tconcat_t<Lhs, root>>;
    static constexpr bool twice_ok = each_twice<root>(summed{});
    static constexpr bool provided_ok = included<axes, provided>;
    static constexpr bool static_ok = static_lengths_ok<tconcat_t<LhsStatic, typename Rhs::static_lengths>>::value;
    static constexpr bool truth_ok = !sums_truth_values<Rhs, root, summed>::value;

    // 0: valid; otherwise the first rule broken, in the order of the most precise message.
    static constexpr int verdict = !bound_ok      ? 1
                                   : !twice_ok    ? 2
                                   : !provided_ok ? 4
                                   : !static_ok   ? 5
                                   : !truth_ok    ? 6
                                                  : 0;
};

template <class Node>
constexpr auto evaluate_scalar(Node const& node) {
    using ctx = typename statement<tlist<>, tlist<>, Node>::ctx;
    axis_lengths<ctx::size> lengths;
    node.template bind<typename ctx::axes>(lengths);
    axis_positions<ctx::size> const positions{};
    if (small_sums<ctx, tlist<>>(lengths)) {
        using value_alias = decltype(evaluate<ctx>(node, positions, lengths));
        return static_cast<std::remove_cvref_t<value_alias>>(evaluate<typename ctx::small_context>(node, positions, lengths));
    }
    return evaluate<ctx>(node, positions, lengths);
}

// vectorize(f)(x[i], y[j]): a function node (declared in indexed_fwd.hpp). Its operands follow the
// rules of the operators: unnamed expressions, axes and scalars.
template <class F, class... T>
constexpr auto make_function_node(F const& f, T&&... t) {
    static_assert(!refused_indexed_operands<T...>, "lever: a name closes its axes, and this expression cannot be closed (an axis once)");
    static_assert(!mixed_worlds<T...>, "lever: a whole array does not mix with the index notation; index it, a[i, j]");
    static_assert(indexed_applies<function_op<F>, T...>, "lever: the function does not apply to the elements");
    return make_indexed_node(function_op<F>{f}, md::forward<T>(t)...);
}

// --- The leaves of arrays and views (declared in indexed_fwd.hpp) --------------------------------

template <class View, class... S>
constexpr auto make_borrowed_leaf(View const& view, S const&... slots) {
    using leaf = indexed_leaf<borrowed<typename View::element_type>, typename View::extents_type, typename View::layout_type,
                              typename slot_of<S>::type...>;
    return leaf(borrowed<typename View::element_type>{view.data_handle()}, view.mapping(), slots...);
}

template <class Expression, class... S>
constexpr auto make_expression_leaf(Expression&& e, S const&... slots) {
    using expression_type = std::remove_cvref_t<Expression>;
    return indexed_expression<expression_type, typename slot_of<S>::type...>(md::move(e), slots...);
}

template <class Array, class... S>
constexpr auto make_owned_leaf(Array&& array, S const&... slots) {
    using array_type = std::remove_cvref_t<Array>;
    using leaf = indexed_leaf<owned<array_type>, typename array_type::extents_type, typename array_type::layout_type,
                              typename slot_of<S>::type...>;
    auto const mapping = array.mapping();
    return leaf(owned<array_type>{md::move(array)}, mapping, slots...);
}

// --- Aliasing between the target and the operands (charter §2.1) ----------------------------------

// Some leaf reads the target's storage elsewhere than at the element written: not the same first
// element and steps along the axes of the statement, and the ranges overlap. During constant
// evaluation unrelated pointers cannot be ordered: there any other leaf counts as overlapping.
template <class Axes, class Target, class Rhs>
constexpr bool reads_elsewhere(Target const& target, Rhs const& rhs) {
    std::ptrdiff_t target_steps[Axes::size == 0 ? 1 : Axes::size]{};
    target.template steps<Axes>(target_steps);
    void const* const lo = target.first();
    void const* const hi = target.end();
    bool elsewhere = false;
    rhs.for_each_leaf([&](auto const& leaf) {
        using leaf_type = std::remove_cvref_t<decltype(leaf)>;
        if constexpr (requires { leaf.first(); }) {
            if (elsewhere || lo == hi || leaf.first() == leaf.end()) return;
            if (static_cast<void const*>(leaf.first()) == lo) {
                std::ptrdiff_t leaf_steps[Axes::size == 0 ? 1 : Axes::size]{};
                leaf.template steps<Axes>(leaf_steps);
                bool identical = true;
                for (std::size_t k = 0; k < Axes::size; ++k) identical = identical && leaf_steps[k] == target_steps[k];
                if (identical) return;
            }
            if constexpr (leaf_type::is_owned_leaf) {
                return;
            } else {
                if (std::is_constant_evaluated()) {
                    elsewhere = true;
                    return;
                }
                auto const leaf_lo = reinterpret_cast<std::uintptr_t>(static_cast<void const*>(leaf.first()));
                auto const leaf_hi = reinterpret_cast<std::uintptr_t>(static_cast<void const*>(leaf.end()));
                elsewhere = leaf_lo < reinterpret_cast<std::uintptr_t>(hi) && reinterpret_cast<std::uintptr_t>(lo) < leaf_hi;
            }
        } else if constexpr (requires { leaf.overlaps(lo, hi); }) {
            // A whole-array expression, (x + y)[i]: any overlap goes through a temporary.
            if (!elsewhere && leaf.overlaps(lo, hi)) elsewhere = true;
        }
    });
    return elsewhere;
}

// The next row of the left-hand side: the outer axes in row-major order; false after the last.
template <class Outer, class P, class L, class W>
LEVER_MDARRAY_INLINE constexpr bool next_row(P& row, L const& lengths, W const& outer_where) noexcept {
    for (std::size_t k = Outer::size; k-- > 0;) {
        if (++row.v[outer_where[k]] < lengths.n[outer_where[k]]) return true;
        row.v[outer_where[k]] = 0;
    }
    return false;
}

// --- The statement m[i, j] = e ---------------------------------------------------------------------

template <class Source, class Extents, class Layout, class... Slots>
template <class Rhs>
constexpr void indexed_leaf<Source, Extents, Layout, Slots...>::assign(Rhs const& rhs) const {
    using lhs = tunique_t<occurrences>;
    using ctx = typename statement<lhs, static_lengths, Rhs>::ctx;
    using axes_list = typename ctx::axes;
    constexpr std::size_t statement_axes = ctx::size;
    axis_lengths<statement_axes> lengths;
    bind<axes_list>(lengths);
    rhs.template bind<axes_list>(lengths);
    if constexpr (!converts_exactly<typename Rhs::value_type, value_type>) {
        // Positions or counts into floating point: their range, once per statement (S38).
        LEVER_PRE(position_arithmetic::fits_exactly<value_type>(rhs.template range<axes_list>(lengths)));
    }

    // The innermost loop runs along the contiguous dimension of the target: its first axis in
    // layout_left, its last otherwise.
    using inner_axis = std::conditional_t<std::is_same_v<Layout, layout_left>, typename tfirst<lhs>::type, typename tlast<lhs>::type>;
    constexpr std::size_t inner_place = tindex_v<inner_axis, axes_list>;
    using outer = tminus_t<lhs, tlist<inner_axis>>;
    constexpr auto const& outer_where = places<axes_list, outer>::value;
    constexpr std::size_t outer_count = outer::size;

    std::ptrdiff_t steps_of_target[statement_axes == 0 ? 1 : statement_axes]{};
    steps<axes_list>(steps_of_target);
    std::ptrdiff_t const inner_length = lengths.n[inner_place];
    std::ptrdiff_t const inner_step = steps_of_target[inner_place];
    std::size_t total = static_cast<std::size_t>(inner_length);
    for (std::size_t k = 0; k < outer_count; ++k) total *= static_cast<std::size_t>(lengths.n[outer_where[k]]);
    if (total == 0) return;

    if (!reads_elsewhere<axes_list>(*this, rhs)) {
        if constexpr (tminus_t<axes_list, lhs>::size == 0) {
            write_rows<ctx, lhs, outer, inner_axis>(rhs, lengths, total);
        } else {
            if (small_sums<ctx, lhs>(lengths)) {
                write_rows<typename ctx::small_context, lhs, outer, inner_axis>(rhs, lengths, total);
            } else {
                write_rows<ctx, lhs, outer, inner_axis>(rhs, lengths, total);
            }
        }
    } else {
        // Computed into a temporary first, then written (the operands read the target elsewhere).
        heap_storage<value_type> computed(total);
        std::size_t next = 0;
        axis_positions<statement_axes> row{};
        do {
            axis_positions<statement_axes> here = row;
            for (std::ptrdiff_t t = 0; t < inner_length; ++t) {
                here.v[inner_place] = t;
                computed.data()[next++] = static_cast<value_type>(evaluate<ctx>(rhs, here, lengths));
            }
        } while (next_row<outer>(row, lengths, outer_where));
        next = 0;
        row = axis_positions<statement_axes>{};
        do {
            element_type* const out = first() + displacement<axes_list>(row);
            for (std::ptrdiff_t t = 0; t < inner_length; ++t) out[t * inner_step] = computed.data()[next++];
        } while (next_row<outer>(row, lengths, outer_where));
    }
}

// Every element of the left-hand side, computed in place. Each row works on a local copy of the
// positions, which the compiler keeps in registers; no lambda, so that nothing is called per row.
template <class Source, class Extents, class Layout, class... Slots>
template <class Ctx, class Lhs, class Outer, class Inner, class Rhs, class L>
constexpr void indexed_leaf<Source, Extents, Layout, Slots...>::write_rows(Rhs const& rhs, L const& lengths, std::size_t) const {
    using axes_list = typename Ctx::axes;
    constexpr std::size_t statement_axes = Ctx::size;
    constexpr std::size_t inner_place = tindex_v<Inner, axes_list>;
    constexpr auto const& outer_where = places<axes_list, Outer>::value;
    std::ptrdiff_t steps_of_target[statement_axes == 0 ? 1 : statement_axes]{};
    steps<axes_list>(steps_of_target);
    // A static length is a constant of the loop (a row of 3 components: unrolled).
    constexpr std::size_t inner_static = static_length_of<Inner, typename Ctx::statics>::value;
    std::ptrdiff_t inner_length = lengths.n[inner_place];
    if constexpr (inner_static != dynamic_extent) inner_length = static_cast<std::ptrdiff_t>(inner_static);
    std::ptrdiff_t const inner_step = steps_of_target[inner_place];
    axis_positions<statement_axes> row{};
    do {
        axis_positions<statement_axes> here = row;
        element_type* const out = first() + displacement<axes_list>(here);
        if constexpr (Ctx::summed::size == 0 && tminus_t<axes_list, Lhs>::size == 0) {
            // Elementwise: the iterations are independent in memory (checked by the caller), which
            // the compiler cannot prove for y[i] = a * x[i] + y[i].
            if constexpr (std::is_same_v<std::remove_cv_t<value_type>, bool> || calls_a_function_v<Rhs>) {
                // A mask or a call of a function: no forced vectorization (expression.hpp,
                // evaluate_into).
                for (std::ptrdiff_t t = 0; t < inner_length; ++t) {
                    here.v[inner_place] = t;
                    out[t * inner_step] = static_cast<value_type>(evaluate<Ctx>(rhs, here, lengths));
                }
            } else {
                LEVER_MDARRAY_INDEPENDENT_LOOP
                for (std::ptrdiff_t t = 0; t < inner_length; ++t) {
                    here.v[inner_place] = t;
                    out[t * inner_step] = static_cast<value_type>(evaluate<Ctx>(rhs, here, lengths));
                }
            }
        } else {
            // A sum per element: vectorized inside the sum (its 8 accumulators); across the
            // elements, Clang would read the operands by gathers, slower than this loop.
            for (std::ptrdiff_t t = 0; t < inner_length; ++t) {
                here.v[inner_place] = t;
                out[t * inner_step] = static_cast<value_type>(evaluate<Ctx>(rhs, here, lengths));
            }
        }
    } while (next_row<Outer>(row, lengths, outer_where));
}

// --- Reducers along axes: lever::sum[j](…) (the objects: <lever/notions/mdarray/reducers.hpp>) ---------------

template <class Kind, class Bound>
struct axis_reducer {
    // The reduction along the bound axes. Entirely bound (no other axis in e: `sum[i](x[i] * y[i])`),
    // it is computed at once and gives a value; otherwise it is an expression of its statement.
    template <class E>
        requires(indexed_operand<E> && takes_terms<Kind, indexed_value_t<E>>())
    constexpr auto operator()(E&& e) const {
        using node = indexed_reduction<Kind, Bound, indexed_t<E>>;
        if constexpr (included<typename indexed_t<E>::occurrences, Bound>) {
            static_assert(verdict<tlist<>, tlist<>, node> != 4,
                          "lever: an axis labels no dimension of an array, its length is unknown");
            static_assert(verdict<tlist<>, tlist<>, node> != 5, "lever: an axis labels static extents that differ");
            return evaluate_scalar(node(to_indexed(md::forward<E>(e))));
        } else {
            return node(to_indexed(md::forward<E>(e)));
        }
    }

    template <class E, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>
        requires named_indexed<E>
    void operator()(E&&) const = delete;

    // Terms of the wrong kind (S22): a sum or a product of truth values; all, any or count of values
    // that are not truth values (compare them first).
    template <class E, class a_sum_of_truth_values_is_refused_use_lever_count_all_or_any = void>
        requires(indexed_operand<E> && (std::is_same_v<Kind, sum_kind> || std::is_same_v<Kind, prod_kind>) &&
                 std::is_same_v<indexed_value_t<E>, bool>)
    void operator()(E&&) const = delete;
    template <class E, class all_any_and_count_take_truth_values_compare_the_terms = void>
        requires(indexed_operand<E> && is_truth_kind<Kind> && !std::is_same_v<indexed_value_t<E>, bool>)
    void operator()(E&&) const = delete;
};

template <class... A>
concept distinct_axes = (axis_like<A> && ...) && tunique_t<tlist<typename std::remove_cvref_t<A>::id_type...>>::size == sizeof...(A);

} // namespace detail::md

// --- Operators, found by argument-dependent lookup for nodes and axes only ------------------------

namespace detail::mdops {

// The arithmetic operators: integers of different signedness as for whole arrays (F1).
#define LEVER_MDARRAY_INDEXED_ARITHMETIC(symbol, functor)                                                           \
    template <class A, class B>                                                                                     \
        requires md::indexed_operands<A, B> && md::indexed_applies<md::functor, A, B> &&                            \
                 (!md::indexed_signedness_trap<A, B>)                                                               \
    constexpr auto operator symbol(A&& a, B&& b) {                                                                  \
        return md::make_indexed_node(md::functor{}, md::adopt_indexed<B>(md::forward<A>(a)),                        \
                                     md::adopt_indexed<A>(md::forward<B>(b)));                                      \
    }                                                                                                               \
    template <class A, class B, class integers_of_different_signedness_cast_one_with_lever_cast = void>             \
        requires md::indexed_operands<A, B> && md::indexed_signedness_trap<A, B>                                    \
    auto operator symbol(A&&, B&&) = delete;                                                                        \
    template <class A, class B, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>           \
        requires md::refused_indexed_operands<A, B>                                                                 \
    auto operator symbol(A&&, B&&) = delete;                                                                        \
    template <class A, class B, class a_whole_array_does_not_mix_with_the_index_notation_index_it_a_i_j = void>     \
        requires md::mixed_worlds<A, B>                                                                             \
    auto operator symbol(A&&, B&&) = delete;

#define LEVER_MDARRAY_INDEXED_BINARY(symbol, functor)                                                               \
    template <class A, class B>                                                                                     \
        requires md::indexed_operands<A, B> && md::indexed_applies<md::functor, A, B>                               \
    constexpr auto operator symbol(A&& a, B&& b) {                                                                  \
        return md::make_indexed_node(md::functor{}, md::forward<A>(a), md::forward<B>(b));                          \
    }                                                                                                               \
    template <class A, class B, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>    \
        requires md::refused_indexed_operands<A, B>                                                                 \
    auto operator symbol(A&&, B&&) = delete;                                                                        \
    template <class A, class B, class a_whole_array_does_not_mix_with_the_index_notation_index_it_a_i_j = void>     \
        requires md::mixed_worlds<A, B>                                                                             \
    auto operator symbol(A&&, B&&) = delete;

LEVER_MDARRAY_INDEXED_ARITHMETIC(+, add_op)
LEVER_MDARRAY_INDEXED_ARITHMETIC(-, subtract_op)
LEVER_MDARRAY_INDEXED_ARITHMETIC(*, multiply_op)
LEVER_MDARRAY_INDEXED_ARITHMETIC(/, divide_op)
// Comparisons at each position (S22): x[i] < y[i] is the family of truth values (xᵢ < yᵢ)ᵢ, and so is
// x[i] == y[i] (an expression of its statement, not the equality of two arrays, a == b). In a
// numeric operation a truth value is an Iverson bracket, (x[i] > 0) * x[i].
LEVER_MDARRAY_INDEXED_BINARY(==, equal_op)
LEVER_MDARRAY_INDEXED_BINARY(!=, not_equal_op)
LEVER_MDARRAY_INDEXED_BINARY(<, less_op)
LEVER_MDARRAY_INDEXED_BINARY(<=, less_equal_op)
LEVER_MDARRAY_INDEXED_BINARY(>, greater_op)
LEVER_MDARRAY_INDEXED_BINARY(>=, greater_equal_op)
LEVER_MDARRAY_INDEXED_BINARY(&&, and_op)
LEVER_MDARRAY_INDEXED_BINARY(||, or_op)
#undef LEVER_MDARRAY_INDEXED_BINARY
#undef LEVER_MDARRAY_INDEXED_ARITHMETIC

template <class A>
    requires md::indexed_operands<A> && md::indexed_applies<md::not_op, A>
constexpr auto operator!(A&& a) {
    return md::make_indexed_node(md::not_op{}, md::forward<A>(a));
}
template <class A, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>
    requires md::refused_indexed_operands<A>
auto operator!(A&&) = delete;

// −x[i], −i (+i is reserved: not defined).
template <class A>
    requires md::indexed_operands<A> && md::indexed_applies<md::negate_op, A>
constexpr auto operator-(A&& a) {
    return md::make_indexed_node(md::negate_op{}, md::forward<A>(a));
}
template <class A, class a_name_closes_its_axes_and_this_expression_cannot_be_closed = void>
    requires md::refused_indexed_operands<A>
auto operator-(A&&) = delete;

} // namespace detail::mdops

// --- δ ----------------------------------------------------------------------------------------------

// δᵢⱼ: 1 where i and j are at the same position, 0 elsewhere; of type int, or T. An occurrence of
// each axis (guard 1 counts it).
template <class T = int, class A, class B>
    requires(detail::md::axis_like<A> && detail::md::axis_like<B>)
constexpr auto kronecker(A const&, B const&) noexcept {
    return detail::md::indexed_kronecker<typename A::id_type, typename B::id_type, T>();
}

// --- From the index notation to an array: lever::make_mdarray[i, j](…) -------------------------------

namespace detail::md {

// The family (e_{i,j})_{i,j} of an expression of the index notation, as a new array (S26, E): the
// brackets name its axes in the order of its dimensions; every length comes from an array where the
// axis labels a dimension, static when that dimension is; computed at once, as the statement
// result[i, j] = e.
template <class... Ids>
struct array_builder {
    // Every axis of the brackets labels a dimension of an array of the expression: no target gives
    // its length (an axis absent on the right would be broadcast over an unknown length).
    template <class R>
    static constexpr bool lengths_known = included<tlist<Ids...>, typename indexed_t<R>::provided>;

    template <class R>
        requires(indexed_operand_rhs<R> && verdict<tlist<Ids...>, tlist<>, indexed_t<R>> == 0 && lengths_known<R>)
    constexpr auto operator()(R&& rhs) const {
        auto node = to_indexed(md::forward<R>(rhs));
        using rhs_type = decltype(node);
        using value_type = std::remove_cvref_t<typename rhs_type::value_type>;
        using ctx = typename statement<tlist<Ids...>, tlist<>, rhs_type>::ctx;
        using extents_type = lever::extents<std::size_t, static_length_of<Ids, typename rhs_type::static_lengths>::value...>;
        axis_lengths<ctx::size> lengths;
        node.template bind<typename ctx::axes>(lengths);
        lever::mdarray<value_type, extents_type> result(
            extents_type(static_cast<std::size_t>(lengths.n[tindex_v<Ids, typename ctx::axes>])...));
        result[mdaxis<Ids>{}...] = md::move(node);
        return result;
    }

    LEVER_MDARRAY_REFUSED_STATEMENTS(void operator()(R&&) const, indexed_operand_rhs<R>,
                                     (verdict<tlist<Ids...>, tlist<>, indexed_t<R>>))
    template <class R, class an_axis_between_the_brackets_labels_no_dimension_its_length_is_unknown = void>
        requires(indexed_operand_rhs<R> && verdict<tlist<Ids...>, tlist<>, indexed_t<R>> == 0 && !lengths_known<R>)
    void operator()(R&&) const = delete;
};

struct make_mdarray_brackets {
    template <class... A>
        requires(sizeof...(A) > 0 && distinct_axes<A...>)
    constexpr auto operator[](A const&...) const noexcept {
        return array_builder<typename A::id_type...>{};
    }
};

} // namespace detail::md

inline constexpr detail::md::make_mdarray_brackets make_mdarray{};

} // namespace lever

#undef LEVER_MDARRAY_REFUSED_STATEMENTS

#if defined(__clang__)
#    pragma clang diagnostic pop
#endif
