// The multidimensional array, owning its elements (design/decisions.md S19): the meaning of the
// proposed std::mdarray (P1684), a regular type (deep copy, assignment, equality).
//
//     lever::mdarray<double, lever::dims<2>> a(3, 4);                       // 3 × 4, zeros
//     lever::mdarray<double, lever::extents<std::size_t, 3, 3>> g;          // 3 × 3, no allocation
//     lever::mdarray<double, lever::dims<2>> m{{1, 2, 3}, {4, 5, 6}};       // literal (rank ≥ 2)
//     m[1, 2] = 7;  lever::mdarray c = 2 * a + 1;  bool same = a == c;
//
// Storage: a built-in array when every extent is static (no allocation, entirely constexpr: 3 × 3
// tensors), the heap otherwise; layout_right (row-major, the default) or layout_left. Element
// access has a narrow contract (the position lies in the index set). The elementwise operations
// are in <lever/mdarray/expression.hpp>, the reductions in <lever/mdarray/reduce.hpp>.
//
// Assigning a whole-array expression gives the array the value of the expression, as constructing
// from it would (`c = a + b` is `c = mdarray(a + b)`): computed in place, in one loop, when the
// shapes are equal and no operand reads the elements of c at other positions; otherwise computed
// into new storage (charter §2.1: aliasing between result and operands is detected, never only
// documented).
#pragma once

#include <lever/core/contract.hpp>
#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/extents.hpp>
#include <lever/mdarray/layout.hpp>
#include <lever/mdarray/view.hpp>

#include <cstddef>
#include <initializer_list>
#include <limits>
#include <type_traits>

namespace lever {

namespace detail::md {

// The product of the static extents.
template <class Extents>
constexpr std::size_t static_size() noexcept {
    std::size_t n = 1;
    for (std::size_t r = 0; r < Extents::rank(); ++r) n *= Extents::static_extent(r);
    return n;
}

// Elements in a built-in array (every extent static).
template <class T, std::size_t N>
struct fixed_storage {
    T values[N == 0 ? 1 : N]{};

    constexpr fixed_storage() = default;
    constexpr explicit fixed_storage(std::size_t) {}
    constexpr fixed_storage(std::size_t, T const& v) {
        for (std::size_t k = 0; k < N; ++k) values[k] = v;
    }
    constexpr T* data() noexcept { return values; }
    constexpr T const* data() const noexcept { return values; }
    static constexpr std::size_t size() noexcept { return N; }
};

// Elements on the heap, value-initialized; a deep copy.
template <class T>
class heap_storage {
public:
    constexpr heap_storage() noexcept = default;
    constexpr explicit heap_storage(std::size_t n) : data_(n == 0 ? nullptr : new T[n]()), size_(n) {}
    constexpr heap_storage(std::size_t n, T const& v) : heap_storage(n) {
        for (std::size_t k = 0; k < n; ++k) data_[k] = v;
    }
    constexpr heap_storage(heap_storage const& other) : heap_storage(other.size_) {
        for (std::size_t k = 0; k < size_; ++k) data_[k] = other.data_[k];
    }
    constexpr heap_storage(heap_storage&& other) noexcept : data_(other.data_), size_(other.size_) {
        other.data_ = nullptr;
        other.size_ = 0;
    }
    constexpr heap_storage& operator=(heap_storage const& other) {
        if (this != &other) {
            if (size_ == other.size_) {
                for (std::size_t k = 0; k < size_; ++k) data_[k] = other.data_[k];
            } else {
                heap_storage copy(other);
                swap(copy);
            }
        }
        return *this;
    }
    constexpr heap_storage& operator=(heap_storage&& other) noexcept {
        heap_storage moved(md::move(other));
        swap(moved);
        return *this;
    }
    constexpr ~heap_storage() { delete[] data_; }

    constexpr void swap(heap_storage& other) noexcept {
        T* const d = data_;
        data_ = other.data_;
        other.data_ = d;
        std::size_t const n = size_;
        size_ = other.size_;
        other.size_ = n;
    }
    constexpr T* data() noexcept { return data_; }
    constexpr T const* data() const noexcept { return data_; }
    constexpr std::size_t size() const noexcept { return size_; }

private:
    T* data_ = nullptr;
    std::size_t size_ = 0;
};

// std::initializer_list nested R times (the literal of rank R); nothing for rank < 2.
template <class T, std::size_t R>
struct nested_list {
    using type = std::initializer_list<typename nested_list<T, R - 1>::type>;
};
template <class T>
struct nested_list<T, 1> {
    using type = std::initializer_list<T>;
};
struct no_literal {
    no_literal() = delete;
};
template <class T>
struct nested_list<T, 0> {
    using type = no_literal;
};

// A value is written into an element only when the conversion is exact for every value of its type
// (design/decisions.md S26, F2). Between machine numbers: an integer into an integer whose range
// holds its own, an integer into a floating-point type whose significand holds it (an int into a
// double, not an int64), a floating-point type into one that holds all its values (float into
// double); a truth value only into a truth value. Other types: an implicit conversion that braces
// accept (the library's implicit conversions are exact: ℤ ⊂ ℚ ⊂ ℝ); an explicit one is a cast
// (lever::cast<T>, <lever/mdarray/cast.hpp>). So `A[i, i] = 1` writes 1.0 into doubles, while an
// expression of doubles is never silently truncated into integers, nor of int64 rounded into doubles.
template <class From, class To>
constexpr bool exact_between_machine_numbers() noexcept {
    if constexpr (std::is_same_v<From, bool> || std::is_same_v<To, bool>) {
        return std::is_same_v<From, To>;
    } else if constexpr (std::is_integral_v<From> && std::is_integral_v<To>) {
        return (std::is_signed_v<From> == std::is_signed_v<To> || !std::is_signed_v<From>) &&
               std::numeric_limits<From>::digits <= std::numeric_limits<To>::digits;
    } else if constexpr (std::is_integral_v<From> && std::is_floating_point_v<To>) {
        return std::numeric_limits<From>::digits <= std::numeric_limits<To>::digits;
    } else if constexpr (std::is_floating_point_v<From> && std::is_floating_point_v<To>) {
        return std::numeric_limits<From>::digits <= std::numeric_limits<To>::digits &&
               std::numeric_limits<From>::max_exponent <= std::numeric_limits<To>::max_exponent &&
               std::numeric_limits<From>::min_exponent >= std::numeric_limits<To>::min_exponent;
    } else {
        return false; // a floating-point value into an integer
    }
}

template <class From, class To>
inline constexpr bool machine_pair = std::is_arithmetic_v<std::remove_cvref_t<From>> && std::is_arithmetic_v<To>;

template <class From, class To>
concept converts_exactly =
    (machine_pair<From, To> && exact_between_machine_numbers<std::remove_cvref_t<From>, To>()) ||
    (!machine_pair<From, To> && std::is_convertible_v<From, To> &&
     requires(From&& from) { To{static_cast<From&&>(from)}; });

// Every position of an index set in row-major order, f(position).
template <class Extents, class F>
constexpr void for_each_position(Extents const& e, F&& f) {
    constexpr std::size_t R = Extents::rank();
    position<Extents> p{};
    if constexpr (R == 0) {
        f(static_cast<position<Extents> const&>(p));
    } else {
        for (std::size_t r = 0; r < R; ++r) {
            if (e.extent_unchecked(r) == 0) return;
        }
        while (true) {
            f(static_cast<position<Extents> const&>(p));
            std::size_t r = R;
            while (true) {
                --r;
                if (++p.values[r] < e.extent_unchecked(r)) break;
                p.values[r] = 0;
                if (r == 0) return;
            }
        }
    }
}

} // namespace detail::md

template <class ElementType, class Extents, class LayoutPolicy = layout_right>
class mdarray : public detail::mdops::operand {
    static_assert(detail::md::is_extents<Extents>, "lever::mdarray: Extents must be a lever::extents");
    static_assert(std::is_same_v<LayoutPolicy, layout_right> || std::is_same_v<LayoutPolicy, layout_left>,
                  "lever::mdarray: the layout must be layout_right or layout_left (an owning array is exhaustive)");
    static_assert(std::is_object_v<ElementType> && !std::is_const_v<ElementType> && !std::is_volatile_v<ElementType> &&
                      !std::is_array_v<ElementType>,
                  "lever::mdarray: ElementType must be a cv-unqualified object type, not an array");

    static constexpr bool fixed = Extents::rank_dynamic() == 0;
    using storage_type = std::conditional_t<fixed, detail::md::fixed_storage<ElementType, detail::md::static_size<Extents>()>,
                                            detail::md::heap_storage<ElementType>>;

public:
    using extents_type = Extents;
    using layout_type = LayoutPolicy;
    using mapping_type = typename layout_type::template mapping<extents_type>;
    using element_type = ElementType;
    using value_type = ElementType;
    using index_type = typename extents_type::index_type;
    using size_type = typename extents_type::size_type;
    using rank_type = typename extents_type::rank_type;
    using view_type = mdarray_view<element_type, extents_type, layout_type>;
    using const_view_type = mdarray_view<element_type const, extents_type, layout_type>;
    using pointer = element_type*;
    using const_pointer = element_type const*;
    using reference = element_type&;
    using const_reference = element_type const&;

    static constexpr rank_type rank() noexcept { return extents_type::rank(); }
    static constexpr rank_type rank_dynamic() noexcept { return extents_type::rank_dynamic(); }
    static constexpr std::size_t static_extent(rank_type r) { return extents_type::static_extent(r); }
    constexpr index_type extent(rank_type r) const { return extents().extent(r); }

    // --- Construction: elements value-initialized (zeros) -----------------------------------------

    // Static extents: every element T(); dynamic extents: the empty array (each dynamic extent 0).
    constexpr mdarray() = default;

    constexpr explicit mdarray(extents_type const& e) : mapping_(e), storage_(size_of(mapping_)) {}

    // The dynamic extents, or every extent: mdarray<double, dims<2>> a(3, 4).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) > 0 && (sizeof...(I) == rank_dynamic() || sizeof...(I) == rank()))
    constexpr explicit mdarray(I... n) : mdarray(extents_type(n...)) {}

    // Every element equal to v.
    constexpr mdarray(extents_type const& e, value_type const& v) : mapping_(e), storage_(size_of(mapping_), v) {}

    // A nested literal, rank ≥ 2: {{1, 2, 3}, {4, 5, 6}}. Dynamic extents are read from it, static
    // ones must match it, and it must be rectangular (narrow contract). Not in rank 1, where {3}
    // would read as one element 3 or as the extent 3 (the trap of std::vector{3}).
    constexpr mdarray(typename detail::md::nested_list<value_type, rank()>::type values)
        requires(rank() >= 2)
        : mdarray(literal_extents(values)) {
        detail::md::position<extents_type> p{};
        fill_literal<0>(values, p);
    }

    // A copy of the elements of a view (explicit: it allocates and copies).
    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
        requires(std::is_constructible_v<extents_type, OtherExtents> &&
                 detail::md::converts_exactly<OtherElementType const&, value_type>)
    constexpr explicit mdarray(mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy> const& other)
        : mdarray(extents_type(other.extents())) {
        copy_from(other);
    }

    // From an array of other elements, extents or layout (explicit, as the conversion of views).
    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
        requires(!std::is_same_v<mdarray, lever::mdarray<OtherElementType, OtherExtents, OtherLayoutPolicy>> &&
                 std::is_constructible_v<extents_type, OtherExtents> &&
                 detail::md::converts_exactly<OtherElementType const&, value_type>)
    constexpr explicit mdarray(lever::mdarray<OtherElementType, OtherExtents, OtherLayoutPolicy> const& other)
        : mdarray(extents_type(other.extents())) {
        copy_from(other.view());
    }

    // From a whole-array expression: lever::mdarray c = a * b + 1; computed in one loop.
    template <detail::md::expression E>
        requires(!std::is_lvalue_reference_v<E> &&
                 std::is_constructible_v<extents_type, typename std::remove_cvref_t<E>::extents_type> &&
                 detail::md::converts_exactly<typename std::remove_cvref_t<E>::value_type, value_type>)
    constexpr mdarray(E&& e) : mdarray(extents_type(e.extents())) {
        e.evaluate_into(data(), mapping_);
    }

    // A named expression is refused (design/decisions.md S19): an expression is computed where it
    // is written; name the array it computes instead, `lever::mdarray c = a + b;`.
    template <detail::md::expression a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression>
        requires std::is_lvalue_reference_v<a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression>
    mdarray(a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression&&) = delete;

    constexpr mdarray(mdarray const&) = default;
    constexpr mdarray(mdarray&& other) noexcept : mapping_(other.mapping_), storage_(detail::md::move(other.storage_)) {
        other.mapping_ = emptied(other.mapping_);
    }
    constexpr mdarray& operator=(mdarray const&) = default;
    constexpr mdarray& operator=(mdarray&& other) noexcept {
        if (this == &other) return *this;
        mapping_ = other.mapping_;
        storage_ = detail::md::move(other.storage_);
        other.mapping_ = emptied(other.mapping_);
        return *this;
    }
    constexpr ~mdarray() = default;

    // c = expression: c takes the value (and the shape) of the expression.
    template <detail::md::expression E>
        requires(!std::is_lvalue_reference_v<E> &&
                 std::is_constructible_v<extents_type, typename std::remove_cvref_t<E>::extents_type> &&
                 detail::md::converts_exactly<typename std::remove_cvref_t<E>::value_type, value_type>)
    constexpr mdarray& operator=(E&& e) {
        if (extents() == e.extents() && !e.reads_elsewhere(static_cast<element_type const*>(data()), mapping_)) {
            e.evaluate_into(data(), mapping_);
        } else {
            mdarray result(extents_type(e.extents()));
            e.evaluate_into(result.data(), result.mapping_);
            *this = detail::md::move(result);
        }
        return *this;
    }

    template <detail::md::expression a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression>
        requires std::is_lvalue_reference_v<a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression>
    mdarray& operator=(a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression&&) = delete;

    // --- Access ------------------------------------------------------------------------------------

    // The element at position i (narrow contract: i lies in the index set).
    template <detail::md::index_integer... I>
        requires(sizeof...(I) == rank())
    constexpr reference operator[](I... i) {
        return storage_.data()[mapping_(i...)];
    }
    template <detail::md::index_integer... I>
        requires(sizeof...(I) == rank())
    constexpr const_reference operator[](I... i) const {
        return storage_.data()[mapping_(i...)];
    }

    // The index notation (<lever/mdarray/indexed.hpp>): m[i, j], m[i, 0] with axes and integers,
    // an expression of the statement where it is written (narrow contract: every integer lies in
    // its dimension). A temporary array is moved into the expression, which owns it.
    template <class... S>
        requires(sizeof...(S) == rank() && detail::md::with_axes<S...>)
    constexpr auto operator[](S const&... slots) & {
        return detail::md::make_borrowed_leaf(view(), slots...);
    }
    template <class... S>
        requires(sizeof...(S) == rank() && detail::md::with_axes<S...>)
    constexpr auto operator[](S const&... slots) const& {
        return detail::md::make_borrowed_leaf(view(), slots...);
    }
    template <class... S>
        requires(sizeof...(S) == rank() && detail::md::with_axes<S...>)
    constexpr auto operator[](S const&... slots) && {
        return detail::md::make_owned_leaf(detail::md::move(*this), slots...);
    }
    template <class... S>
        requires(sizeof...(S) == rank() && detail::md::with_axes<S...>)
    constexpr auto operator[](S const&... slots) const&& {
        return detail::md::make_owned_leaf(mdarray(*this), slots...);
    }

    // The element at position p (narrow contract: p lies in the index set).
    template <class J>
    constexpr reference operator[](mdposition<rank(), J> const& p) {
        return storage_.data()[mapping_.offset(detail::md::make_position(extents(), p))];
    }
    template <class J>
    constexpr const_reference operator[](mdposition<rank(), J> const& p) const {
        return storage_.data()[mapping_.offset(detail::md::make_position(extents(), p))];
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

    // --- Views: of an array that outlives them (none of a temporary) -------------------------------

    constexpr view_type view() & noexcept { return view_type(data(), mapping_); }
    constexpr const_view_type view() const& noexcept { return const_view_type(data(), mapping_); }
    void view() && = delete;
    void view() const&& = delete;

    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
        requires std::is_constructible_v<mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>, view_type>
    constexpr operator mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>() & {
        return mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>(view());
    }
    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
        requires std::is_constructible_v<mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>, const_view_type>
    constexpr operator mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>() const& {
        return mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>(view());
    }
    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
    operator mdarray_view<OtherElementType, OtherExtents, OtherLayoutPolicy>() && = delete;

    // --- Observers ---------------------------------------------------------------------------------

    constexpr extents_type const& extents() const noexcept { return mapping_.extents(); }
    constexpr mapping_type const& mapping() const noexcept { return mapping_; }
    constexpr size_type size() const noexcept { return extents().size(); }
    [[nodiscard]] constexpr bool empty() const noexcept { return size() == 0; }
    constexpr index_type stride(rank_type r) const { return mapping_.stride(r); }

    constexpr pointer data() noexcept { return storage_.data(); }
    constexpr const_pointer data() const noexcept { return storage_.data(); }

    // The elements in the order of the storage.
    constexpr pointer begin() noexcept { return data(); }
    constexpr pointer end() noexcept { return data() + size(); }
    constexpr const_pointer begin() const noexcept { return data(); }
    constexpr const_pointer end() const noexcept { return data() + size(); }

    constexpr void fill(value_type const& v) {
        for (auto& x : *this) x = v;
    }

    friend constexpr void swap(mdarray& a, mdarray& b) noexcept {
        mdarray t(detail::md::move(a));
        a = detail::md::move(b);
        b = detail::md::move(t);
    }

    // Equal arrays: the same extents and equal elements at every position (any layout).
    template <class OtherElementType, class OtherExtents, class OtherLayoutPolicy>
        requires(OtherExtents::rank() == Extents::rank() &&
                 requires(ElementType const& x, OtherElementType const& y) {
                     requires std::is_convertible_v<decltype(x == y), bool>;
                 })
    friend constexpr bool operator==(mdarray const& a,
                                     lever::mdarray<OtherElementType, OtherExtents, OtherLayoutPolicy> const& b) {
        if (!(a.extents() == b.extents())) return false;
        if constexpr (std::is_same_v<LayoutPolicy, OtherLayoutPolicy>) {
            for (size_type k = 0; k < a.size(); ++k) {
                if (!static_cast<bool>(a.data()[k] == b.data()[k])) return false;
            }
            return true;
        } else {
            auto const v = b.view();
            bool equal = true;
            detail::md::for_each_position(a.extents(), [&](detail::md::position<extents_type> const& p) {
                if (equal && !static_cast<bool>(a.data()[a.mapping_.offset(p)] == v.data_handle()[v.mapping().offset(p)]))
                    equal = false;
            });
            return equal;
        }
    }

private:
    static constexpr std::size_t size_of(mapping_type const& m) noexcept {
        return static_cast<std::size_t>(m.required_span_size());
    }

    // A moved-from array is empty (its dynamic extents zero); with static extents it keeps its
    // elements (a copy).
    static constexpr mapping_type emptied(mapping_type const& m) noexcept {
        if constexpr (fixed) {
            return m;
        } else {
            return mapping_type(extents_type());
        }
    }

    template <class View>
    constexpr void copy_from(View const& other) {
        detail::md::for_each_position(extents(), [&](detail::md::position<extents_type> const& p) {
            data()[mapping_.offset(p)] = value_type{other.at_position(p)};
        });
    }

    static constexpr extents_type literal_extents(typename detail::md::nested_list<value_type, rank()>::type values) {
        std::size_t shape[rank() == 0 ? 1 : rank()]{};
        bool seen[rank() == 0 ? 1 : rank()]{};
        literal_shape<0>(values, shape, seen);
        index_type given[rank() == 0 ? 1 : rank()]{};
        for (rank_type r = 0; r < rank(); ++r) {
            LEVER_PRE(detail::md::fits<index_type>(shape[r]));
            given[r] = static_cast<index_type>(shape[r]);
        }
        return extents_from(given);
    }

    static constexpr extents_type extents_from(index_type const (&given)[rank() == 0 ? 1 : rank()]) {
        if constexpr (rank() == 0) {
            return extents_type();
        } else {
            return extents_type(given);
        }
    }

    template <std::size_t Depth, class List>
    static constexpr void literal_shape(List const& list, std::size_t* shape, bool* seen) {
        if (!seen[Depth]) {
            shape[Depth] = list.size();
            seen[Depth] = true;
        }
        LEVER_PRE(shape[Depth] == list.size()); // rectangular
        if constexpr (Depth + 1 < rank()) {
            for (auto const& sub : list) literal_shape<Depth + 1>(sub, shape, seen);
        }
    }

    template <std::size_t Depth, class List>
    constexpr void fill_literal(List const& list, detail::md::position<extents_type>& p) {
        p.values[Depth] = 0;
        for (auto const& item : list) {
            if constexpr (Depth + 1 == rank()) {
                data()[mapping_.offset(p)] = item;
            } else {
                fill_literal<Depth + 1>(item, p);
            }
            ++p.values[Depth];
        }
    }

    mapping_type mapping_{};
    storage_type storage_{size_of(mapping_)};

    template <class, class, class>
    friend class mdarray;
};

template <class ElementType, class Extents, class LayoutPolicy>
mdarray(mdarray_view<ElementType, Extents, LayoutPolicy> const&) -> mdarray<std::remove_cv_t<ElementType>, Extents>;

template <detail::md::expression E>
mdarray(E&&) -> mdarray<typename std::remove_cvref_t<E>::value_type, typename std::remove_cvref_t<E>::extents_type>;

namespace detail::md {

template <class T>
inline constexpr bool is_mdarray = false;
template <class T, class E, class L>
inline constexpr bool is_mdarray<lever::mdarray<T, E, L>> = true;

} // namespace detail::md

} // namespace lever
