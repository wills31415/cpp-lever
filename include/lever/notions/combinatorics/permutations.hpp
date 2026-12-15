// Two classes of permutations (design/decisions.md S77; the protocol: notions/combinatorics/classes.hpp):
//
//     namespace combin = lever::combinatorics;
//     combin::permutations(3);      // the permutations of {0, 1, 2}: 012 021 102 120 201 210 (by their images)
//     combin::derangements(3);      // those with no fixed point: 120 201
//
// permutations(n): the symmetric group Sₙ, n! permutations; a ranked class. The rank of a permutation
// is the number that its Lehmer code writes in the factorial base: the i-th digit counts the images
// after s(i) that are below it.
//
// derangements(n): the permutations of n elements with no fixed point, subfactorial(n) of them (one
// for n = 0, none for n = 1). Not ranked: the class lists its objects, it does not number them. The
// listing goes from a derangement to the next one directly. (Skipping the permutations that have a
// fixed point would not do, though one permutation in e is a derangement: the (n − 1)! that fix 0 come
// first, all together.) What makes it direct: images given to the first places, none of them fixed,
// can always be completed into a derangement — unless one place is left, the last, and its own
// element with it.
//
// Both list their permutations in the order of the type, that of a dictionary on the images
// (notions/combinatorics/permutation.hpp).
//
// Costs, for permutations: membership O(1); the rank and the object of a rank O(n²); a step of the
// listing O(1) on average, O(n) at most. For derangements: membership O(n); a step of the listing O(1)
// on average, O(n²) at most.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/combinatorics/classes.hpp>
#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/combinatorics/detail/deal.hpp>
#include <lever/notions/combinatorics/permutation.hpp>
#include <lever/notions/core/detail/buffer.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::combinatorics {

namespace detail {

struct permutation_access {
    static constexpr std::size_t* images(permutation& s) noexcept { return s.images_.data(); }

    // The next permutation in the order of a dictionary, in place: the last image that is below the
    // one after it takes the least larger image among those after it, and the images after it are
    // put in increasing order. False after the last permutation (the images decreasing).
    static constexpr bool next(permutation& s) noexcept {
        std::size_t* const a = s.images_.data();
        std::size_t const n = s.size();
        if (n < 2) {
            return false;
        }
        std::size_t i = n - 1;
        while (i > 0 && a[i - 1] > a[i]) --i;
        if (i == 0) {
            return false;
        }
        std::size_t j = n - 1;
        while (a[j] < a[i - 1]) --j;
        std::size_t held = a[i - 1];
        a[i - 1] = a[j];
        a[j] = held;
        for (std::size_t low = i, high = n - 1; low < high; ++low, --high) {
            held = a[low];
            a[low] = a[high];
            a[high] = held;
        }
        return true;
    }

    // The least derangement that begins as s does before the place `from`: the images at the places
    // from `from` on are put there again in the least order that fixes none of them. Each place takes
    // the least image left that is not its own; the place before the last one also leaves the last
    // one an image that is not its own. False when there is none: one place, and its own image.
    static constexpr bool least_without_fixed_point(permutation& s, std::size_t from) noexcept {
        std::size_t* const a = s.images_.data();
        std::size_t const n = s.size();
        for (std::size_t i = from + 1; i < n; ++i) { // the images left, increasing (an insertion sort)
            std::size_t const held = a[i];
            std::size_t j = i;
            for (; j > from && a[j - 1] > held; --j) a[j] = a[j - 1];
            a[j] = held;
        }
        for (std::size_t j = from; j < n; ++j) {
            bool const own = a[j] == j;
            bool const leaves_own = j + 2 == n && a[j + 1] == j + 1;
            if (own || leaves_own) {
                if (j + 1 == n) {
                    return false;
                }
                std::size_t const held = a[j]; // the next image left: what stays is still increasing
                a[j] = a[j + 1];
                a[j + 1] = held;
            }
        }
        return true;
    }

    // The next derangement in the order of a dictionary, in place: the last place whose image can
    // grow — to an image after it, not its own, that leaves a derangement possible — takes the least
    // such image, and the places after it the least derangement. False after the last one.
    static constexpr bool next_without_fixed_point(permutation& s) noexcept {
        std::size_t* const a = s.images_.data();
        std::size_t const n = s.size();
        for (std::size_t i = n < 2 ? 0 : n - 1; i-- > 0;) {
            std::size_t chosen = n; // the place of the least image after i that is above a[i] and may go to i
            for (std::size_t j = i + 1; j < n; ++j) {
                bool const allowed = a[j] > a[i] && a[j] != i && (i + 2 != n || a[i] != n - 1);
                if (allowed && (chosen == n || a[j] < a[chosen])) {
                    chosen = j;
                }
            }
            if (chosen != n) {
                std::size_t const held = a[i];
                a[i] = a[chosen];
                a[chosen] = held;
                return least_without_fixed_point(s, i + 1);
            }
        }
        return false;
    }
};

} // namespace detail

// The permutations of {0, …, n − 1}.
class permutations {
public:
    using object = permutation;

    // The class of the permutation of the empty set alone.
    constexpr permutations() noexcept = default;
    constexpr explicit permutations(std::uint64_t n) noexcept : elements_(n) {
        for (std::uint64_t i = 2; i <= n && size_.fits; ++i) size_ *= i;
    }

    template <ring R>
    constexpr R cardinal() const {
        return factorial<R>(elements_);
    }
    constexpr std::uint64_t size() const { return detail::machine(size_); }

    constexpr bool contains(permutation const& s) const noexcept { return s.size() == elements_; }

    constexpr detail::listing<permutations> begin() const { return detail::listing<permutations>(*this); }
    constexpr detail::last end() const noexcept { return {}; }

    constexpr std::uint64_t rank(permutation const& s) const {
        (void)size(); // refuses a class of 2^64 permutations or more
        if (!contains(s)) {
            detail::no_object();
        }
        lever::detail::buffer<std::size_t> digits(s.size());
        detail::code(s.begin(), s.size(), digits.data());
        std::size_t const n = s.size();
        return detail::written(n, [n](std::size_t i) { return n - i; }, [&digits](std::size_t i) { return digits.data()[i]; });
    }
    template <ring R>
    constexpr R rank(permutation const& s) const {
        if (!contains(s)) {
            detail::no_object();
        }
        lever::detail::buffer<std::size_t> digits(s.size());
        detail::code(s.begin(), s.size(), digits.data());
        std::size_t const n = s.size();
        return detail::written_in<R>(n, [n](std::size_t i) { return n - i; }, [&digits](std::size_t i) { return digits.data()[i]; });
    }

    // The permutation of rank i, in 64 bits …
    constexpr permutation operator[](std::uint64_t i) const {
        if (i >= size()) {
            detail::no_rank();
        }
        permutation s = permutation::identity(static_cast<std::size_t>(elements_));
        std::size_t const n = s.size();
        detail::digits(i, n, [n](std::size_t j) { return n - j; }, detail::permutation_access::images(s));
        detail::decode(detail::permutation_access::images(s), n);
        return s;
    }
    // … and of rank r in an ordered ring.
    template <detail::big_rank I>
    constexpr permutation operator[](I const& r) const {
        permutation s = permutation::identity(static_cast<std::size_t>(elements_));
        std::size_t const n = s.size();
        lever::detail::buffer<std::size_t> digits(n); // the images stay a permutation if r is refused
        if (!detail::digits(r, n, [n](std::size_t j) { return n - j; }, digits.data())) {
            detail::no_rank();
        }
        detail::decode(digits.data(), n);
        for (std::size_t j = 0; j < n; ++j) detail::permutation_access::images(s)[j] = digits.data()[j];
        return s;
    }

    // The pack 0, …, n − 1 shuffled by the choices, of bounds n, n − 1, …, 2: s(i) is the card that comes
    // to the place i (notions/combinatorics/detail/deal.hpp).
    template <class Choose>
    constexpr bool from_choices(Choose&& choose, permutation& s) const {
        s = permutation::identity(static_cast<std::size_t>(elements_));
        lever::detail::buffer<std::size_t> dealt(s.size()); // the images stay a permutation while they are dealt
        (void)detail::deal(elements_, s.size(), choose, dealt.data(), [](std::size_t, std::size_t) { return false; }, true);
        for (std::size_t i = 0; i < s.size(); ++i) detail::permutation_access::images(s)[i] = dealt.data()[i];
        return true;
    }

    friend constexpr bool operator==(permutations const&, permutations const&) noexcept = default;

private:
    friend class detail::listing<permutations>;

    // The first permutation, the identity.
    constexpr bool first(permutation& s) const {
        s = permutation::identity(static_cast<std::size_t>(elements_));
        return true;
    }
    constexpr bool next(permutation& s) const noexcept { return detail::permutation_access::next(s); }

    std::uint64_t elements_ = 0;
    detail::natural size_{};
};

// The derangements of {0, …, n − 1}: its permutations with no fixed point.
class derangements {
public:
    using object = permutation;

    // The class of the permutation of the empty set alone, which fixes nothing.
    constexpr derangements() noexcept = default;
    constexpr explicit derangements(std::uint64_t n) noexcept : elements_(n) {
        // !i = i · !(i − 1) + (−1)ⁱ, in 64 bits while it fits (to n = 20).
        for (std::uint64_t i = 1; i <= n && size_.fits; ++i) {
            size_ *= i;
            if (size_.fits) {
                size_.value = i % 2 == 0 ? size_.value + 1 : size_.value - 1;
            }
        }
    }

    template <ring R>
    constexpr R cardinal() const {
        return subfactorial<R>(elements_);
    }
    constexpr std::uint64_t size() const { return detail::machine(size_); }

    constexpr bool contains(permutation const& s) const noexcept { return s.size() == elements_ && fixed_points(s) == 0; }

    constexpr detail::listing<derangements> begin() const { return detail::listing<derangements>(*this); }
    constexpr detail::last end() const noexcept { return {}; }

    // The same shuffle, refused as soon as a card comes to its own place: the choices that are not
    // refused give the derangements, each once.
    template <class Choose>
    constexpr bool from_choices(Choose&& choose, permutation& s) const {
        s = permutation::identity(static_cast<std::size_t>(elements_));
        lever::detail::buffer<std::size_t> dealt(s.size());
        if (!detail::deal(elements_, s.size(), choose, dealt.data(), [](std::size_t place, std::size_t card) { return place == card; }, true)) {
            return false;
        }
        for (std::size_t i = 0; i < s.size(); ++i) detail::permutation_access::images(s)[i] = dealt.data()[i];
        return true;
    }

    friend constexpr bool operator==(derangements const&, derangements const&) noexcept = default;

private:
    friend class detail::listing<derangements>;

    // The first derangement: (1, 0, 3, 2, …) for an even n; false when there is none (n = 1).
    constexpr bool first(permutation& s) const {
        s = permutation::identity(static_cast<std::size_t>(elements_));
        return detail::permutation_access::least_without_fixed_point(s, 0);
    }
    constexpr bool next(permutation& s) const noexcept { return detail::permutation_access::next_without_fixed_point(s); }

    std::uint64_t elements_ = 0;
    detail::natural size_{};
};

} // namespace lever::combinatorics
