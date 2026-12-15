// lever::permutation: a permutation of {0, …, n − 1}, a bijection of that set onto itself — an element
// of the symmetric group Sₙ (design/decisions.md S75). Regular; constexpr.
//
//     lever::permutation const s{2, 0, 1};                    // s(0) = 2, s(1) = 0, s(2) = 1
//     auto const t = lever::permutation::from_cycles(3, {{0, 1}});   // the transposition (0 1)
//     (s * t)(0) == 0;                                        // s(t(0)) = s(1): t first
//     inverse(s) * s == lever::permutation::identity(3);
//     sign(s) == 1 && sign(t) == -1;                          // s is a 3-cycle: even
//     pow(s, -1) == inverse(s) && pow(s, 3).is_identity();
//
// A permutation is given by its images s(0), …, s(n − 1), checked once at construction: a sequence
// that is no permutation is outside the domain of the type (lever::outside_domain; charter §4.4,
// case 3), and every value of the type is a bijection. n is known at run time: the permutations of
// every size share the type, as the matrices of run-time extents do, and two permutations compose
// only when their sizes are equal (lever::shape_mismatch otherwise).
//
// The product is the composition of maps, the one on the right first: (s * t)(i) = s(t(i)).
// permute(s, v) moves the element of index i to the position s(i): permute(s, v)[s(i)] = v[i], so
// that permute(s * t, v) == permute(s, permute(t, v)) — the action of Sₙ on the sequences of length n.
//
// The permutations are ordered as their images are in a dictionary (the lexicographic order): s < t
// when s(i) < t(i) at the first i where they differ. It is the order in which the classes of
// permutations list them (lever::combinatorics::permutations, design/decisions.md S77).
//
// Costs, for the size n: construction, ==, <=>, *, inverse, pow (whatever the exponent: each cycle
// is turned at once), sign, cycle_count, fixed_points O(n); inversions O(n log n) (a merge sort).
// Every contract is wide except s(i) (i < n).
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/core/shape.hpp>

#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace lever {

namespace combinatorics::detail {
struct permutation_access; // the classes of permutations step from one to the next in place
}

class permutation {
public:
    // The permutation of the empty set.
    constexpr permutation() noexcept = default;

    // s from its images {s(0), …, s(n − 1)}: 0, …, n − 1, each once (lever::outside_domain otherwise).
    constexpr permutation(std::initializer_list<std::size_t> images) : images_(images.size()) {
        std::size_t i = 0;
        for (std::size_t const image : images) images_.data()[i++] = image;
        check();
    }

    // The same from a contiguous sequence of indices: anything that gives data() and size() (an array,
    // a vector, a span), explicitly.
    template <class C>
        requires requires(C const& c) {
            { c.data() } -> std::convertible_to<std::size_t const*>;
            { c.size() } -> std::convertible_to<std::size_t>;
        }
    constexpr explicit permutation(C const& images) : images_(static_cast<std::size_t>(images.size())) {
        std::size_t const* const from = images.data();
        for (std::size_t i = 0; i < size(); ++i) images_.data()[i] = from[i];
        check();
    }

    // The identity of {0, …, n − 1}.
    static constexpr permutation identity(std::size_t n) {
        permutation s;
        s.images_ = detail::buffer<std::size_t>(n);
        for (std::size_t i = 0; i < n; ++i) s.images_.data()[i] = i;
        return s;
    }

    // The product of disjoint cycles, each written (a₀ a₁ … aₖ): a₀ ↦ a₁ ↦ … ↦ aₖ ↦ a₀; the elements
    // that no cycle names are fixed. Cycles that meet, or that leave {0, …, n − 1}, give no permutation
    // (lever::outside_domain).
    static constexpr permutation from_cycles(std::size_t n,
                                             std::initializer_list<std::initializer_list<std::size_t>> cycles) {
        permutation s = identity(n);
        detail::buffer<bool> seen(n);
        for (auto const& cycle : cycles) {
            std::size_t const* const elements = cycle.begin();
            for (std::size_t k = 0; k < cycle.size(); ++k) {
                std::size_t const a = elements[k], b = elements[k + 1 == cycle.size() ? 0 : k + 1];
                if (a >= n || seen.data()[a]) {
                    throw outside_domain("lever::permutation: the cycles are disjoint and within {0, …, n − 1}");
                }
                seen.data()[a] = true;
                s.images_.data()[a] = b;
            }
        }
        return s;
    }

    // n: the permutation acts on {0, …, n − 1}.
    constexpr std::size_t size() const noexcept { return images_.size(); }

    // s(i); narrow contract: i < n.
    constexpr std::size_t operator()(std::size_t i) const {
        LEVER_PRE(i < size());
        return images_.data()[i];
    }

    // The images s(0), …, s(n − 1), in this order: a contiguous sequence (data() and size()), from which
    // lever::combinatorics::word(s) makes the word of the images.
    constexpr std::size_t const* begin() const noexcept { return images_.data(); }
    constexpr std::size_t const* end() const noexcept { return images_.data() + size(); }
    constexpr std::size_t const* data() const noexcept { return images_.data(); }

    constexpr bool is_identity() const noexcept { return fixed_points(*this) == size(); }

    // Equal sizes and equal images: permutations of different sizes are different.
    friend constexpr bool operator==(permutation const& s, permutation const& t) noexcept {
        if (s.size() != t.size()) {
            return false;
        }
        for (std::size_t i = 0; i < s.size(); ++i) {
            if (s.images_.data()[i] != t.images_.data()[i]) {
                return false;
            }
        }
        return true;
    }

    // The order of a dictionary on the images s(0), s(1), …; a permutation that begins another one
    // comes first.
    friend constexpr std::strong_ordering operator<=>(permutation const& s, permutation const& t) noexcept {
        std::size_t const shorter = s.size() < t.size() ? s.size() : t.size();
        for (std::size_t i = 0; i < shorter; ++i) {
            if (s.images_.data()[i] != t.images_.data()[i]) {
                return s.images_.data()[i] <=> t.images_.data()[i];
            }
        }
        return s.size() <=> t.size();
    }

    // The composition s ∘ t: (s * t)(i) = s(t(i)). Sizes that differ: lever::shape_mismatch.
    friend constexpr permutation operator*(permutation const& s, permutation const& t) {
        if (s.size() != t.size()) {
            throw shape_mismatch();
        }
        permutation r;
        r.images_ = detail::buffer<std::size_t>(s.size());
        for (std::size_t i = 0; i < s.size(); ++i) r.images_.data()[i] = s.images_.data()[t.images_.data()[i]];
        return r;
    }
    constexpr permutation& operator*=(permutation const& t) { return *this = *this * t; }

    // s⁻¹: inverse(s) * s and s * inverse(s) are the identity.
    friend constexpr permutation inverse(permutation const& s) {
        permutation r;
        r.images_ = detail::buffer<std::size_t>(s.size());
        for (std::size_t i = 0; i < s.size(); ++i) r.images_.data()[s.images_.data()[i]] = i;
        return r;
    }

    // sᵏ for any integer k (s⁰ the identity, s⁻¹ the inverse): on a cycle of length l, sᵏ moves each
    // element k mod l places along the cycle.
    friend constexpr permutation pow(permutation const& s, std::int64_t k) {
        std::size_t const n = s.size();
        permutation r;
        r.images_ = detail::buffer<std::size_t>(n);
        detail::buffer<std::size_t> cycle(n);
        detail::buffer<bool> seen(n);
        for (std::size_t first = 0; first < n; ++first) {
            if (seen.data()[first]) {
                continue;
            }
            std::size_t length = 0;
            for (std::size_t j = first; !seen.data()[j]; j = s.images_.data()[j]) {
                seen.data()[j] = true;
                cycle.data()[length++] = j;
            }
            auto const l = static_cast<std::int64_t>(length);
            auto const shift = static_cast<std::size_t>(((k % l) + l) % l);
            for (std::size_t p = 0; p < length; ++p) {
                std::size_t const q = p + shift < length ? p + shift : p + shift - length;
                r.images_.data()[cycle.data()[p]] = cycle.data()[q];
            }
        }
        return r;
    }

    // The number of cycles of s, the fixed points counted (each is a cycle of length 1).
    friend constexpr std::size_t cycle_count(permutation const& s) {
        std::size_t cycles = 0;
        detail::buffer<bool> seen(s.size());
        for (std::size_t first = 0; first < s.size(); ++first) {
            if (seen.data()[first]) {
                continue;
            }
            ++cycles;
            for (std::size_t j = first; !seen.data()[j]; j = s.images_.data()[j]) seen.data()[j] = true;
        }
        return cycles;
    }

    // The number of i with s(i) = i.
    friend constexpr std::size_t fixed_points(permutation const& s) noexcept {
        std::size_t fixed = 0;
        for (std::size_t i = 0; i < s.size(); ++i) fixed += s.images_.data()[i] == i ? 1 : 0;
        return fixed;
    }

    // The signature: +1 for an even permutation, −1 for an odd one — (−1)^(n − c) for c cycles, the
    // parity of the number of inversions, and a morphism: sign(s * t) = sign(s) · sign(t).
    friend constexpr int sign(permutation const& s) { return (s.size() - cycle_count(s)) % 2 == 0 ? 1 : -1; }

    // The number of pairs i < j with s(i) > s(j), by a merge sort of the images.
    friend constexpr std::uint64_t inversions(permutation const& s) {
        std::size_t const n = s.size();
        detail::buffer<std::size_t> a = s.images_, b(n);
        std::uint64_t pairs = 0;
        for (std::size_t width = 1; width < n; width *= 2) {
            for (std::size_t low = 0; low < n; low += 2 * width) {
                std::size_t const middle = low + width < n ? low + width : n;
                std::size_t const high = low + 2 * width < n ? low + 2 * width : n;
                std::size_t i = low, j = middle, k = low;
                while (i < middle && j < high) {
                    if (a.data()[j] < a.data()[i]) {
                        pairs += middle - i; // a[j] is below every element left in the first run
                        b.data()[k++] = a.data()[j++];
                    } else {
                        b.data()[k++] = a.data()[i++];
                    }
                }
                while (i < middle) b.data()[k++] = a.data()[i++];
                while (j < high) b.data()[k++] = a.data()[j++];
            }
            a.swap(b);
        }
        return pairs;
    }

private:
    friend struct combinatorics::detail::permutation_access;

    // The images are 0, …, n − 1, each once: checked at the entry, then carried by the type.
    constexpr void check() const {
        detail::buffer<bool> seen(size());
        for (std::size_t i = 0; i < size(); ++i) {
            std::size_t const image = images_.data()[i];
            if (image >= size() || seen.data()[image]) {
                throw outside_domain("lever::permutation: the images are 0, …, n − 1, each once");
            }
            seen.data()[image] = true;
        }
    }

    detail::buffer<std::size_t> images_;
};

// The action of s on a sequence v of length n: the element of index i goes to the position s(i),
// permute(s, v)[s(i)] = v[i]. v is anything regular that gives size() and v[i] (an array, a vector of
// Kⁿ); a length that differs from n: lever::shape_mismatch.
template <class V>
    requires(std::copyable<V> && requires(V& v, V const& c, std::size_t i) {
        { c.size() } -> std::convertible_to<std::size_t>;
        v[i] = c[i];
    })
constexpr V permute(permutation const& s, V const& v) {
    if (static_cast<std::size_t>(v.size()) != s.size()) {
        throw shape_mismatch();
    }
    V r = v;
    for (std::size_t i = 0; i < s.size(); ++i) r[s(i)] = v[i];
    return r;
}

} // namespace lever
