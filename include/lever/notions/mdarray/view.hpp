// A view of a multidimensional array: a pointer and a layout mapping, owning nothing
// (design/decisions.md S19). The meaning of std::mdspan with its default accessor, under a name
// that says what it is (charter §4.2: every returned object is regular or named "view"): copying a
// view copies the reference, not the elements, and a view has no equality.
//
//     double buffer[6] = {1, 2, 3, 4, 5, 6};
//     lever::mdarray_view<double, lever::extents<std::size_t, 2, 3>> v(buffer);
//     v[1, 2] = 7;                                                    // buffer[5]
//     lever::mdarray_view<double, lever::dims<2>, lever::layout_left> t(buffer, 3, 2);  // its transpose
//     auto const a = lever::as_mdarray(m);    // a lever::matrix (or any type of the protocol), as a view
//
// Element access has a narrow contract (the position lies in the index set) and returns a
// reference even from a const view (the constness of a view is that of the reference).
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/shape.hpp>
#include <lever/notions/mdarray/detail/base.hpp>
#include <lever/notions/mdarray/detail/indexed_fwd.hpp>
#include <lever/notions/mdarray/extents.hpp>
#include <lever/notions/mdarray/layout.hpp>

#include <cstddef>
#include <type_traits>

namespace lever {

template <class ElementType, class Extents, class LayoutPolicy = layout_right>
class mdarray_view : public detail::mdops::operand {
    static_assert(detail::md::is_extents<Extents>, "lever::mdarray_view: Extents must be a lever::extents");
    static_assert(!std::is_reference_v<ElementType> && !std::is_array_v<ElementType> && !std::is_function_v<ElementType>,
                  "lever::mdarray_view: ElementType must be an object type");

public:
    using extents_type = Extents;
    using layout_type = LayoutPolicy;
    using mapping_type = typename layout_type::template mapping<extents_type>;
    using element_type = ElementType;
    using value_type = std::remove_cv_t<element_type>;
    using index_type = typename extents_type::index_type;
    using size_type = typename extents_type::size_type;
    using rank_type = typename extents_type::rank_type;
    using data_handle_type = element_type*;
    using reference = element_type&;

    static constexpr rank_type rank() noexcept { return extents_type::rank(); }
    static constexpr rank_type rank_dynamic() noexcept { return extents_type::rank_dynamic(); }
    static constexpr std::size_t static_extent(rank_type r) { return extents_type::static_extent(r); }
    constexpr index_type extent(rank_type r) const { return extents().extent(r); }

    // A null view of empty dynamic extents (as std::mdspan, only when an extent is dynamic).
    constexpr mdarray_view() noexcept
        requires(rank_dynamic() > 0)
    = default;

    // The places p[m(i)] of the positions i (p must hold m.required_span_size() elements).
    constexpr mdarray_view(data_handle_type p, mapping_type const& m) : pointer_(p), mapping_(m) {}

    constexpr mdarray_view(data_handle_type p, extents_type const& e)
        requires std::is_constructible_v<mapping_type, extents_type const&>
        : pointer_(p), mapping_(e) {}

    // The dynamic extents, or every extent.
    template <detail::md::index_integer... I>
        requires((sizeof...(I) == rank_dynamic() || sizeof...(I) == rank()) &&
                 std::is_constructible_v<mapping_type, extents_type const&>)
    constexpr explicit mdarray_view(data_handle_type p, I... n) : pointer_(p), mapping_(extents_type(n...)) {}

    // From a view of compatible elements (T to T const) and compatible extents.
    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
        requires(std::is_convertible_v<OtherElementType (*)[], element_type (*)[]> &&
                 std::is_constructible_v<mapping_type,
                                         typename OtherLayoutPolicy::template mapping<OtherExtents> const&>)
    constexpr explicit(!std::is_convertible_v<typename OtherLayoutPolicy::template mapping<OtherExtents> const&, mapping_type>)
        mdarray_view(mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy> const& other)
        : pointer_(other.data_handle()), mapping_(other.mapping()) {}

    // The element at position i (narrow contract: i lies in the index set).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) == rank())
    constexpr reference operator[](I... i) const {
        return pointer_[mapping_(i...)];
    }

    // The index notation (<lever/notions/mdarray/indexed.hpp>): v[i, j], v[i, 0] with axes and integers,
    // an expression of the statement where it is written (narrow contract: every integer lies in
    // its dimension).
    template <class... S>
        requires(sizeof...(S) == rank() && detail::md::with_axes<S...>)
    constexpr auto operator[](S const&... slots) const {
        return detail::md::make_borrowed_leaf(*this, slots...);
    }

    // The element at position p (narrow contract: p lies in the index set).
    template <class J>
    constexpr reference operator[](mdposition<rank(), J> const& p) const {
        return pointer_[mapping_.offset(detail::md::make_position(extents(), p))];
    }

    // i, or p, lies in the index set (always checked).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) == rank())
    constexpr bool contains(I... i) const noexcept {
        return extents().contains(i...);
    }
    template <class J>
    constexpr bool contains(mdposition<rank(), J> const& p) const noexcept {
        return extents().contains(p);
    }

    // Internal: the element at a position known to lie in the index set.
    constexpr reference at_position(detail::md::position<extents_type> const& p) const noexcept {
        return pointer_[mapping_.offset(p)];
    }

    constexpr data_handle_type data_handle() const noexcept { return pointer_; }
    constexpr mapping_type const& mapping() const noexcept { return mapping_; }
    constexpr extents_type const& extents() const noexcept { return mapping_.extents(); }
    constexpr size_type size() const noexcept { return extents().size(); }
    [[nodiscard]] constexpr bool empty() const noexcept { return size() == 0; }

    static constexpr bool is_always_unique() { return mapping_type::is_always_unique(); }
    static constexpr bool is_always_exhaustive() { return mapping_type::is_always_exhaustive(); }
    static constexpr bool is_always_strided() { return mapping_type::is_always_strided(); }
    constexpr bool is_unique() const { return mapping_.is_unique(); }
    constexpr bool is_exhaustive() const { return mapping_.is_exhaustive(); }
    constexpr bool is_strided() const { return mapping_.is_strided(); }
    constexpr index_type stride(rank_type r) const { return mapping_.stride(r); }

private:
    data_handle_type pointer_ = nullptr;
    mapping_type mapping_{};
};

template <class ElementType, detail::md::index_integer... I>
    requires(sizeof...(I) > 0)
explicit mdarray_view(ElementType*, I...) -> mdarray_view<ElementType, dims<sizeof...(I)>>;

template <class ElementType, class IndexType, std::size_t... Extents>
mdarray_view(ElementType*, extents<IndexType, Extents...> const&)
    -> mdarray_view<ElementType, extents<IndexType, Extents...>>;

template <class ElementType, class Mapping>
mdarray_view(ElementType*, Mapping const&)
    -> mdarray_view<ElementType, typename Mapping::extents_type, typename Mapping::layout_type>;

namespace detail::md {

template <std::size_t... r>
struct ranks {};
template <std::size_t n, std::size_t... r>
struct make_ranks : make_ranks<n - 1, n - 1, r...> {};
template <std::size_t... r>
struct make_ranks<0, r...> {
    using type = ranks<r...>;
};

template <class X, std::size_t... r>
constexpr auto protocol_view(X& x, ranks<r...>) {
    using R = std::remove_cvref_t<X>;
    using E = extents<std::size_t, R::static_extent(r)...>;
    std::size_t const sizes[] = {static_cast<std::size_t>(x.extent(r))...};
    return mdarray_view<std::remove_pointer_t<decltype(x.data())>, E, layout_right>(x.data(), E(sizes));
}

} // namespace detail::md

// A family stored row by row, seen as an array without copy (design/decisions.md S51): any type that
// declares the protocol lever::contiguous_row_major (<lever/notions/core/shape.hpp>) — lever::matrix among
// them, without this header knowing it. The extents keep their static values; the view writes into
// the family when it is not const. A temporary is refused: its elements die with it.
template <contiguous_row_major X>
constexpr auto as_mdarray(X& x) {
    return detail::md::protocol_view(x, typename detail::md::make_ranks<std::remove_cvref_t<X>::rank()>::type{});
}
template <contiguous_row_major X, class a_temporary_takes_its_elements_with_it_view_a_named_object = void>
    requires(!std::is_lvalue_reference_v<X>)
void as_mdarray(X&&) = delete;

namespace detail::md {

template <class T>
inline constexpr bool is_view = false;
template <class T, class E, class L>
inline constexpr bool is_view<lever::mdarray_view<T, E, L>> = true;

} // namespace detail::md

} // namespace lever
