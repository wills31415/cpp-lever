// Reductions of whole arrays (design/decisions.md S19):
//
//     double s = lever::sum(a);            // Σ aᵢ in a fixed order
//     double d = lever::sum(x * y);        // a dot product, without a temporary array
//     double p = lever::prod(a);  auto m = lever::max(a);
//
// Order (charter §2.3): the values are taken in row-major order of their positions, whatever the
// layout, and combined pairwise as NumPy's pairwise summation: below 8 terms in order; up to 128,
// 8 interleaved accumulators combined as ((r₀ + r₁) + (r₂ + r₃)) + ((r₄ + r₅) + (r₆ + r₇)), then
// the rest in order; beyond, two halves (the first a multiple of 8 long) reduced alike. The tree
// depends on the number of terms n only: its leaves are blocks of at most 128 consecutive terms
// (a fixed size, never a function of the number of cores), so an execution layer may compute them
// in any order, on any number of threads, and combine them by the same tree for the same bits (R2
// by construction: detail::md::pairwise_leaves and pairwise_combine). Error of a floating-point
// sum: O(ε log n) Σ|aᵢ| (Higham, Accuracy and Stability of Numerical Algorithms, 2nd ed., §4.2).
//
// sum of nothing is 0, prod 1; min and max need at least one element (narrow contract) and
// propagate a NaN.
#pragma once

#include <lever/core/contract.hpp>
#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/expression.hpp>
#include <lever/mdarray/layout.hpp>

#include <cstddef>
#include <type_traits>

#if defined(__GNUC__) || defined(__clang__)
#    define LEVER_MDARRAY_NOINLINE __attribute__((noinline))
#    define LEVER_MDARRAY_INLINE __attribute__((always_inline)) inline
#elif defined(_MSC_VER)
// Not __forceinline: a function MSVC does not inline anyway is warning C4714 (/W4).
#    define LEVER_MDARRAY_NOINLINE __declspec(noinline)
#    define LEVER_MDARRAY_INLINE inline
#else
#    define LEVER_MDARRAY_NOINLINE
#    define LEVER_MDARRAY_INLINE inline
#endif

namespace lever {

namespace detail::md {

// The size of the leaves of the tree: a constant (charter §2.3, R2).
inline constexpr std::size_t pairwise_block = 128;

template <class T, class X, class Op>
constexpr T pairwise_split(X const& x, std::size_t begin, std::size_t end, Op op);

// A leaf of the tree: op over x(begin), …, x(end − 1), 0 < end − begin ≤ pairwise_block; below 8
// terms in order, otherwise 8 interleaved accumulators. Inlined into its caller, and never calls
// out of line: the small sums of the index notation (3 terms at each point of a field) keep their
// operands in registers (measured 5 times faster, S21).
// GCC's vectorizer versions the 8-accumulator loop and, when it knows the size of an operand's
// storage (6 terms, say) but not the length n that guards the loop, reports the dead version's
// reads as out of bounds (-Warray-bounds, -O2 -march=x86-64-v3): a false positive in the user's
// code, silenced here, where it arises.
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Warray-bounds"
#endif
template <class T, class X, class Op>
LEVER_MDARRAY_INLINE constexpr T pairwise_leaf(X const& x, std::size_t begin, std::size_t end, Op op) {
    std::size_t const n = end - begin;
    if (n < 8) {
        T r = static_cast<T>(x(begin));
        for (std::size_t k = begin + 1; k < end; ++k) r = op(r, x(k));
        return r;
    }
    T r[8] = {static_cast<T>(x(begin)),     static_cast<T>(x(begin + 1)), static_cast<T>(x(begin + 2)),
              static_cast<T>(x(begin + 3)), static_cast<T>(x(begin + 4)), static_cast<T>(x(begin + 5)),
              static_cast<T>(x(begin + 6)), static_cast<T>(x(begin + 7))};
    std::size_t k = begin + 8;
    for (; k + 8 <= end; k += 8) {
        for (std::size_t j = 0; j < 8; ++j) r[j] = op(r[j], x(k + j));
    }
    T s = op(op(op(r[0], r[1]), op(r[2], r[3])), op(op(r[4], r[5]), op(r[6], r[7])));
    for (; k < end; ++k) s = op(s, x(k));
    return s;
}
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic pop
#endif

// op over x(begin), …, x(end − 1), end > begin, in the order of the tree; its recursive half stays
// out of line.
template <class T, class X, class Op>
constexpr T pairwise(X const& x, std::size_t begin, std::size_t end, Op op) {
    if (end - begin <= pairwise_block) return pairwise_leaf<T>(x, begin, end, op);
    return pairwise_split<T>(x, begin, end, op);
}

// The first half of [begin, end): a multiple of 8 terms.
constexpr std::size_t pairwise_half(std::size_t begin, std::size_t end) noexcept {
    std::size_t half = (end - begin) / 2;
    return half - half % 8;
}

// Out of line: otherwise the compiler merges it into pairwise, which becomes recursive and is no
// longer inlined into small sums.
template <class T, class X, class Op>
LEVER_MDARRAY_NOINLINE constexpr T pairwise_split(X const& x, std::size_t begin, std::size_t end, Op op) {
    std::size_t const middle = begin + pairwise_half(begin, end);
    T const left = pairwise<T>(x, begin, middle, op);
    T const right = pairwise<T>(x, middle, end, op);
    return op(left, right);
}

// The leaves of the tree of [begin, end), in order: f(b, e) for each block [b, e) of at most
// pairwise_block terms. Each leaf's value is pairwise(x, b, e, op).
template <class F>
constexpr void pairwise_leaves(std::size_t begin, std::size_t end, F&& f) {
    if (end - begin <= pairwise_block) {
        f(begin, end);
        return;
    }
    std::size_t const middle = begin + pairwise_half(begin, end);
    pairwise_leaves(begin, middle, f);
    pairwise_leaves(middle, end, f);
}

// The values of the leaves (in the order of pairwise_leaves) combined by the tree of [begin, end):
// the same bits as pairwise(x, begin, end, op), however the leaves were computed.
template <class T, class Op>
constexpr T pairwise_combine(std::size_t begin, std::size_t end, T const* leaves, std::size_t& next, Op op) {
    if (end - begin <= pairwise_block) return leaves[next++];
    std::size_t const middle = begin + pairwise_half(begin, end);
    T const left = pairwise_combine(begin, middle, leaves, next, op);
    T const right = pairwise_combine(middle, end, leaves, next, op);
    return op(left, right);
}

// The values of an operand in row-major order of their positions, by rank k.
template <class Operand>
class row_major {
public:
    using extents_type = typename Operand::extents_type;

    constexpr explicit row_major(Operand const& source) : source_(source), extents_(source.extents()) {}

    constexpr std::size_t size() const noexcept { return static_cast<std::size_t>(extents_.size()); }

    constexpr decltype(auto) operator()(std::size_t k) const {
        if constexpr (Operand::template flat_for<layout_right>) {
            return source_.flat(k);
        } else {
            // The position of rank k, from the last index to the first.
            position<extents_type> p{};
            for (std::size_t r = extents_type::rank(); r-- > 0;) {
                auto const n = static_cast<std::size_t>(extents_.extent_unchecked(r));
                p.values[r] = static_cast<typename extents_type::index_type>(k % n);
                k /= n;
            }
            return source_.at(p);
        }
    }

private:
    Operand const& source_;
    extents_type extents_;
};

// An array, a view or an unnamed expression.
template <class A>
concept reducible = array_like<A> || unnamed_expression<A>;

template <class A>
concept refused_reduction = named_expression<A>;

template <class A>
using reduction_value_t = std::remove_cvref_t<decltype(declval<row_major<operand_t<A>> const&>()(std::size_t{}))>;

// A reduction of truth values (a mask): counted, never summed (design/decisions.md S22).
template <class A>
concept truth_reduction = reducible<A> && std::is_same_v<reduction_value_t<A>, bool>;

struct minimum_op {
    template <class T>
    constexpr T operator()(T const& a, T const& b) const {
        if constexpr (std::is_floating_point_v<T>) {
            if (a != a) return a;
            if (b != b) return b;
        }
        return b < a ? b : a;
    }
};
struct maximum_op {
    template <class T>
    constexpr T operator()(T const& a, T const& b) const {
        if constexpr (std::is_floating_point_v<T>) {
            if (a != a) return a;
            if (b != b) return b;
        }
        return a < b ? b : a;
    }
};

} // namespace detail::md

// Σ of the elements, in the order of the tree above; T() for no element. The type is that of a
// sum of two elements.
template <class A>
    requires(detail::md::reducible<A> && !detail::md::truth_reduction<A> &&
             requires(detail::md::reduction_value_t<A> const& x) { x + x; })
constexpr auto sum(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    using value_alias = detail::md::reduction_value_t<A>;
    using T = std::remove_cvref_t<decltype(detail::md::declval<value_alias const&>() + detail::md::declval<value_alias const&>())>;
    if (x.size() == 0) return T();
    return detail::md::pairwise<T>(x, 0, x.size(), detail::md::add_op{});
}

// Π of the elements, in the order of the tree above; T(1) for no element.
template <class A>
    requires(detail::md::reducible<A> && !detail::md::truth_reduction<A> &&
             requires(detail::md::reduction_value_t<A> const& x) { x * x; })
constexpr auto prod(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    using value_alias = detail::md::reduction_value_t<A>;
    using T = std::remove_cvref_t<decltype(detail::md::declval<value_alias const&>() * detail::md::declval<value_alias const&>())>;
    if (x.size() == 0) return T(1);
    return detail::md::pairwise<T>(x, 0, x.size(), detail::md::multiply_op{});
}

// The least element (narrow contract: not empty); a NaN if there is one.
template <class A>
    requires detail::md::reducible<A> &&
             requires(detail::md::reduction_value_t<A> const& x) { x < x; }
constexpr auto min(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    using T = detail::md::reduction_value_t<A>;
    std::size_t const n = x.size();
    LEVER_PRE(n > 0);
    T m = x(0);
    for (std::size_t k = 1; k < n; ++k) m = detail::md::minimum_op{}(m, static_cast<T>(x(k)));
    return m;
}

// The greatest element (narrow contract: not empty); a NaN if there is one.
template <class A>
    requires detail::md::reducible<A> &&
             requires(detail::md::reduction_value_t<A> const& x) { x < x; }
constexpr auto max(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    using T = detail::md::reduction_value_t<A>;
    std::size_t const n = x.size();
    LEVER_PRE(n > 0);
    T m = x(0);
    for (std::size_t k = 1; k < n; ++k) m = detail::md::maximum_op{}(m, static_cast<T>(x(k)));
    return m;
}

// A named expression is refused (S19): reduce the expression where it is written.
template <class A, class a_named_expression_is_refused_reduce_the_expression_where_it_is_written = void>
    requires detail::md::refused_reduction<A>
void sum(A&&) = delete;
template <class A, class a_named_expression_is_refused_reduce_the_expression_where_it_is_written = void>
    requires detail::md::refused_reduction<A>
void prod(A&&) = delete;
template <class A, class a_named_expression_is_refused_reduce_the_expression_where_it_is_written = void>
    requires detail::md::refused_reduction<A>
void min(A&&) = delete;
template <class A, class a_named_expression_is_refused_reduce_the_expression_where_it_is_written = void>
    requires detail::md::refused_reduction<A>
void max(A&&) = delete;

// A sum or a product of truth values is refused (S22): lever::count(m) counts them, lever::all(m)
// and lever::any(m) say whether every one or some one holds.
template <class A, class a_sum_of_truth_values_is_refused_count_them_with_lever_count = void>
    requires detail::md::truth_reduction<A>
void sum(A&&) = delete;
template <class A, class a_product_of_truth_values_is_refused_use_lever_all = void>
    requires detail::md::truth_reduction<A>
void prod(A&&) = delete;

} // namespace lever
