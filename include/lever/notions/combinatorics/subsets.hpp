// Two classes of subsets (design/decisions.md S77, S78; the protocol: notions/combinatorics/classes.hpp),
// both ranked:
//
//     namespace combin = lever::combinatorics;
//     combin::combinations(4, 2);   // the subsets of 2 elements of {0, 1, 2, 3}: {0,1} {0,2} {1,2} {0,3} {1,3} {2,3}
//     combin::subsets(3);           // every subset of {0, 1, 2}: ∅ {0} {1} {0,1} {2} {0,2} {1,2} {0,1,2}
//
// combinations(n, k): the subsets of k elements of {0, …, n − 1}, the combinations of k elements among
// n. binomial(n, k) of them (none for k > n). The rank of {c₁ < c₂ < … < c_k} is
// C(c₁, 1) + C(c₂, 2) + … + C(c_k, k) — the combinatorial number system (Knuth, The Art of Computer
// Programming, vol. 4A, 2011, §7.2.1.3) — which does not depend on n: the combinations among n are
// the first ones among n + 1.
//
// subsets(n): the subsets of {0, …, n − 1}, 2ⁿ of them. The rank of a subset is its binary writing,
// Σ 2ⁱ over its elements.
//
// Both list their subsets in the order of the type, that of the binary writing (notions/combinatorics/
// subset.hpp) — for the combinations, not the order of a dictionary on their increasing writing,
// which other libraries follow ({0,1} {0,2} {0,3} {1,2} …).
//
// Costs, for combinations: the cardinal as binomial; the rank O(k²) operations of machine, k binomials
// in a ring; the object of a rank O(k² log n) operations, of machine or of the ordered ring; a step
// of the listing O(1) on average. For subsets: every operation O(n) at most (the rank in a ring:
// 2 log₂ n products for each element; the object of a rank given in an ordered ring: n sums and
// comparisons, and n elements of the ring in memory); a step of the listing O(1) on average.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/combinatorics/classes.hpp>
#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/combinatorics/detail/deal.hpp>
#include <lever/notions/combinatorics/detail/sort.hpp>
#include <lever/notions/combinatorics/subset.hpp>
#include <lever/notions/core/detail/buffer.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::combinatorics {

// The subsets of k elements of {0, …, n − 1}: the combinations of k elements among n.
class combinations {
public:
    using object = subset;

    // The class of the empty set alone.
    constexpr combinations() noexcept = default;
    constexpr combinations(std::uint64_t n, std::uint64_t k) noexcept : elements_(n), chosen_(k), size_(detail::choose(n, k)) {}

    template <ring R>
    constexpr R cardinal() const {
        return binomial<R>(elements_, chosen_);
    }
    constexpr std::uint64_t size() const { return detail::machine(size_); }

    constexpr bool contains(subset const& s) const noexcept {
        return s.size() == chosen_ && (s.is_empty() || s.end()[-1] < elements_);
    }

    constexpr detail::listing<combinations> begin() const { return detail::listing<combinations>(*this); }
    constexpr detail::last end() const noexcept { return {}; }

    constexpr std::uint64_t rank(subset const& s) const {
        (void)size(); // refuses a class of 2^64 subsets or more
        if (!contains(s)) {
            detail::no_object();
        }
        std::uint64_t r = 0;
        for (std::size_t i = 0; i < s.size(); ++i) r += detail::choose(s.begin()[i], i + 1).value;
        return r;
    }
    template <ring R>
    constexpr R rank(subset const& s) const {
        if (!contains(s)) {
            detail::no_object();
        }
        R r(0);
        for (std::size_t i = 0; i < s.size(); ++i) r = static_cast<R>(r + binomial<R>(s.begin()[i], i + 1));
        return r;
    }

    // The subset of rank i, in 64 bits: its elements from the largest one, each the largest c that
    // leaves C(c, j) below what is left of the rank …
    constexpr subset operator[](std::uint64_t i) const {
        if (i >= size()) {
            detail::no_rank();
        }
        subset s = detail::subset_access::with_room(static_cast<std::size_t>(chosen_));
        std::size_t* const a = detail::subset_access::storage(s);
        std::uint64_t above = elements_;
        for (std::size_t j = static_cast<std::size_t>(chosen_); j > 0; --j) {
            std::uint64_t low = j - 1, high = above; // C(low, j) ≤ i < C(high, j)
            while (high - low > 1) {
                std::uint64_t const middle = low + (high - low) / 2;
                detail::natural const c = detail::choose(middle, j);
                if (c.fits && c.value <= i) {
                    low = middle;
                } else {
                    high = middle;
                }
            }
            a[j - 1] = static_cast<std::size_t>(low);
            i -= detail::choose(low, j).value;
            above = low;
        }
        detail::subset_access::first(s) = 0;
        return s;
    }
    // … and of rank r in an ordered ring.
    template <detail::big_rank I>
    constexpr subset operator[](I r) const {
        if (r < I(0) || !(r < binomial<I>(elements_, chosen_))) {
            detail::no_rank();
        }
        subset s = detail::subset_access::with_room(static_cast<std::size_t>(chosen_));
        std::size_t* const a = detail::subset_access::storage(s);
        std::uint64_t above = elements_;
        for (std::size_t j = static_cast<std::size_t>(chosen_); j > 0; --j) {
            std::uint64_t low = j - 1, high = above; // C(low, j) ≤ r < C(high, j)
            while (high - low > 1) {
                std::uint64_t const middle = low + (high - low) / 2;
                if (r < binomial<I>(middle, j)) {
                    high = middle;
                } else {
                    low = middle;
                }
            }
            a[j - 1] = static_cast<std::size_t>(low);
            r = static_cast<I>(r - binomial<I>(low, j));
            above = low;
        }
        if (!(r == I(0))) {
            detail::no_rank(); // no whole number
        }
        detail::subset_access::first(s) = 0;
        return s;
    }

    // The set of the first k cards of the pack 0, …, n − 1 shuffled by the choices: the set of the
    // arrangement that the same choices give to lever::combinatorics::arrangements(n, k). Each subset
    // comes from the k! orders of its cards.
    template <class Choose>
    constexpr bool from_choices(Choose&& choose, subset& s) const {
        if (chosen_ > elements_) {
            return false;
        }
        s = detail::subset_access::with_room(static_cast<std::size_t>(chosen_));
        std::size_t* const a = detail::subset_access::storage(s);
        detail::deal(elements_, static_cast<std::size_t>(chosen_), choose, a);
        detail::sort(a, static_cast<std::size_t>(chosen_));
        detail::subset_access::first(s) = 0;
        return true;
    }

    friend constexpr bool operator==(combinations const&, combinations const&) noexcept = default;

private:
    friend class detail::listing<combinations>;

    // The first subset, {0, …, k − 1}; false when the class is empty.
    constexpr bool first(subset& s) const {
        if (chosen_ > elements_) {
            return false;
        }
        s = detail::subset_access::with_room(static_cast<std::size_t>(chosen_));
        for (std::size_t i = 0; i < chosen_; ++i) detail::subset_access::storage(s)[i] = i;
        detail::subset_access::first(s) = 0;
        return true;
    }
    // The next subset: the least element that can grow without meeting the next one grows by one,
    // and the elements below it go back to 0, 1, 2, … False after the last subset.
    constexpr bool next(subset& s) const noexcept {
        std::size_t* const a = detail::subset_access::storage(s);
        std::size_t const k = s.size();
        for (std::size_t i = 0; i < k; ++i) {
            std::uint64_t const limit = i + 1 < k ? a[i + 1] : elements_;
            if (a[i] + 1 < limit) {
                ++a[i];
                for (std::size_t j = 0; j < i; ++j) a[j] = j;
                return true;
            }
        }
        return false;
    }

    std::uint64_t elements_ = 0, chosen_ = 0;
    detail::natural size_{};
};

// The subsets of {0, …, n − 1}.
class subsets {
public:
    using object = subset;

    // The class of the empty set alone.
    constexpr subsets() noexcept = default;
    constexpr explicit subsets(std::uint64_t n) noexcept : elements_(n) {
        for (std::uint64_t i = 0; i < n && size_.fits; ++i) size_ *= 2; // at most 64 steps
    }

    template <ring R>
    constexpr R cardinal() const {
        return detail::power<R>(2, elements_);
    }
    constexpr std::uint64_t size() const { return detail::machine(size_); }

    constexpr bool contains(subset const& s) const noexcept { return s.is_empty() || s.end()[-1] < elements_; }

    constexpr detail::listing<subsets> begin() const { return detail::listing<subsets>(*this); }
    constexpr detail::last end() const noexcept { return {}; }

    constexpr std::uint64_t rank(subset const& s) const {
        (void)size(); // refuses a class of 2^64 subsets or more: here the elements are below 64
        if (!contains(s)) {
            detail::no_object();
        }
        std::uint64_t r = 0;
        for (std::size_t const element : s) r |= std::uint64_t{1} << element;
        return r;
    }
    template <ring R>
    constexpr R rank(subset const& s) const {
        if (!contains(s)) {
            detail::no_object();
        }
        R r(0);
        for (std::size_t const element : s) r = static_cast<R>(r + detail::power<R>(2, element));
        return r;
    }

    // The subset of rank i, in 64 bits: the places of the bits of i …
    constexpr subset operator[](std::uint64_t i) const {
        if (i >= size()) {
            detail::no_rank();
        }
        std::size_t bits = 0;
        for (std::uint64_t left = i; left != 0; left &= left - 1) ++bits;
        subset s = detail::subset_access::with_room(bits);
        std::size_t* const a = detail::subset_access::storage(s);
        std::size_t kept = 0;
        for (std::size_t place = 0; i != 0; ++place, i >>= 1) {
            if ((i & 1) != 0) {
                a[kept++] = place;
            }
        }
        detail::subset_access::first(s) = 0;
        return s;
    }
    // … and of rank r in an ordered ring: the powers of 2 that r holds, from the largest one.
    template <detail::big_rank I>
    constexpr subset operator[](I r) const {
        std::size_t const n = static_cast<std::size_t>(elements_);
        lever::detail::buffer<I> two_to(n + 1);
        two_to.data()[0] = I(1);
        for (std::size_t i = 1; i <= n; ++i) two_to.data()[i] = static_cast<I>(two_to.data()[i - 1] + two_to.data()[i - 1]);
        if (r < I(0) || !(r < two_to.data()[n])) {
            detail::no_rank();
        }
        subset s = detail::subset_access::with_room(n);
        std::size_t* const a = detail::subset_access::storage(s);
        std::size_t place = n; // from the largest element, written at the end of the room: they come out increasing
        for (std::size_t i = n; i-- > 0;) {
            if (!(r < two_to.data()[i])) {
                a[--place] = i;
                r = static_cast<I>(r - two_to.data()[i]);
            }
        }
        if (!(r == I(0))) {
            detail::no_rank(); // no whole number
        }
        detail::subset_access::first(s) = place;
        return s;
    }

    // n choices below 2, one for each of 0, 1, …, n − 1 in this order: the elements whose choice is 1 —
    // the places of the letters 1 of the word that the same choices give to
    // lever::combinatorics::words(2, n).
    template <class Choose>
    constexpr bool from_choices(Choose&& choose, subset& s) const {
        std::size_t const n = static_cast<std::size_t>(elements_);
        lever::detail::buffer<std::size_t> kept(n);
        std::size_t size = 0;
        for (std::size_t i = 0; i < n; ++i) {
            if (choose(std::uint64_t{2}) != 0) {
                kept.data()[size++] = i;
            }
        }
        s = detail::subset_access::with_room(size);
        for (std::size_t i = 0; i < size; ++i) detail::subset_access::storage(s)[i] = kept.data()[i];
        detail::subset_access::first(s) = 0;
        return true;
    }

    friend constexpr bool operator==(subsets const&, subsets const&) noexcept = default;

private:
    friend class detail::listing<subsets>;

    // The first subset, ∅ — with room for n elements, which the steps fill from the end.
    constexpr bool first(subset& s) const {
        s = detail::subset_access::with_room(static_cast<std::size_t>(elements_));
        return true;
    }
    // The next subset, as a counter in base 2: the elements 0, 1, …, j − 1 at the bottom leave, and j
    // comes in. False after the last subset, {0, …, n − 1}.
    constexpr bool next(subset& s) const noexcept {
        std::size_t* const a = detail::subset_access::storage(s);
        std::size_t& first = detail::subset_access::first(s);
        std::size_t const room = detail::subset_access::capacity(s);
        std::size_t j = 0;
        while (first + j < room && a[first + j] == j) ++j;
        if (j == elements_) {
            return false;
        }
        first += j;
        a[--first] = j;
        return true;
    }

    std::uint64_t elements_ = 0;
    detail::natural size_{};
};

} // namespace lever::combinatorics
