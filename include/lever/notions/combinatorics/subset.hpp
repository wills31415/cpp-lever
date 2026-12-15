// lever::combinatorics::subset: a finite set of natural numbers, as {3, 17, 22} (design/decisions.md
// S77, S78). Regular; constexpr.
//
//     namespace combin = lever::combinatorics;
//     combin::subset const hand{17, 3, 22};               // {3, 17, 22}: the order of writing does not count
//     hand.size() == 3 && hand.contains(17);
//     for (std::size_t i : hand) …                        // 3, 17, 22: increasing
//     hand | combin::subset{3, 4};                        // the union {3, 4, 17, 22}; also union_of(s, t)
//     hand.subset_of(combin::subset{3, 17, 22, 40});      // inclusion
//     complement(combin::subset{0, 2}, 4);                // {1, 3}: what {0, 1, 2, 3} has more
//     for (card const& c : select(hand, deck)) …          // deck[3], deck[17], deck[22]
//
// A subset is the object of several families — the combinations (the subsets of k elements), all the
// subsets of {0, …, n − 1}. The type holds no constraint and knows no n: it is a finite part of ℕ, and
// the class says which subsets are its own (lever::combinatorics::combinations, subsets;
// notions/combinatorics/subsets.hpp). An element written twice counts once, as {3, 3, 17} = {3, 17}.
//
// The subsets are ordered by their binary writing, the number Σ 2ⁱ over their elements — the
// colexicographic order: the one with the larger largest element is the larger, then the next
// largest decides, and a subset that another one continues downwards comes first ({5} < {3, 5}). It
// is the order in which the classes list them. So `<` is not inclusion: that is s.subset_of(t).
//
// The operations of sets have an operator and a name each: s & t and intersection(s, t), s | t and
// union_of(s, t) (`union` is a word of the language), s − t and difference(s, t), s ^ t and
// symmetric_difference(s, t). With contains, subset_of, is_empty and intersection, a subset is a set
// for lever::sets, whose conformance suite it passes.
//
// select(s, v) applies a subset to a sequence of the user: the elements of v at the indices of s,
// increasing — a view, as for a word (notions/combinatorics/word.hpp).
//
// Costs, for subsets of k elements at most: construction O(k log k); contains O(log k); ==, <=>,
// subset_of, the four operations O(k); complement(s, n) O(n). Every contract is wide.
#pragma once

#include <lever/notions/combinatorics/detail/selection.hpp>
#include <lever/notions/combinatorics/detail/sort.hpp>
#include <lever/notions/core/detail/buffer.hpp>

#include <compare>
#include <concepts>
#include <cstddef>
#include <initializer_list>

namespace lever::combinatorics {

namespace detail {
struct subset_access; // the classes of subsets step from one to the next in place
}

class subset {
public:
    // The empty set.
    constexpr subset() noexcept = default;

    // The set of these elements, in any order; an element written twice counts once.
    constexpr subset(std::initializer_list<std::size_t> elements) : storage_(elements.size()) {
        std::size_t i = 0;
        for (std::size_t const element : elements) storage_.data()[i++] = element;
        normalize();
    }

    // The same from a contiguous sequence: anything that gives data() and size() (an array, a vector,
    // a word: the set of its letters), explicitly.
    template <class C>
        requires requires(C const& c) {
            { c.data() } -> std::convertible_to<std::size_t const*>;
            { c.size() } -> std::convertible_to<std::size_t>;
        }
    constexpr explicit subset(C const& elements) : storage_(static_cast<std::size_t>(elements.size())) {
        std::size_t const* const from = elements.data();
        for (std::size_t i = 0; i < storage_.size(); ++i) storage_.data()[i] = from[i];
        normalize();
    }

    // The number of elements.
    constexpr std::size_t size() const noexcept { return storage_.size() - first_; }
    constexpr bool is_empty() const noexcept { return size() == 0; }

    // i ∈ s, by bisection.
    constexpr bool contains(std::size_t i) const noexcept {
        std::size_t const* const a = begin();
        std::size_t low = 0, high = size();
        while (low < high) {
            std::size_t const middle = low + (high - low) / 2;
            if (a[middle] < i) {
                low = middle + 1;
            } else {
                high = middle;
            }
        }
        return low < size() && a[low] == i;
    }

    // The elements, increasing: a contiguous sequence (data() and size()), from which
    // lever::combinatorics::word(s) makes the increasing word of the elements.
    constexpr std::size_t const* begin() const noexcept { return storage_.data() + first_; }
    constexpr std::size_t const* end() const noexcept { return storage_.data() + storage_.size(); }
    constexpr std::size_t const* data() const noexcept { return begin(); }

    friend constexpr bool operator==(subset const& s, subset const& t) noexcept {
        if (s.size() != t.size()) {
            return false;
        }
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s.begin()[i] != t.begin()[i]) {
                return false;
            }
        }
        return true;
    }

    // The order of the binary writing Σ 2ⁱ: the largest elements are compared first, and the subset
    // that has elements left when the other has none is the larger.
    friend constexpr std::strong_ordering operator<=>(subset const& s, subset const& t) noexcept {
        std::size_t i = s.size(), j = t.size();
        while (i > 0 && j > 0) {
            --i;
            --j;
            if (s.begin()[i] != t.begin()[j]) {
                return s.begin()[i] <=> t.begin()[j];
            }
        }
        return i <=> j;
    }

    // s ⊆ t.
    constexpr bool subset_of(subset const& t) const noexcept {
        std::size_t j = 0;
        for (std::size_t const element : *this) {
            while (j < t.size() && t.begin()[j] < element) ++j;
            if (j == t.size() || t.begin()[j] != element) {
                return false;
            }
        }
        return true;
    }

    // s ∩ t, s ∪ t, s ∖ t, s Δ t (the elements of exactly one of the two).
    friend constexpr subset intersection(subset const& s, subset const& t) { return merged(s, t, false, true, false); }
    friend constexpr subset union_of(subset const& s, subset const& t) { return merged(s, t, true, true, true); }
    friend constexpr subset difference(subset const& s, subset const& t) { return merged(s, t, true, false, false); }
    friend constexpr subset symmetric_difference(subset const& s, subset const& t) { return merged(s, t, true, false, true); }
    friend constexpr subset operator&(subset const& s, subset const& t) { return intersection(s, t); }
    friend constexpr subset operator|(subset const& s, subset const& t) { return union_of(s, t); }
    friend constexpr subset operator-(subset const& s, subset const& t) { return difference(s, t); }
    friend constexpr subset operator^(subset const& s, subset const& t) { return symmetric_difference(s, t); }
    constexpr subset& operator&=(subset const& t) { return *this = intersection(*this, t); }
    constexpr subset& operator|=(subset const& t) { return *this = union_of(*this, t); }
    constexpr subset& operator-=(subset const& t) { return *this = difference(*this, t); }
    constexpr subset& operator^=(subset const& t) { return *this = symmetric_difference(*this, t); }

    // {0, …, n − 1} ∖ s: the complement of s in the set of the first n natural numbers.
    friend constexpr subset complement(subset const& s, std::size_t n) {
        subset r;
        r.storage_ = lever::detail::buffer<std::size_t>(n);
        std::size_t kept = 0, j = 0;
        for (std::size_t i = 0; i < n; ++i) {
            while (j < s.size() && s.begin()[j] < i) ++j;
            if (j == s.size() || s.begin()[j] != i) {
                r.storage_.data()[kept++] = i;
            }
        }
        r.storage_.shrink(kept);
        return r;
    }

private:
    friend struct detail::subset_access;

    // The elements in increasing order, each once.
    constexpr void normalize() {
        std::size_t* const a = storage_.data();
        std::size_t const written = storage_.size();
        detail::sort(a, written);
        std::size_t kept = 0;
        for (std::size_t i = 0; i < written; ++i) {
            if (kept == 0 || a[kept - 1] != a[i]) {
                a[kept++] = a[i];
            }
        }
        storage_.shrink(kept);
    }

    // The elements of s alone (if `first`), of both (if `both`), of t alone (if `second`), by one walk
    // through the two.
    static constexpr subset merged(subset const& s, subset const& t, bool first, bool both, bool second) {
        subset r;
        r.storage_ = lever::detail::buffer<std::size_t>(s.size() + t.size());
        std::size_t* const out = r.storage_.data();
        std::size_t kept = 0, i = 0, j = 0;
        while (i < s.size() || j < t.size()) {
            if (j == t.size() || (i < s.size() && s.begin()[i] < t.begin()[j])) {
                if (first) {
                    out[kept++] = s.begin()[i];
                }
                ++i;
            } else if (i == s.size() || t.begin()[j] < s.begin()[i]) {
                if (second) {
                    out[kept++] = t.begin()[j];
                }
                ++j;
            } else {
                if (both) {
                    out[kept++] = s.begin()[i];
                }
                ++i;
                ++j;
            }
        }
        r.storage_.shrink(kept);
        return r;
    }

    // The elements are storage_[first_], …, to the end of the storage, increasing: the room before
    // them lets a class add a least element without moving the others.
    lever::detail::buffer<std::size_t> storage_;
    std::size_t first_ = 0;
};

namespace detail {

struct subset_access {
    // The empty set, with room for `capacity` elements.
    static constexpr subset with_room(std::size_t capacity) {
        subset s;
        s.storage_ = lever::detail::buffer<std::size_t>(capacity);
        s.first_ = capacity;
        return s;
    }
    // The storage, and the place of the least element in it.
    static constexpr std::size_t* storage(subset& s) noexcept { return s.storage_.data(); }
    static constexpr std::size_t capacity(subset const& s) noexcept { return s.storage_.size(); }
    static constexpr std::size_t& first(subset& s) noexcept { return s.first_; }
};

} // namespace detail

// The elements of v at the indices of s, increasing: a view (see the head of this file).
template <detail::indexed_sequence V>
constexpr detail::selection<subset, false, V> select(subset const& s, V const& v) {
    return {detail::designator<subset, false>{&s}, v};
}
template <detail::indexed_sequence V>
constexpr detail::selection<subset, true, V> select(subset&& s, V const& v) {
    return {detail::designator<subset, true>{static_cast<subset&&>(s)}, v};
}

} // namespace lever::combinatorics
