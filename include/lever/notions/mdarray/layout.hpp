// Layouts: how the positions of an index set map to places in memory (design/decisions.md S19),
// with the names and meaning of <mdspan> (C++23):
//
//     layout_right   row-major: the last index is contiguous (the default, as in C and std::mdspan);
//     layout_left    column-major: the first index is contiguous (Fortran, BLAS);
//     layout_stride  any strides s_r > 0: place = Σ i_r · s_r (a transposed or strided view).
//
// A mapping m of extents E: m(i…) is the place of position i (narrow contract: i ∈ E),
// m.required_span_size() the number of places a buffer must have, m.stride(r) the step of
// dimension r. Mappings of layout_right and layout_left are unique and exhaustive (every place of
// [0, size) is the place of exactly one position); layout_stride's are unique by precondition.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/mdarray/detail/base.hpp>
#include <lever/notions/mdarray/extents.hpp>

#include <cstddef>
#include <type_traits>

namespace lever {

struct layout_right {
    template <class Extents>
    class mapping;
};

struct layout_left {
    template <class Extents>
    class mapping;
};

struct layout_stride {
    template <class Extents>
    class mapping;
};

namespace detail::md {

// n₀ ⋯ n_{N−1} representable in the index type (the precondition of every mapping).
template <class Extents>
constexpr bool size_representable(Extents const& e) noexcept {
    using U = std::make_unsigned_t<typename Extents::index_type>;
    U const limit = largest<typename Extents::index_type>();
    U n = 1;
    for (std::size_t r = 0; r < Extents::rank(); ++r) {
        U const k = static_cast<U>(e.extent_unchecked(r));
        if (k == 0) return true;
        if (n > limit / k) return false;
        n = static_cast<U>(n * k);
    }
    return true;
}

// The indices of a position, copied into an array (one unused slot in rank 0).
template <class Extents>
struct position {
    typename Extents::index_type values[Extents::rank() == 0 ? 1 : Extents::rank()]{};
};

template <class Extents, index_integer... I>
constexpr position<Extents> make_position(I... i) noexcept {
    position<Extents> p{};
    [[maybe_unused]] std::size_t r = 0; // unused in rank 0
    ((p.values[r++] = static_cast<typename Extents::index_type>(i)), ...);
    return p;
}

// The indices of a lever::mdposition (narrow contract: it lies in the index set).
template <class Extents, class J>
constexpr position<Extents> make_position(Extents const& e, mdposition<Extents::rank(), J> const& p) {
    LEVER_PRE(e.contains(p));
    position<Extents> q{};
    for (std::size_t r = 0; r < Extents::rank(); ++r) q.values[r] = static_cast<typename Extents::index_type>(p.component_unchecked(r));
    return q;
}

} // namespace detail::md

template <class Extents>
class layout_right::mapping {
    static_assert(detail::md::is_extents<Extents>, "lever::layout_right::mapping: Extents must be a lever::extents");

public:
    using extents_type = Extents;
    using index_type = typename extents_type::index_type;
    using size_type = typename extents_type::size_type;
    using rank_type = typename extents_type::rank_type;
    using layout_type = layout_right;

    constexpr mapping() noexcept = default;

    // The product of the extents must be representable in index_type (narrow contract).
    constexpr mapping(extents_type const& e) : extents_(e) { LEVER_PRE(detail::md::size_representable(e)); }

    template <class OtherExtents>
        requires std::is_constructible_v<extents_type, OtherExtents>
    constexpr explicit(!std::is_convertible_v<OtherExtents, extents_type>) mapping(mapping<OtherExtents> const& other)
        : mapping(extents_type(other.extents())) {}

    constexpr extents_type const& extents() const noexcept { return extents_; }

    constexpr index_type required_span_size() const noexcept { return static_cast<index_type>(extents_.size()); }

    // The place of position i (narrow contract: i ∈ E).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) == extents_type::rank())
    constexpr index_type operator()(I... i) const {
        LEVER_PRE(extents_.contains(i...));
        return offset(detail::md::make_position<extents_type>(i...));
    }

    // Internal: the place of a position known to lie in E.
    constexpr index_type offset(detail::md::position<extents_type> const& p) const noexcept {
        index_type place = 0;
        for (rank_type r = 0; r < extents_type::rank(); ++r)
            place = static_cast<index_type>(place * extents_.extent_unchecked(r) + p.values[r]);
        return place;
    }

    static constexpr bool is_always_unique() noexcept { return true; }
    static constexpr bool is_always_exhaustive() noexcept { return true; }
    static constexpr bool is_always_strided() noexcept { return true; }
    static constexpr bool is_unique() noexcept { return true; }
    static constexpr bool is_exhaustive() noexcept { return true; }
    static constexpr bool is_strided() noexcept { return true; }

    // n_{r+1} ⋯ n_{N−1}; r < rank().
    constexpr index_type stride(rank_type r) const {
        LEVER_PRE(r < extents_type::rank());
        index_type s = 1;
        for (rank_type k = r + 1; k < extents_type::rank(); ++k) s = static_cast<index_type>(s * extents_.extent_unchecked(k));
        return s;
    }

    template <class OtherExtents>
    friend constexpr bool operator==(mapping const& a, mapping<OtherExtents> const& b) noexcept {
        return a.extents() == b.extents();
    }

private:
    extents_type extents_{};
};

template <class Extents>
class layout_left::mapping {
    static_assert(detail::md::is_extents<Extents>, "lever::layout_left::mapping: Extents must be a lever::extents");

public:
    using extents_type = Extents;
    using index_type = typename extents_type::index_type;
    using size_type = typename extents_type::size_type;
    using rank_type = typename extents_type::rank_type;
    using layout_type = layout_left;

    constexpr mapping() noexcept = default;

    constexpr mapping(extents_type const& e) : extents_(e) { LEVER_PRE(detail::md::size_representable(e)); }

    template <class OtherExtents>
        requires std::is_constructible_v<extents_type, OtherExtents>
    constexpr explicit(!std::is_convertible_v<OtherExtents, extents_type>) mapping(mapping<OtherExtents> const& other)
        : mapping(extents_type(other.extents())) {}

    constexpr extents_type const& extents() const noexcept { return extents_; }

    constexpr index_type required_span_size() const noexcept { return static_cast<index_type>(extents_.size()); }

    template <detail::md::index_integer... I>
        requires(sizeof...(I) == extents_type::rank())
    constexpr index_type operator()(I... i) const {
        LEVER_PRE(extents_.contains(i...));
        return offset(detail::md::make_position<extents_type>(i...));
    }

    constexpr index_type offset(detail::md::position<extents_type> const& p) const noexcept {
        index_type place = 0;
        for (rank_type r = extents_type::rank(); r-- > 0;)
            place = static_cast<index_type>(place * extents_.extent_unchecked(r) + p.values[r]);
        return place;
    }

    static constexpr bool is_always_unique() noexcept { return true; }
    static constexpr bool is_always_exhaustive() noexcept { return true; }
    static constexpr bool is_always_strided() noexcept { return true; }
    static constexpr bool is_unique() noexcept { return true; }
    static constexpr bool is_exhaustive() noexcept { return true; }
    static constexpr bool is_strided() noexcept { return true; }

    // n₀ ⋯ n_{r−1}; r < rank().
    constexpr index_type stride(rank_type r) const {
        LEVER_PRE(r < extents_type::rank());
        index_type s = 1;
        for (rank_type k = 0; k < r; ++k) s = static_cast<index_type>(s * extents_.extent_unchecked(k));
        return s;
    }

    template <class OtherExtents>
    friend constexpr bool operator==(mapping const& a, mapping<OtherExtents> const& b) noexcept {
        return a.extents() == b.extents();
    }

private:
    extents_type extents_{};
};

template <class Extents>
class layout_stride::mapping {
    static_assert(detail::md::is_extents<Extents>, "lever::layout_stride::mapping: Extents must be a lever::extents");

public:
    using extents_type = Extents;
    using index_type = typename extents_type::index_type;
    using size_type = typename extents_type::size_type;
    using rank_type = typename extents_type::rank_type;
    using layout_type = layout_stride;

    // The strides of layout_right.
    constexpr mapping() noexcept : mapping(layout_right::mapping<extents_type>()) {}

    // Extents and one stride per dimension, each > 0; the mapping must be unique (no two positions
    // at one place) and its span representable: narrow contract, as std::layout_stride.
    template <detail::md::index_integer I, std::size_t N>
        requires(N == extents_type::rank() && N > 0)
    constexpr mapping(extents_type const& e, I const (&strides)[N]) : extents_(e) {
        for (rank_type r = 0; r < N; ++r) {
            LEVER_PRE(strides[r] > 0 && detail::md::fits<index_type>(strides[r]));
            strides_[r] = static_cast<index_type>(strides[r]);
        }
    }

    // The mapping of another layout, with its strides (layout_right, layout_left).
    template <class OtherMapping>
        requires(OtherMapping::is_always_strided() && OtherMapping::is_always_unique() &&
                 std::is_constructible_v<extents_type, typename OtherMapping::extents_type>)
    constexpr explicit mapping(OtherMapping const& other) : extents_(other.extents()) {
        for (rank_type r = 0; r < extents_type::rank(); ++r) strides_[r] = static_cast<index_type>(other.stride(r));
    }

    constexpr extents_type const& extents() const noexcept { return extents_; }

    // 1 + Σ (n_r − 1) s_r, or 0 when the index set is empty.
    constexpr index_type required_span_size() const noexcept {
        if (extents_.size() == 0) return 0;
        index_type span = 1;
        for (rank_type r = 0; r < extents_type::rank(); ++r)
            span = static_cast<index_type>(span + (extents_.extent_unchecked(r) - 1) * strides_[r]);
        return span;
    }

    template <detail::md::index_integer... I>
        requires(sizeof...(I) == extents_type::rank())
    constexpr index_type operator()(I... i) const {
        LEVER_PRE(extents_.contains(i...));
        return offset(detail::md::make_position<extents_type>(i...));
    }

    constexpr index_type offset(detail::md::position<extents_type> const& p) const noexcept {
        index_type place = 0;
        for (rank_type r = 0; r < extents_type::rank(); ++r) place = static_cast<index_type>(place + p.values[r] * strides_[r]);
        return place;
    }

    static constexpr bool is_always_unique() noexcept { return true; }
    static constexpr bool is_always_exhaustive() noexcept { return false; }
    static constexpr bool is_always_strided() noexcept { return true; }
    static constexpr bool is_unique() noexcept { return true; }
    // Every place of the span is reached: for a unique mapping, the span is the number of positions
    // (the definition of [mdspan.layout.reqmts]; the old repository's choice, design/decisions.md S19).
    constexpr bool is_exhaustive() const noexcept {
        return static_cast<size_type>(required_span_size()) == extents_.size() || extents_.size() == 0;
    }
    static constexpr bool is_strided() noexcept { return true; }

    constexpr index_type stride(rank_type r) const {
        LEVER_PRE(r < extents_type::rank());
        return strides_[r];
    }

    template <class OtherExtents>
    friend constexpr bool operator==(mapping const& a, mapping<OtherExtents> const& b) noexcept {
        if (!(a.extents() == b.extents())) return false;
        for (rank_type r = 0; r < extents_type::rank(); ++r) {
            if (static_cast<std::size_t>(a.strides_[r]) != static_cast<std::size_t>(b.stride(r))) return false;
        }
        return true;
    }

private:
    extents_type extents_{};
    index_type strides_[extents_type::rank() == 0 ? 1 : extents_type::rank()]{};
};

} // namespace lever
