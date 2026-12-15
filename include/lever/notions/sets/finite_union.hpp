// lever::sets::finite_union<S>: a finite union of sets of a family, pairwise disjoint — of intervals,
// of products of intervals… (design/decisions.md S80, S82). The finite unions of the sets of a
// semiring are the ring that it generates: they hold the union, the intersection and the difference
// of two of them, which the sets of the family alone do not ([0, 10] ∖ [3, 4] is no interval).
//
//     namespace sets = lever::sets;
//     using I = sets::interval<int>;
//     auto const a = I(0, 3) | I(7, 9);                         // [0, 3] ∪ [7, 9]
//     a.contains(8);  a.is_empty();  a.subset_of(I(0, 9));
//     a & I(2, 8);  a - I(1, 1);  a ^ I(3, 7);  a | I(4, 6);    // [2, 3] ∪ [7, 8]; …; [0, 9]
//     complement(a);                                            // ]−∞, −1] ∪ [4, 6] ∪ [10, +∞[
//     for (I const& piece : a) …                                // its pieces: [0, 3], then [7, 9]
//
// The pieces are sets of S, none empty, no two of which meet; the union of none is the empty set. A
// set of S is the union of one piece (of none when it is empty), implicitly: the operations take
// sets of the family and finite unions alike.
//
// Each operation has an operator and a name, as for lever::combinatorics::subset: a | b and
// union_of(a, b), a & b and intersection(a, b), a − b and difference(a, b), a ^ b and
// symmetric_difference(a, b) (the points of exactly one of the two); complement(a) where the family
// has a whole space (S::entire()). `==` is the equality of sets, whatever the pieces: two finite
// unions are equal when neither has a point that the other lacks. On the line the pieces are kept in
// a normal form — in increasing order, two pieces that touch made one —; the finite unions of
// products have none: the same set may be cut in several ways.
//
// Costs, for unions of p and q pieces: membership p memberships; the intersection p · q
// intersections of sets; the difference, the union, the inclusion and the equality p · q differences
// of sets at most, each of which may cut a piece in several. A finite union holds its pieces (an
// allocation).
#pragma once

#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/logic/tribool.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace lever::sets {

template <class S>
class finite_union;

namespace detail {

struct union_access; // the differences of the library add the pieces they have made disjoint

// Pieces being gathered: a list that grows.
template <class S>
class gathered {
public:
    constexpr void add(S const& piece) {
        if (piece.is_empty()) {
            return;
        }
        if (kept_ == room_.size()) {
            lever::detail::buffer<S> larger(room_.size() == 0 ? 4 : 2 * room_.size());
            for (std::size_t i = 0; i < kept_; ++i) larger.data()[i] = room_.data()[i];
            room_.swap(larger);
        }
        room_.data()[kept_++] = piece;
    }
    constexpr std::size_t size() const noexcept { return kept_; }
    constexpr S const* begin() const noexcept { return room_.data(); }
    constexpr S const* end() const noexcept { return room_.data() + kept_; }
    constexpr lever::detail::buffer<S>& room() noexcept { return room_; }
    constexpr std::size_t& kept() noexcept { return kept_; }

private:
    lever::detail::buffer<S> room_;
    std::size_t kept_ = 0;
};

// A family whose sets have a normal form as pieces of a union (the intervals: sorted, and two that
// touch made one): simplify(pieces, kept), found by the type of the sets.
template <class S>
concept simplified = requires(S* pieces, std::size_t& kept) { simplify(pieces, kept); };

} // namespace detail

template <class S>
class finite_union {
    static_assert(std::same_as<S, std::remove_cvref_t<S>>,
                  "finite_union<S> takes the type of the sets itself: for a const object x, std::remove_cvref_t<decltype(x)>");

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

    // A ⊆ B: A has no point that B lacks.
    constexpr bool subset_of(finite_union const& other) const { return difference(*this, other).is_empty(); }

    // The equality of sets, whatever their pieces.
    friend constexpr bool operator==(finite_union const& first, finite_union const& second) {
        return first.subset_of(second) && second.subset_of(first);
    }

    // A ∩ B: the intersections of a piece of A and a piece of B, which do not meet each other.
    friend constexpr finite_union intersection(finite_union const& first, finite_union const& second) {
        detail::gathered<S> pieces;
        for (S const& a : first) {
            for (S const& b : second) pieces.add(S(intersection(a, b)));
        }
        return made_of(pieces);
    }

    // A ∖ B: each piece of A, less each piece of B in turn.
    friend constexpr finite_union difference(finite_union const& first, finite_union const& second) {
        detail::gathered<S> pieces;
        for (S const& a : first) {
            detail::gathered<S> left;
            left.add(a);
            for (S const& b : second) {
                detail::gathered<S> cut;
                for (S const& piece : left) {
                    for (S const& rest : difference(piece, b)) cut.add(rest);
                }
                left = cut;
            }
            for (S const& piece : left) pieces.add(piece);
        }
        return made_of(pieces);
    }

    // A ∪ B: A, and what B has more.
    friend constexpr finite_union union_of(finite_union const& first, finite_union const& second) {
        detail::gathered<S> pieces;
        for (S const& a : first) pieces.add(a);
        for (S const& b : difference(second, first)) pieces.add(b);
        return made_of(pieces);
    }

    // A Δ B: the points of exactly one of the two.
    friend constexpr finite_union symmetric_difference(finite_union const& first, finite_union const& second) {
        detail::gathered<S> pieces;
        for (S const& a : difference(first, second)) pieces.add(a);
        for (S const& b : difference(second, first)) pieces.add(b);
        return made_of(pieces);
    }

    friend constexpr finite_union operator&(finite_union const& first, finite_union const& second) { return intersection(first, second); }
    friend constexpr finite_union operator|(finite_union const& first, finite_union const& second) { return union_of(first, second); }
    friend constexpr finite_union operator-(finite_union const& first, finite_union const& second) { return difference(first, second); }
    friend constexpr finite_union operator^(finite_union const& first, finite_union const& second) {
        return symmetric_difference(first, second);
    }
    constexpr finite_union& operator&=(finite_union const& other) { return *this = intersection(*this, other); }
    constexpr finite_union& operator|=(finite_union const& other) { return *this = union_of(*this, other); }
    constexpr finite_union& operator-=(finite_union const& other) { return *this = difference(*this, other); }
    constexpr finite_union& operator^=(finite_union const& other) { return *this = symmetric_difference(*this, other); }

    // The complement in the whole space of the family (the line, a product of lines).
    friend constexpr finite_union complement(finite_union const& set)
        requires requires { S::entire(); }
    {
        return difference(finite_union(S::entire()), set);
    }

private:
    friend struct detail::union_access;

    // The union of pieces that do not meet, in the normal form of the family when it has one.
    static constexpr finite_union made_of(detail::gathered<S>& pieces) {
        if constexpr (detail::simplified<S>) {
            simplify(pieces.room().data(), pieces.kept());
        }
        pieces.room().shrink(pieces.kept());
        finite_union u;
        u.pieces_ = static_cast<lever::detail::buffer<S>&&>(pieces.room());
        return u;
    }

    lever::detail::buffer<S> pieces_;
};

namespace detail {

struct union_access {
    // The union of the first `kept` sets of `pieces`, which the caller has made disjoint and not empty
    // (and in the normal form of the family, when it has one).
    template <class S>
    static constexpr finite_union<S> of_disjoint(lever::detail::buffer<S> pieces, std::size_t kept) {
        pieces.shrink(kept);
        finite_union<S> u;
        u.pieces_ = static_cast<lever::detail::buffer<S>&&>(pieces);
        return u;
    }
};

// A type of sets of a family whose difference is a finite union of them (see sets::semiring_of_sets,
// notions/sets/semiring.hpp, which also asks the rest).
template <class S>
concept cut_in_pieces = std::regular<S> && requires(S const& first, S const& second) {
    { first.is_empty() } -> std::convertible_to<bool>;
    { intersection(first, second) } -> std::convertible_to<S>;
    { difference(first, second) } -> std::same_as<finite_union<S>>;
};

} // namespace detail

// The same operations between two sets of the family, whose union is no set of the family in general.
// (Their difference is theirs already; their intersection is a set of the family.)
template <detail::cut_in_pieces S>
constexpr finite_union<S> union_of(S const& first, S const& second) {
    return union_of(finite_union<S>(first), finite_union<S>(second));
}
template <detail::cut_in_pieces S>
constexpr finite_union<S> symmetric_difference(S const& first, S const& second) {
    return symmetric_difference(finite_union<S>(first), finite_union<S>(second));
}
template <detail::cut_in_pieces S>
constexpr finite_union<S> complement(S const& set)
    requires requires { S::entire(); }
{
    return difference(S::entire(), set);
}
template <detail::cut_in_pieces S>
constexpr S operator&(S const& first, S const& second) {
    return intersection(first, second);
}
template <detail::cut_in_pieces S>
constexpr finite_union<S> operator|(S const& first, S const& second) {
    return union_of(first, second);
}
template <detail::cut_in_pieces S>
constexpr finite_union<S> operator-(S const& first, S const& second) {
    return difference(first, second);
}
template <detail::cut_in_pieces S>
constexpr finite_union<S> operator^(S const& first, S const& second) {
    return symmetric_difference(first, second);
}

} // namespace lever::sets
