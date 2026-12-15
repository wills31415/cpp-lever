// lever::sets::finite_union<S>: a finite union of sets of a family, pairwise disjoint — of intervals,
// of products of intervals… (design/decisions.md S80). It is what the difference of two sets of a
// semiring is: A ∖ B is no set of the family in general ([0, 10] ∖ [3, 4] is no interval), but it is
// finitely many of them, disjoint.
//
//     namespace sets = lever::sets;
//     auto const rest = difference(sets::interval<int>(0, 10), sets::interval<int>(3, 4));   // [0, 2] ∪ [5, 10]
//     for (sets::interval<int> const& piece : rest) …           // its pieces: [0, 2], then [5, 10]
//     rest.contains(7);  rest.is_empty();
//
// The pieces are sets of S, none empty, no two of which meet; the union of none is the empty set. A
// set of S is the union of one piece (of none when it is empty), implicitly.
//
// This is the first form of the type (S80): what a difference gives, its pieces and membership. Its
// algebra — the unions, intersections and differences of finite unions, their equality — and the
// measure of a finite union come with it next.
//
// Costs: a finite union holds its pieces (an allocation); membership asks each piece.
#pragma once

#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/logic/tribool.hpp>

#include <concepts>
#include <cstddef>

namespace lever::sets {

namespace detail {
struct union_access; // the differences of the library add the pieces they have made disjoint
}

template <class S>
class finite_union {
public:
    // The empty set: the union of no piece.
    constexpr finite_union() noexcept = default;

    // The set itself: one piece, none when it is empty.
    constexpr finite_union(S const& piece) : pieces_(piece.is_empty() ? 0 : 1) {
        if (!piece.is_empty()) {
            pieces_.data()[0] = piece;
        }
    }

    constexpr bool is_empty() const noexcept { return pieces_.size() == 0; }

    // The pieces: sets of S, none empty, pairwise disjoint.
    constexpr S const* begin() const noexcept { return pieces_.data(); }
    constexpr S const* end() const noexcept { return pieces_.data() + pieces_.size(); }

    // x ∈ the union: x is in one of the pieces. Of the type of the membership of a piece (a bool, or a
    // lever::tribool when the comparisons of x may not be decided); a point of several coordinates is
    // given as a piece takes it.
    template <class... X>
        requires requires(S const& piece, X const&... x) { piece.contains(x...); }
    constexpr auto contains(X const&... x) const -> decltype(std::declval<S const&>().contains(x...)) {
        using membership = decltype(std::declval<S const&>().contains(x...));
        if constexpr (std::same_as<membership, bool>) {
            for (S const& piece : *this) {
                if (piece.contains(x...)) {
                    return true;
                }
            }
            return false;
        } else {
            tribool in_some = false; // the pieces are disjoint: at most one says yes
            for (S const& piece : *this) in_some = !(!in_some && !tribool(piece.contains(x...)));
            return in_some;
        }
    }

private:
    friend struct detail::union_access;

    lever::detail::buffer<S> pieces_;
};

namespace detail {

struct union_access {
    // The union of the first `kept` sets of `pieces`, which the caller has made disjoint and not empty.
    template <class S>
    static constexpr finite_union<S> of_disjoint(lever::detail::buffer<S> pieces, std::size_t kept) {
        pieces.shrink(kept);
        finite_union<S> u;
        u.pieces_ = static_cast<lever::detail::buffer<S>&&>(pieces);
        return u;
    }
};

} // namespace detail

} // namespace lever::sets
