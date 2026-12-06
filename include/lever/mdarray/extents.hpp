// The index set of a multidimensional array, E = [0, n₀) × ⋯ × [0, n_{N−1}) (design/decisions.md
// S19), with the names and meaning of std::extents (C++23):
//
//     lever::extents<std::size_t, 3, lever::dynamic_extent> e(4);  // 3 × 4, the second dynamic
//     lever::dims<2> f(3, 4);                                     // all dynamic (C++26, P2389)
//     e.contains(2, 3);                                           // an addition: always checked
//     e.contains(p);  e.contains(p, d);  wrap(p, d, e);  clamp(p, d, e);   // positions (S21)
//
// The rank is always known at compile time; each extent is either static (a template argument) or
// dynamic (stored). Additions to the standard only: `contains`, `wrap` and `clamp` (a position
// brought back into the index set: periodic and replicated boundaries), and `lever::shape_mismatch`,
// the error of an operation between arrays of different shapes.
#pragma once

#include <lever/core/contract.hpp>
#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/position.hpp>

#include <cstddef>
#include <exception>
#include <type_traits>

namespace lever {

// An extent known only at run time (the value of std::dynamic_extent, without <span>).
inline constexpr std::size_t dynamic_extent = static_cast<std::size_t>(-1);

// Raised by an operation between arrays whose dynamic extents differ (`a + b`, `c = a + b`): the
// result is absent (charter §4.4, case 3). Checked always: one comparison per dimension, negligible
// beside the operation. Static extents that differ are refused at compile time instead.
class shape_mismatch : public std::exception {
public:
    char const* what() const noexcept override { return "lever::mdarray: operands of different shapes"; }
};

template <class IndexType, std::size_t... Extents>
class extents;

namespace detail::md {

template <class T>
inline constexpr bool is_extents = false;
template <class I, std::size_t... E>
inline constexpr bool is_extents<lever::extents<I, E...>> = true;

// The slot of each dynamic extent among the dynamic ones.
template <std::size_t N>
struct slot_table {
    std::size_t values[N == 0 ? 1 : N]{};
};

template <std::size_t... Extents>
constexpr slot_table<sizeof...(Extents)> slots() noexcept {
    slot_table<sizeof...(Extents)> t{};
    std::size_t const statics[sizeof...(Extents) + 1] = {Extents..., 0};
    std::size_t k = 0;
    for (std::size_t r = 0; r < sizeof...(Extents); ++r) {
        t.values[r] = k;
        if (statics[r] == static_cast<std::size_t>(-1)) ++k;
    }
    return t;
}

// The dynamic extents; one unused slot when there are none (no array of length 0).
template <class I, std::size_t N>
struct dynamic_values {
    I values[N == 0 ? 1 : N]{};
};

} // namespace detail::md

template <class IndexType, std::size_t... Extents>
class extents {
    static_assert(detail::md::index_integer<IndexType>, "lever::extents: IndexType must be an integer type (not bool, not a character)");
    static_assert(((Extents == dynamic_extent || detail::md::fits<IndexType>(Extents)) && ...),
                  "lever::extents: a static extent is not representable in IndexType");

public:
    using index_type = IndexType;
    using size_type = std::make_unsigned_t<IndexType>;
    using rank_type = std::size_t;

    static constexpr rank_type rank() noexcept { return sizeof...(Extents); }
    static constexpr rank_type rank_dynamic() noexcept { return ((Extents == dynamic_extent ? 1u : 0u) + ... + 0u); }

    // The static extent of dimension r (dynamic_extent if it is dynamic); r < rank().
    static constexpr std::size_t static_extent(rank_type r) {
        LEVER_PRE(r < rank());
        return statics_[r];
    }

    // The extent of dimension r; r < rank().
    constexpr index_type extent(rank_type r) const {
        LEVER_PRE(r < rank());
        return extent_unchecked(r);
    }

    // Every dynamic extent zero.
    constexpr extents() noexcept = default;

    // The dynamic extents alone, or every extent (the static ones equal to their value): each
    // nonnegative and representable in index_type (narrow contract).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) > 0 && (sizeof...(I) == rank_dynamic() || sizeof...(I) == rank()))
    constexpr explicit extents(I... values) {
        index_type given[sizeof...(I)]{};
        rank_type k = 0;
        ((LEVER_PRE(detail::md::fits<index_type>(values)), given[k++] = static_cast<index_type>(values)), ...);
        assign(given, sizeof...(I));
    }

    // From a built-in array of the dynamic extents, or of every extent (std::extents takes a
    // std::array or a std::span; the same rules).
    template <detail::md::index_integer I, std::size_t N>
        requires(N > 0 && (N == rank_dynamic() || N == rank()))
    constexpr explicit(N != rank_dynamic()) extents(I const (&values)[N]) {
        index_type given[N]{};
        for (std::size_t k = 0; k < N; ++k) {
            LEVER_PRE(detail::md::fits<index_type>(values[k]));
            given[k] = static_cast<index_type>(values[k]);
        }
        assign(given, N);
    }

    // From other extents of the same rank whose static extents agree (a static extent taking a
    // dynamic one is explicit: the value must match, narrow contract).
    template <class OtherIndexType, std::size_t... OtherExtents>
        requires(sizeof...(OtherExtents) == sizeof...(Extents) &&
                 ((OtherExtents == dynamic_extent || Extents == dynamic_extent || OtherExtents == Extents) && ...))
    constexpr explicit((((Extents != dynamic_extent) && (OtherExtents == dynamic_extent)) || ...) ||
                       (detail::md::largest<IndexType>() < detail::md::largest<OtherIndexType>()))
        extents(extents<OtherIndexType, OtherExtents...> const& other) {
        index_type given[rank() == 0 ? 1 : rank()]{};
        for (rank_type r = 0; r < rank(); ++r) {
            LEVER_PRE(detail::md::fits<index_type>(other.extent(r)));
            given[r] = static_cast<index_type>(other.extent(r));
        }
        assign(given, rank());
    }

    // Equal extents: the same rank and the same value in every dimension.
    template <class OtherIndexType, std::size_t... OtherExtents>
    friend constexpr bool operator==(extents const& a, extents<OtherIndexType, OtherExtents...> const& b) noexcept {
        if constexpr (sizeof...(OtherExtents) != rank()) {
            return false;
        } else {
            for (rank_type r = 0; r < rank(); ++r) {
                if (static_cast<std::make_unsigned_t<index_type>>(a.extent_unchecked(r)) !=
                    static_cast<std::make_unsigned_t<OtherIndexType>>(b.extent_unchecked(r)))
                    return false;
            }
            return true;
        }
    }

    // i ∈ E: 0 ≤ i_r < n_r in every dimension (always checked, any integer type).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) == sizeof...(Extents))
    constexpr bool contains(I... indices) const noexcept {
        [[maybe_unused]] rank_type r = 0; // unused in rank 0
        bool inside = true;
        ((inside = inside && detail::md::fits<index_type>(indices) && static_cast<index_type>(indices) < extent_unchecked(r++)),
         ...);
        return inside;
    }

    // p ∈ E (always checked).
    template <class J>
    constexpr bool contains(mdposition<sizeof...(Extents), J> const& p) const noexcept {
        for (rank_type r = 0; r < rank(); ++r) {
            if (!detail::md::cmp_less(p.component_unchecked(r), extent_unchecked(r))) return false;
        }
        return true;
    }

    // p + d ∈ E, without forming p + d (which may be negative; always checked).
    template <class J, class D>
    constexpr bool contains(mdposition<sizeof...(Extents), J> const& p, mddisplacement<sizeof...(Extents), D> const& d) const noexcept {
        for (rank_type r = 0; r < rank(); ++r) {
            J const q = p.component_unchecked(r);
            D const s = d.component_unchecked(r);
            index_type const n = extent_unchecked(r);
            if (s < 0) {
                auto const m = detail::md::magnitude(s);
                if (detail::md::cmp_less(q, m)) return false;
                if (!detail::md::cmp_less(static_cast<std::make_unsigned_t<J>>(q) - m, n)) return false;
            } else {
                if (!detail::md::cmp_less(q, n)) return false;
                // q + s < n ⇔ s < n − q (n − q > 0 since q < n).
                if (!detail::md::cmp_less(s, static_cast<std::make_unsigned_t<index_type>>(n) -
                                                 static_cast<std::make_unsigned_t<index_type>>(q)))
                    return false;
            }
        }
        return true;
    }

    // The number of positions, n₀ ⋯ n_{N−1} (1 in rank 0).
    constexpr size_type size() const noexcept {
        size_type n = 1;
        for (rank_type r = 0; r < rank(); ++r) n = static_cast<size_type>(n * static_cast<size_type>(extent_unchecked(r)));
        return n;
    }

    // Internal: the extent of dimension r < rank(), unchecked (the loops of the domain).
    constexpr index_type extent_unchecked(rank_type r) const noexcept {
        if (statics_[r] == dynamic_extent) return dynamic_.values[slots_.values[r]];
        return static_cast<index_type>(statics_[r]);
    }

private:
    static constexpr std::size_t statics_[rank() == 0 ? 1 : rank()] = {Extents...};
    static constexpr auto slots_ = detail::md::slots<Extents...>();

    // n == rank_dynamic(): the dynamic extents; otherwise every extent, the static ones checked.
    constexpr void assign(index_type const* given, std::size_t n) {
        if (n == rank_dynamic()) {
            for (std::size_t k = 0; k < n; ++k) dynamic_.values[k] = given[k];
            return;
        }
        for (rank_type r = 0; r < rank(); ++r) {
            if (statics_[r] == dynamic_extent) {
                dynamic_.values[slots_.values[r]] = given[r];
            } else {
                LEVER_PRE(static_cast<std::size_t>(given[r]) == statics_[r]);
            }
        }
    }

    detail::md::dynamic_values<index_type, rank_dynamic()> dynamic_{};
};

namespace detail::md {

template <class I, std::size_t R, std::size_t... E>
struct dextents_of {
    using type = typename dextents_of<I, R - 1, E..., dynamic_extent>::type;
};
template <class I, std::size_t... E>
struct dextents_of<I, 0, E...> {
    using type = lever::extents<I, E...>;
};

} // namespace detail::md

// Every extent dynamic.
template <class IndexType, std::size_t Rank>
using dextents = typename detail::md::dextents_of<IndexType, Rank>::type;

// C++26 (P2389): every extent dynamic, std::size_t by default.
template <std::size_t Rank, class IndexType = std::size_t>
using dims = dextents<IndexType, Rank>;

template <detail::md::index_integer... I>
explicit extents(I...) -> extents<std::size_t, ((void)sizeof(I), dynamic_extent)...>;

// --- Positions brought back into an index set (S21) -----------------------------------------------

// The periodic boundary: p + d modulo the extents, componentwise (the torus); narrow contract:
// every extent nonzero. The name of NumPy's boundary mode.
template <class J, class D, class IndexType, std::size_t... Extents>
constexpr mdposition<sizeof...(Extents), J> wrap(mdposition<sizeof...(Extents), J> const& p,
                                                 mddisplacement<sizeof...(Extents), D> const& d,
                                                 extents<IndexType, Extents...> const& e) {
    constexpr std::size_t rank = sizeof...(Extents);
    J values[rank == 0 ? 1 : rank]{};
    for (std::size_t r = 0; r < rank; ++r) {
        LEVER_PRE(e.extent_unchecked(r) > 0);
        // (p + d) mod n without overflow: (p mod n) + (d mod n), in [0, 2n).
        using U = std::common_type_t<std::make_unsigned_t<J>, std::make_unsigned_t<IndexType>, std::make_unsigned_t<D>>;
        U const n = static_cast<U>(e.extent_unchecked(r));
        U const a = static_cast<U>(static_cast<U>(p.component_unchecked(r)) % n);
        D const s = d.component_unchecked(r);
        U const m = static_cast<U>(static_cast<U>(detail::md::magnitude(s)) % n);
        U const b = s >= 0 ? m : static_cast<U>((n - m) % n);
        values[r] = static_cast<J>(a >= n - b ? a - (n - b) : a + b);
    }
    if constexpr (rank == 0) {
        return p;
    } else {
        return mdposition<rank, J>(values);
    }
}

template <class J, class IndexType, std::size_t... Extents>
constexpr mdposition<sizeof...(Extents), J> wrap(mdposition<sizeof...(Extents), J> const& p,
                                                 extents<IndexType, Extents...> const& e) {
    return wrap(p, mddisplacement<sizeof...(Extents)>(), e);
}

// The replicated boundary: p + d brought to the nearest position of the index set, each component
// bounded to [0, n − 1]; narrow contract: every extent nonzero.
template <class J, class D, class IndexType, std::size_t... Extents>
constexpr mdposition<sizeof...(Extents), J> clamp(mdposition<sizeof...(Extents), J> const& p,
                                                  mddisplacement<sizeof...(Extents), D> const& d,
                                                  extents<IndexType, Extents...> const& e) {
    constexpr std::size_t rank = sizeof...(Extents);
    J values[rank == 0 ? 1 : rank]{};
    for (std::size_t r = 0; r < rank; ++r) {
        LEVER_PRE(e.extent_unchecked(r) > 0);
        using U = std::common_type_t<std::make_unsigned_t<J>, std::make_unsigned_t<IndexType>, std::make_unsigned_t<D>>;
        U const last = static_cast<U>(e.extent_unchecked(r) - 1);
        U const q = static_cast<U>(p.component_unchecked(r));
        D const s = d.component_unchecked(r);
        U const m = static_cast<U>(detail::md::magnitude(s));
        U v;
        if (s < 0) {
            v = q <= m ? U(0) : static_cast<U>(q - m);
        } else {
            v = q >= last || m >= last - q ? last : static_cast<U>(q + m);
        }
        values[r] = static_cast<J>(v < last ? v : last);
    }
    if constexpr (rank == 0) {
        return p;
    } else {
        return mdposition<rank, J>(values);
    }
}

template <class J, class IndexType, std::size_t... Extents>
constexpr mdposition<sizeof...(Extents), J> clamp(mdposition<sizeof...(Extents), J> const& p,
                                                  extents<IndexType, Extents...> const& e) {
    return clamp(p, mddisplacement<sizeof...(Extents)>(), e);
}

} // namespace lever
