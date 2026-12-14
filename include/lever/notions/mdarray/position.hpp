// Positions and displacements in a multidimensional array (design/decisions.md S21), the affine
// model of std::chrono (a time_point and a duration):
//
//     lever::mdposition p{2, 1};                 // a position of rank 2, std::size_t components
//     lever::mddisplacement d{0, -1};            // a displacement of rank 2, std::ptrdiff_t
//     auto q = p + d;                            // the position (2, 0)
//     auto e = q - p;                            // the displacement (0, -1)
//     p + lever::mddisplacement<2>::unit(0);     // the neighbour in direction 0
//
// A position is a point p ∈ ℕᴺ of the affine space ℤᴺ, a displacement a vector of the ℤ-module
// ℤᴺ: position − position = displacement, position ± displacement = position; positions are
// never added, negated, multiplied or divided. Displacements: d ± e, −d, and `*`, `/`, `%` by an
// integer, truncating towards zero as the integers of C++ (as std::chrono::duration). Order:
// lexicographic and total (the row-major order of the positions); componentwise: all_less and
// all_less_equal. Every operation whose result may not be representable has a narrow contract
// (LEVER_PRE): a component of a position is nonnegative, every component fits its type.
//
// The Euclidean division of machine integers, div_euclid and rem_euclid (a = q · k + r with
// 0 ≤ r < |k|, as lever::integer's), applies to displacements componentwise; wrap and clamp,
// which bring a position back into an index set, are in <lever/notions/mdarray/extents.hpp>.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/mdarray/detail/base.hpp>

#include <compare>
#include <cstddef>
#include <type_traits>

namespace lever {

template <std::size_t N, class IndexType = std::size_t>
class mdposition;

template <std::size_t N, class DiffType = std::ptrdiff_t>
class mddisplacement;

namespace detail::md {

template <class T>
inline constexpr bool is_mdposition = false;
template <std::size_t N, class I>
inline constexpr bool is_mdposition<lever::mdposition<N, I>> = true;

template <class T>
inline constexpr bool is_mddisplacement = false;
template <std::size_t N, class D>
inline constexpr bool is_mddisplacement<lever::mddisplacement<N, D>> = true;

// The least value of an integer type (two's complement, C++20), without <limits>.
template <class T>
constexpr T smallest() noexcept {
    if constexpr (std::is_signed_v<T>) {
        return static_cast<T>(-static_cast<T>(largest<T>()) - 1);
    } else {
        return T(0);
    }
}

// a < b on the mathematical values (std::cmp_less, without <utility>).
template <class A, class B>
constexpr bool cmp_less(A a, B b) noexcept {
    if constexpr (std::is_signed_v<A> == std::is_signed_v<B>) {
        return a < b;
    } else if constexpr (std::is_signed_v<A>) {
        return a < 0 || static_cast<std::make_unsigned_t<A>>(a) < b;
    } else {
        return b >= 0 && a < static_cast<std::make_unsigned_t<B>>(b);
    }
}

// value representable in To (std::in_range, without <utility>).
template <class To, class From>
constexpr bool in_range(From value) noexcept {
    return !cmp_less(value, smallest<To>()) && !cmp_less(largest<To>(), value);
}

// |d|, without overflow (in the unsigned type).
template <class D>
constexpr std::make_unsigned_t<D> magnitude(D d) noexcept {
    using U = std::make_unsigned_t<D>;
    if constexpr (std::is_signed_v<D>) {
        return d < 0 ? static_cast<U>(U(0) - static_cast<U>(d)) : static_cast<U>(d);
    } else {
        return static_cast<U>(d);
    }
}

// value converted to To (narrow contract: representable).
template <class To, class From>
constexpr To narrow_to(From value) {
    LEVER_PRE(in_range<To>(value));
    return static_cast<To>(value);
}

// a + b, a − b, a · b of a signed type (narrow contract: representable).
template <class D>
constexpr D checked_add(D a, D b) {
    LEVER_PRE(b >= 0 ? a <= static_cast<D>(largest<D>()) - b : a >= smallest<D>() - b);
    return static_cast<D>(a + b);
}
template <class D>
constexpr D checked_subtract(D a, D b) {
    LEVER_PRE(b >= 0 ? a >= smallest<D>() + b : a <= static_cast<D>(largest<D>()) + b);
    return static_cast<D>(a - b);
}
template <class D>
constexpr bool product_fits(D a, D b) noexcept {
    using U = std::make_unsigned_t<D>;
    if (a == 0 || b == 0) return true;
    U const ma = magnitude(a), mb = magnitude(b);
    // |a · b| ≤ max (a positive product) or ≤ max + 1 (a negative one).
    U const limit = (a < 0) != (b < 0) ? static_cast<U>(largest<D>() + 1u) : static_cast<U>(largest<D>());
    return ma <= limit / mb;
}
template <class D>
constexpr D checked_multiply(D a, D b) {
    LEVER_PRE(product_fits(a, b));
    if ((a < 0) != (b < 0) && a != 0 && b != 0) {
        // −(|a| · |b|), formed in the unsigned type: |a| · |b| may be max + 1.
        using U = std::make_unsigned_t<D>;
        U const m = static_cast<U>(magnitude(a) * magnitude(b));
        return static_cast<D>(-static_cast<D>(m - 1u) - 1);
    }
    return static_cast<D>(a * b);
}

// p + d for a component p ≥ 0 of type I (narrow contract: the result lies in [0, max(I)]).
template <class I, class D>
constexpr I shift(I p, D d) {
    if (d >= 0) {
        LEVER_PRE(!cmp_less(largest<I>() - static_cast<std::make_unsigned_t<I>>(p), d));
        return static_cast<I>(p + static_cast<I>(d));
    }
    LEVER_PRE(!cmp_less(p, magnitude(d)));
    return static_cast<I>(p - static_cast<I>(magnitude(d)));
}

// p − d, without forming −d.
template <class I, class D>
constexpr I unshift(I p, D d) {
    if (d <= 0) {
        LEVER_PRE(!cmp_less(largest<I>() - static_cast<std::make_unsigned_t<I>>(p), magnitude(d)));
        return static_cast<I>(p + static_cast<I>(magnitude(d)));
    }
    LEVER_PRE(!cmp_less(p, d));
    return static_cast<I>(p - static_cast<I>(d));
}

// a − b of two components ≥ 0, in the signed type S (narrow contract: representable).
template <class S, class A, class B>
constexpr S difference(A a, B b) {
    using U = std::make_unsigned_t<std::common_type_t<std::make_unsigned_t<A>, std::make_unsigned_t<B>>>;
    if (!cmp_less(a, b)) {
        U const m = static_cast<U>(static_cast<U>(a) - static_cast<U>(b));
        LEVER_PRE(!cmp_less(largest<S>(), m));
        return static_cast<S>(m);
    }
    U const m = static_cast<U>(static_cast<U>(b) - static_cast<U>(a));
    LEVER_PRE(!cmp_less(magnitude(smallest<S>()), m));
    return static_cast<S>(-static_cast<S>(m - 1u) - 1); // −m, without overflow when m = |min(S)|
}

// The lexicographic order of two positions or displacements of different component types, read
// through their public components: a hidden friend of one specialization has no access to another's
// private members (MSVC enforces it; Clang and GCC accept it).
template <class P, class Q>
constexpr std::strong_ordering lexicographic_components(P const& p, Q const& q, std::size_t n) noexcept {
    for (std::size_t k = 0; k < n; ++k) {
        if (cmp_less(p.component_unchecked(k), q.component_unchecked(k))) return std::strong_ordering::less;
        if (cmp_less(q.component_unchecked(k), p.component_unchecked(k))) return std::strong_ordering::greater;
    }
    return std::strong_ordering::equal;
}

// The lexicographic order of two sequences of integers, on their mathematical values.
template <class A, class B>
constexpr std::strong_ordering lexicographic(A const* a, B const* b, std::size_t n) noexcept {
    for (std::size_t k = 0; k < n; ++k) {
        if (cmp_less(a[k], b[k])) return std::strong_ordering::less;
        if (cmp_less(b[k], a[k])) return std::strong_ordering::greater;
    }
    return std::strong_ordering::equal;
}

// Every value of From is representable in To.
template <class From, class To>
inline constexpr bool lossless = !cmp_less(largest<To>(), largest<From>()) && !cmp_less(smallest<From>(), smallest<To>());

// Every nonnegative value of From is representable in To.
template <class From, class To>
inline constexpr bool lossless_nonnegative = !cmp_less(largest<To>(), largest<From>());

template <class T>
concept signed_index_integer = index_integer<T> && std::is_signed_v<T>;

} // namespace detail::md

// --- The Euclidean division of machine integers ------------------------------------------------

// a = q · k + r with 0 ≤ r < |k| (the definition of lever::integer's div_euclid and rem_euclid).
// Narrow contract: k ≠ 0, and the quotient representable (not min / −1).
template <detail::md::index_integer T>
constexpr T rem_euclid(T a, T k) {
    LEVER_PRE(k != 0);
    if constexpr (std::is_signed_v<T>) {
        if (k == -1) return T(0);
        T const r = static_cast<T>(a % k);
        if (r >= 0) return r;
        return k > 0 ? static_cast<T>(r + k) : static_cast<T>(r - k);
    } else {
        return static_cast<T>(a % k);
    }
}

template <detail::md::index_integer T>
constexpr T div_euclid(T a, T k) {
    LEVER_PRE(k != 0);
    if constexpr (std::is_signed_v<T>) {
        LEVER_PRE(!(k == -1 && a == detail::md::smallest<T>()));
        T const q = static_cast<T>(a / k);
        if (a % k >= 0) return q;
        return k > 0 ? static_cast<T>(q - 1) : static_cast<T>(q + 1);
    } else {
        return static_cast<T>(a / k);
    }
}

// --- mddisplacement: a vector of ℤᴺ --------------------------------------------------------------

template <std::size_t N, class DiffType>
class mddisplacement {
    static_assert(detail::md::signed_index_integer<DiffType>, "lever::mddisplacement: DiffType must be a signed integer type");

public:
    using difference_type = DiffType;
    using value_type = DiffType;

    static constexpr std::size_t rank() noexcept { return N; }

    // The zero displacement.
    constexpr mddisplacement() noexcept = default;

    // Exactly N components, of any integer type (narrow contract: representable). Explicit in
    // rank 1: an integer is not a displacement (d + 1 is refused).
    template <detail::md::index_integer... V>
        requires(sizeof...(V) == N && N > 0)
    constexpr explicit(N == 1) mddisplacement(V... values) : values_{detail::md::narrow_to<DiffType>(values)...} {}

    // From a built-in array of N components.
    template <detail::md::index_integer V>
        requires(N > 0)
    constexpr mddisplacement(V const (&values)[N == 0 ? 1 : N]) {
        for (std::size_t k = 0; k < N; ++k) values_[k] = detail::md::narrow_to<DiffType>(values[k]);
    }

    // Another component type: implicit when lossless, explicit otherwise (narrow contract).
    template <class E>
    constexpr explicit(!detail::md::lossless<E, DiffType>) mddisplacement(mddisplacement<N, E> const& other) {
        for (std::size_t k = 0; k < N; ++k) values_[k] = detail::md::narrow_to<DiffType>(other[k]);
    }

    // Every component equal to value.
    template <detail::md::index_integer V>
    static constexpr mddisplacement filled(V value) {
        mddisplacement d;
        DiffType const v = detail::md::narrow_to<DiffType>(value);
        for (std::size_t k = 0; k < N; ++k) d.values_[k] = v;
        return d;
    }

    // The basis vector e_k of ℤᴺ (narrow contract: k < N).
    static constexpr mddisplacement unit(std::size_t k) {
        LEVER_PRE(k < N);
        mddisplacement d;
        d.values_[k] = 1;
        return d;
    }

    // Component k (narrow contract: k < N).
    constexpr DiffType operator[](std::size_t k) const {
        LEVER_PRE(k < N);
        return values_[k];
    }

    // Internal: component k < N, unchecked (the loops of the domain).
    constexpr DiffType component_unchecked(std::size_t k) const noexcept { return values_[k]; }

    // The first or last K components.
    template <std::size_t K>
        requires(K <= N)
    constexpr mddisplacement<K, DiffType> first() const noexcept {
        mddisplacement<K, DiffType> r;
        for (std::size_t k = 0; k < K; ++k) r.values_[k] = values_[k];
        return r;
    }
    template <std::size_t K>
        requires(K <= N)
    constexpr mddisplacement<K, DiffType> last() const noexcept {
        mddisplacement<K, DiffType> r;
        for (std::size_t k = 0; k < K; ++k) r.values_[k] = values_[N - K + k];
        return r;
    }

    // The ℤ-module (narrow contract: every result representable).
    constexpr mddisplacement operator-() const {
        mddisplacement r;
        for (std::size_t k = 0; k < N; ++k) r.values_[k] = detail::md::checked_subtract(DiffType(0), values_[k]);
        return r;
    }

    template <class E>
    constexpr mddisplacement& operator+=(mddisplacement<N, E> const& e) {
        for (std::size_t k = 0; k < N; ++k)
            values_[k] = detail::md::checked_add(values_[k], detail::md::narrow_to<DiffType>(e[k]));
        return *this;
    }

    template <class E>
    constexpr mddisplacement& operator-=(mddisplacement<N, E> const& e) {
        for (std::size_t k = 0; k < N; ++k)
            values_[k] = detail::md::checked_subtract(values_[k], detail::md::narrow_to<DiffType>(e[k]));
        return *this;
    }

    template <detail::md::index_integer V>
    constexpr mddisplacement& operator*=(V factor) {
        DiffType const f = detail::md::narrow_to<DiffType>(factor);
        for (std::size_t k = 0; k < N; ++k) values_[k] = detail::md::checked_multiply(values_[k], f);
        return *this;
    }

    // Truncated towards zero (narrow contract: divisor ≠ 0, no min / −1).
    template <detail::md::index_integer V>
    constexpr mddisplacement& operator/=(V divisor) {
        DiffType const q = detail::md::narrow_to<DiffType>(divisor);
        LEVER_PRE(q != 0);
        for (std::size_t k = 0; k < N; ++k) {
            LEVER_PRE(!(q == -1 && values_[k] == detail::md::smallest<DiffType>()));
            values_[k] = static_cast<DiffType>(values_[k] / q);
        }
        return *this;
    }

    // The remainder of the truncated division, of the sign of the dividend (narrow contract:
    // divisor ≠ 0).
    template <detail::md::index_integer V>
    constexpr mddisplacement& operator%=(V divisor) {
        DiffType const q = detail::md::narrow_to<DiffType>(divisor);
        LEVER_PRE(q != 0);
        for (std::size_t k = 0; k < N; ++k) values_[k] = q == -1 ? DiffType(0) : static_cast<DiffType>(values_[k] % q);
        return *this;
    }

    template <class E>
    friend constexpr auto operator+(mddisplacement const& d, mddisplacement<N, E> const& e) {
        mddisplacement<N, std::common_type_t<DiffType, E>> r(d);
        r += e;
        return r;
    }
    template <class E>
    friend constexpr auto operator-(mddisplacement const& d, mddisplacement<N, E> const& e) {
        mddisplacement<N, std::common_type_t<DiffType, E>> r(d);
        r -= e;
        return r;
    }
    template <detail::md::index_integer V>
    friend constexpr mddisplacement operator*(mddisplacement d, V factor) {
        return d *= factor;
    }
    template <detail::md::index_integer V>
    friend constexpr mddisplacement operator*(V factor, mddisplacement d) {
        return d *= factor;
    }
    template <detail::md::index_integer V>
    friend constexpr mddisplacement operator/(mddisplacement d, V divisor) {
        return d /= divisor;
    }
    template <detail::md::index_integer V>
    friend constexpr mddisplacement operator%(mddisplacement d, V divisor) {
        return d %= divisor;
    }

    template <class E>
    friend constexpr bool operator==(mddisplacement const& d, mddisplacement<N, E> const& e) noexcept {
        return detail::md::lexicographic_components(d, e, N) == std::strong_ordering::equal;
    }
    template <class E>
    friend constexpr std::strong_ordering operator<=>(mddisplacement const& d, mddisplacement<N, E> const& e) noexcept {
        return detail::md::lexicographic_components(d, e, N);
    }

private:
    DiffType values_[N == 0 ? 1 : N]{};

    template <std::size_t, class>
    friend class mddisplacement;
};

template <detail::md::index_integer... V>
    requires(sizeof...(V) > 0)
mddisplacement(V...) -> mddisplacement<sizeof...(V), std::ptrdiff_t>;

template <detail::md::index_integer V, std::size_t N>
mddisplacement(V const (&)[N]) -> mddisplacement<N, std::ptrdiff_t>;

// --- mdposition: a position in an array, a point of ℕᴺ ⊂ ℤᴺ ---------------------------------------

template <std::size_t N, class IndexType>
class mdposition {
    static_assert(detail::md::index_integer<IndexType>, "lever::mdposition: IndexType must be an integer type (not bool, not a character)");

public:
    using index_type = IndexType;
    using value_type = IndexType;
    using displacement_type = mddisplacement<N, std::make_signed_t<IndexType>>;

    static constexpr std::size_t rank() noexcept { return N; }

    // The origin.
    constexpr mdposition() noexcept = default;

    // Exactly N components, of any integer type (narrow contract: nonnegative and representable).
    template <detail::md::index_integer... V>
        requires(sizeof...(V) == N && N > 0)
    constexpr explicit(N == 1) mdposition(V... values) : values_{component(values)...} {}

    template <detail::md::index_integer V>
        requires(N > 0)
    constexpr mdposition(V const (&values)[N == 0 ? 1 : N]) {
        for (std::size_t k = 0; k < N; ++k) values_[k] = component(values[k]);
    }

    // Another component type: implicit when every nonnegative value fits, explicit otherwise.
    template <class J>
    constexpr explicit(!detail::md::lossless_nonnegative<J, IndexType>) mdposition(mdposition<N, J> const& other) {
        for (std::size_t k = 0; k < N; ++k) values_[k] = component(other[k]);
    }

    template <detail::md::index_integer V>
    static constexpr mdposition filled(V value) {
        mdposition p;
        IndexType const v = component(value);
        for (std::size_t k = 0; k < N; ++k) p.values_[k] = v;
        return p;
    }

    // Component k (narrow contract: k < N).
    constexpr IndexType operator[](std::size_t k) const {
        LEVER_PRE(k < N);
        return values_[k];
    }

    // Internal: component k < N, unchecked (the loops of the domain).
    constexpr IndexType component_unchecked(std::size_t k) const noexcept { return values_[k]; }

    template <std::size_t K>
        requires(K <= N)
    constexpr mdposition<K, IndexType> first() const noexcept {
        mdposition<K, IndexType> r;
        for (std::size_t k = 0; k < K; ++k) r.values_[k] = values_[k];
        return r;
    }
    template <std::size_t K>
        requires(K <= N)
    constexpr mdposition<K, IndexType> last() const noexcept {
        mdposition<K, IndexType> r;
        for (std::size_t k = 0; k < K; ++k) r.values_[k] = values_[N - K + k];
        return r;
    }

    // The action of the displacements (narrow contract: every component of the result in
    // [0, max(IndexType)]).
    template <class D>
    constexpr mdposition& operator+=(mddisplacement<N, D> const& d) {
        for (std::size_t k = 0; k < N; ++k) values_[k] = detail::md::shift(values_[k], d[k]);
        return *this;
    }
    template <class D>
    constexpr mdposition& operator-=(mddisplacement<N, D> const& d) {
        for (std::size_t k = 0; k < N; ++k) values_[k] = detail::md::unshift(values_[k], d[k]);
        return *this;
    }

    template <class D>
    friend constexpr mdposition operator+(mdposition p, mddisplacement<N, D> const& d) {
        return p += d;
    }
    template <class D>
    friend constexpr mdposition operator+(mddisplacement<N, D> const& d, mdposition p) {
        return p += d;
    }
    template <class D>
    friend constexpr mdposition operator-(mdposition p, mddisplacement<N, D> const& d) {
        return p -= d;
    }

    // position − position: a displacement in the common signed type (narrow contract:
    // representable).
    template <class J>
    friend constexpr auto operator-(mdposition const& p, mdposition<N, J> const& q) {
        using S = std::make_signed_t<std::common_type_t<IndexType, J>>;
        mddisplacement<N, S> r;
        S values[N == 0 ? 1 : N]{};
        for (std::size_t k = 0; k < N; ++k) values[k] = detail::md::difference<S>(p.component_unchecked(k), q.component_unchecked(k));
        if constexpr (N > 0) r = mddisplacement<N, S>(values);
        return r;
    }

    template <class J>
    friend constexpr bool operator==(mdposition const& p, mdposition<N, J> const& q) noexcept {
        return detail::md::lexicographic_components(p, q, N) == std::strong_ordering::equal;
    }
    template <class J>
    friend constexpr std::strong_ordering operator<=>(mdposition const& p, mdposition<N, J> const& q) noexcept {
        return detail::md::lexicographic_components(p, q, N);
    }

private:
    template <class V>
    static constexpr IndexType component(V value) {
        LEVER_PRE(!detail::md::cmp_less(value, 0));
        return detail::md::narrow_to<IndexType>(value);
    }

    IndexType values_[N == 0 ? 1 : N]{};

    template <std::size_t, class>
    friend class mdposition;
};

template <detail::md::index_integer... V>
    requires(sizeof...(V) > 0)
mdposition(V...) -> mdposition<sizeof...(V), std::size_t>;

template <detail::md::index_integer V, std::size_t N>
mdposition(V const (&)[N]) -> mdposition<N, std::size_t>;

namespace detail::md {

template <class T>
concept position_like = is_mdposition<std::remove_cvref_t<T>>;
template <class T>
concept displacement_like = is_mddisplacement<std::remove_cvref_t<T>>;

// Two positions, or two displacements, of one rank.
template <class A, class B>
concept same_kind = ((position_like<A> && position_like<B>) || (displacement_like<A> && displacement_like<B>)) &&
                    (std::remove_cvref_t<A>::rank() == std::remove_cvref_t<B>::rank());

} // namespace detail::md

// --- Functions, found by argument-dependent lookup -----------------------------------------------

// q < p, q ≤ p in every component (the componentwise partial order).
template <class A, class B>
    requires detail::md::same_kind<A, B>
constexpr bool all_less(A const& q, B const& p) {
    for (std::size_t k = 0; k < A::rank(); ++k) {
        if (!detail::md::cmp_less(q[k], p[k])) return false;
    }
    return true;
}
template <class A, class B>
    requires detail::md::same_kind<A, B>
constexpr bool all_less_equal(A const& q, B const& p) {
    for (std::size_t k = 0; k < A::rank(); ++k) {
        if (detail::md::cmp_less(p[k], q[k])) return false;
    }
    return true;
}

// The components of each, in order: a position of rank N + M + ⋯ (or a displacement).
template <std::size_t... N, class... I>
    requires(sizeof...(N) > 0)
constexpr auto concat(mdposition<N, I> const&... p) {
    using T = std::common_type_t<I...>;
    constexpr std::size_t total = (N + ...);
    T values[total == 0 ? 1 : total]{};
    std::size_t k = 0;
    (
        [&](auto const& one) {
            for (std::size_t r = 0; r < std::remove_cvref_t<decltype(one)>::rank(); ++r) values[k++] = static_cast<T>(one[r]);
        }(p),
        ...);
    if constexpr (total == 0) {
        return mdposition<0, T>();
    } else {
        return mdposition<total, T>(values);
    }
}
template <std::size_t... N, class... D>
    requires(sizeof...(N) > 0)
constexpr auto concat(mddisplacement<N, D> const&... d) {
    using T = std::common_type_t<D...>;
    constexpr std::size_t total = (N + ...);
    T values[total == 0 ? 1 : total]{};
    std::size_t k = 0;
    (
        [&](auto const& one) {
            for (std::size_t r = 0; r < std::remove_cvref_t<decltype(one)>::rank(); ++r) values[k++] = one[r];
        }(d),
        ...);
    if constexpr (total == 0) {
        return mddisplacement<0, T>();
    } else {
        return mddisplacement<total, T>(values);
    }
}

// The norms of a displacement, in DiffType (narrow contract: representable): Σ|d_k|, max |d_k|,
// Σ d_k².
template <std::size_t N, class D>
constexpr D norm1(mddisplacement<N, D> const& d) {
    D s(0);
    for (std::size_t k = 0; k < N; ++k) s = detail::md::checked_add(s, detail::md::narrow_to<D>(detail::md::magnitude(d[k])));
    return s;
}
template <std::size_t N, class D>
constexpr D norm_inf(mddisplacement<N, D> const& d) {
    D m(0);
    for (std::size_t k = 0; k < N; ++k) {
        D const a = detail::md::narrow_to<D>(detail::md::magnitude(d[k]));
        m = a > m ? a : m;
    }
    return m;
}
template <std::size_t N, class D>
constexpr D norm2_squared(mddisplacement<N, D> const& d) {
    D s(0);
    for (std::size_t k = 0; k < N; ++k) s = detail::md::checked_add(s, detail::md::checked_multiply(d[k], d[k]));
    return s;
}

// The Euclidean division, componentwise (narrow contract: k ≠ 0 and representable).
template <std::size_t N, class D, detail::md::index_integer V>
constexpr mddisplacement<N, D> div_euclid(mddisplacement<N, D> const& d, V k) {
    D const q = detail::md::narrow_to<D>(k);
    D values[N == 0 ? 1 : N]{};
    for (std::size_t j = 0; j < N; ++j) values[j] = div_euclid(d[j], q);
    if constexpr (N == 0) {
        return mddisplacement<N, D>();
    } else {
        return mddisplacement<N, D>(values);
    }
}
template <std::size_t N, class D, detail::md::index_integer V>
constexpr mddisplacement<N, D> rem_euclid(mddisplacement<N, D> const& d, V k) {
    D const q = detail::md::narrow_to<D>(k);
    D values[N == 0 ? 1 : N]{};
    for (std::size_t j = 0; j < N; ++j) values[j] = rem_euclid(d[j], q);
    if constexpr (N == 0) {
        return mddisplacement<N, D>();
    } else {
        return mddisplacement<N, D>(values);
    }
}

} // namespace lever
