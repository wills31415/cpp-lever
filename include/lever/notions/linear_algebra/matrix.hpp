// lever::matrix<K, m, n>: the m × n matrices over a field K, each extent known at compile time or at run
// time (lever::dynamic_extent, the default), with exact Gaussian elimination over exact fields
// (design/decisions.md S46).
//
//     lever::matrix<rational, 3, 3> const a{{2, 1, 0}, {1, 3, 1}, {0, 1, 4}};
//     det(a) == 18 && rank(a) == 3 && a * inverse(a) == lever::matrix<rational, 3, 3>::identity();
//     auto const x = solve(a, lever::vector<rational, 3>{1, 2, 3});   // a x = b, exactly: *x
//     lever::matrix<modular<5>> d(4, 6);                              // 4 × 6, sizes at run time
//     auto const basis = kernel(d);                                   // its columns: a basis of ker d
//
// Kᵐˣⁿ is a vector space over K; the square matrices Kⁿˣⁿ an algebra over K (a ring, not commutative),
// declared accordingly for static extents. A matrix whose extent is known only at run time declares no
// structure: its zero and its identity have no size. `a * b` is the matrix product (a matrix is a
// linear map; mdarray's `*`, pointwise, is the algebra of Kᴵ: two types, two products).
//
// Shapes: static extents that do not fit are refused at compile time; run-time ones throw
// lever::shape_mismatch (charter §4.4, case 3). Contracts: a[i, j] (i < rows, j < columns), a list of
// rows of equal lengths, det of a square matrix (narrow, LEVER_PRE). inverse of a singular matrix
// throws lever::outside_domain (an operation outside its domain); solve returns std::optional, empty
// when a x = b has no solution (a result, not an error: design/decisions.md S43).
//
// Costs, in operations of K: +, −, scalar multiples O(mn); product O(mnp); rank, det, inverse, solve,
// kernel, image, rref O(mn · min(m, n)) (Gauss–Jordan; over ℚ the sizes of the numbers stay polynomial,
// as K normalizes its fractions).
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/core/shape.hpp>
#include <lever/notions/linear_algebra/vector.hpp>

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <type_traits>

namespace lever {

template <field K, std::size_t m = dynamic_extent, std::size_t n = dynamic_extent>
class matrix;

namespace detail::matrices {

template <std::size_t m, std::size_t n>
inline constexpr bool fixed = m != dynamic_extent && n != dynamic_extent;

// Two extents fit: equal, or one of them known only at run time.
template <std::size_t a, std::size_t b>
inline constexpr bool compatible = a == b || a == dynamic_extent || b == dynamic_extent;

// The extent of a result built from two compatible extents: the static one if any.
template <std::size_t a, std::size_t b>
inline constexpr std::size_t common = a != dynamic_extent ? a : b;

template <class K, std::size_t m, std::size_t n>
consteval auto structure() {
    if constexpr (!fixed<m, n>) {
        return;
    } else if constexpr (m == n) {
        return structures::algebra_over<K>{};
    } else {
        return structures::vector_space<K>{};
    }
}

template <class K, std::size_t size>
struct fixed_storage {
    K values[size == 0 ? 1 : size]{};
    constexpr explicit fixed_storage(std::size_t) {}
    constexpr fixed_storage() = default;
    constexpr K* data() noexcept { return values; }
    constexpr K const* data() const noexcept { return values; }
};

constexpr void check(bool fits) {
    if (!fits) {
        throw shape_mismatch();
    }
}

template <class X>
inline constexpr bool is_matrix = false;
template <field K, std::size_t m, std::size_t n>
inline constexpr bool is_matrix<matrix<K, m, n>> = true;

template <class X>
X const& element_source() noexcept; // unevaluated: the type of x[i, j]

// A family of rank 2 whose elements convert to K, read through the interface of std::mdspan: rank(),
// static_extent(r), extent(r), x[i, j] (an array of lever::mdarray, a view, std::mdspan…; design/
// decisions.md S51). Its static extents fit those of the matrix: a mismatch is refused here.
template <class X, class K, std::size_t m, std::size_t n>
concept rank_two_family = !is_matrix<std::remove_cvref_t<X>> && requires(X const& x, std::size_t i) {
    requires std::remove_cvref_t<X>::rank() == 2;
    { x.extent(0) } -> std::convertible_to<std::size_t>;
    { x[i, i] } -> std::convertible_to<K>;
    requires compatible<m, std::remove_cvref_t<X>::static_extent(0)> && compatible<n, std::remove_cvref_t<X>::static_extent(1)>;
};

} // namespace detail::matrices

template <field K, std::size_t m, std::size_t n>
class matrix {
    static constexpr bool fixed = detail::matrices::fixed<m, n>;
    using storage = std::conditional_t<fixed, detail::matrices::fixed_storage<K, (fixed ? m * n : 0)>, detail::buffer<K>>;

public:
    using lever_structure = decltype(detail::matrices::structure<K, m, n>());
    using scalar_type = K;
    static constexpr std::size_t static_rows = m;
    static constexpr std::size_t static_columns = n;

    // The zero matrix; a run-time extent is 0.
    constexpr matrix() : rows_(m == dynamic_extent ? 0 : m), columns_(n == dynamic_extent ? 0 : n), entries_(rows_ * columns_) {
        fill(K(0));
    }

    // The zero matrix of rows × columns (each must equal its static extent, if any).
    constexpr matrix(std::size_t rows, std::size_t columns)
        requires(!fixed)
        : rows_(rows), columns_(columns), entries_(rows * columns) {
        LEVER_PRE((m == dynamic_extent || rows == m) && (n == dynamic_extent || columns == n));
        fill(K(0));
    }

    // From its rows: {{a₁₁, a₁₂}, {a₂₁, a₂₂}}. Narrow contract: rows of equal lengths, the static
    // extents respected.
    constexpr matrix(std::initializer_list<std::initializer_list<K>> rows)
        : rows_(rows.size()), columns_(rows.size() == 0 ? (n == dynamic_extent ? 0 : n) : rows.begin()->size()),
          entries_(rows_ * columns_) {
        LEVER_PRE((m == dynamic_extent || rows_ == m) && (n == dynamic_extent || columns_ == n));
        std::size_t i = 0;
        for (auto const& row : rows) {
            LEVER_PRE(row.size() == columns_);
            std::size_t j = 0;
            for (K const& x : row) {
                if (j < columns_) entries_.data()[i * columns_ + j] = x;
                ++j;
            }
            ++i;
        }
    }

    // c times the identity (the ring's c, for square static matrices): explicit, a scalar is no matrix.
    constexpr explicit matrix(K const& c)
        requires(fixed && m == n)
        : matrix() {
        for (std::size_t i = 0; i < m; ++i) entries_.data()[i * m + i] = c;
    }

    // From a matrix of other extents: implicit towards run-time extents, explicit towards static ones
    // (checked: lever::shape_mismatch).
    template <std::size_t m2, std::size_t n2>
        requires((m2 != m || n2 != n) && detail::matrices::compatible<m, m2> && detail::matrices::compatible<n, n2>)
    constexpr explicit((m != dynamic_extent && m2 == dynamic_extent) || (n != dynamic_extent && n2 == dynamic_extent))
        matrix(matrix<K, m2, n2> const& other)
        : rows_(other.rows()), columns_(other.columns()), entries_(rows_ * columns_) {
        detail::matrices::check((m == dynamic_extent || rows_ == m) && (n == dynamic_extent || columns_ == n));
        for (std::size_t i = 0; i < rows_; ++i) {
            for (std::size_t j = 0; j < columns_; ++j) entries_.data()[i * columns_ + j] = other[i, j];
        }
    }

    // The entries of a family of rank 2 (an array, a view, std::mdspan…), copied: explicit, from any
    // type of the interface of std::mdspan whose elements convert to K (design/decisions.md S51).
    // Static extents that differ are refused at compile time; a run-time extent that differs from a
    // static one throws lever::shape_mismatch.
    template <class X>
        requires detail::matrices::rank_two_family<X, K, m, n>
    constexpr explicit matrix(X const& x)
        : rows_(static_cast<std::size_t>(x.extent(0))), columns_(static_cast<std::size_t>(x.extent(1))), entries_(rows_ * columns_) {
        detail::matrices::check((m == dynamic_extent || rows_ == m) && (n == dynamic_extent || columns_ == n));
        for (std::size_t i = 0; i < rows_; ++i) {
            for (std::size_t j = 0; j < columns_; ++j) entries_.data()[i * columns_ + j] = x[i, j];
        }
    }

    // The identity of Kⁿˣⁿ.
    static constexpr matrix identity()
        requires(fixed && m == n)
    {
        return matrix(K(1));
    }
    // The identity of Kᵏˣᵏ, k at run time.
    static constexpr matrix identity(std::size_t k)
        requires(m == dynamic_extent && n == dynamic_extent)
    {
        matrix a(k, k);
        for (std::size_t i = 0; i < k; ++i) a[i, i] = K(1);
        return a;
    }

    constexpr std::size_t rows() const noexcept { return rows_; }
    constexpr std::size_t columns() const noexcept { return columns_; }

    // The protocol of families stored row by row (lever::contiguous_row_major, design/decisions.md
    // S51): lever::as_mdarray(a) sees the entries as an array without copy, and the interface of
    // std::mdspan lets other families read them.
    static constexpr bool lever_row_major = true;
    static constexpr std::size_t rank() noexcept { return 2; }
    static constexpr std::size_t static_extent(std::size_t r) noexcept { return r == 0 ? m : n; }
    constexpr std::size_t extent(std::size_t r) const noexcept { return r == 0 ? rows_ : columns_; }
    constexpr K* data() noexcept { return entries_.data(); }
    constexpr K const* data() const noexcept { return entries_.data(); }

    // The entry of row i and column j (from 0). Narrow contract: i < rows(), j < columns().
    constexpr K& operator[](std::size_t i, std::size_t j) {
        LEVER_PRE(i < rows_ && j < columns_);
        return entries_.data()[i * columns_ + j];
    }
    constexpr K const& operator[](std::size_t i, std::size_t j) const {
        LEVER_PRE(i < rows_ && j < columns_);
        return entries_.data()[i * columns_ + j];
    }

    friend constexpr matrix operator+(matrix const& a, matrix const& b) { return a.combine(b, false); }
    friend constexpr matrix operator-(matrix const& a, matrix const& b) { return a.combine(b, true); }
    friend constexpr matrix operator-(matrix const& a) {
        matrix r = a;
        for (std::size_t k = 0; k < r.size(); ++k) r.entries_.data()[k] = static_cast<K>(-r.entries_.data()[k]);
        return r;
    }
    friend constexpr matrix operator*(K const& k, matrix const& a) {
        matrix r = a;
        for (std::size_t i = 0; i < r.size(); ++i) r.entries_.data()[i] = static_cast<K>(k * r.entries_.data()[i]);
        return r;
    }
    friend constexpr matrix operator*(matrix const& a, K const& k) {
        matrix r = a;
        for (std::size_t i = 0; i < r.size(); ++i) r.entries_.data()[i] = static_cast<K>(r.entries_.data()[i] * k);
        return r;
    }
    // Division by a nonzero scalar (K's rule for zero).
    friend constexpr matrix operator/(matrix const& a, K const& k) {
        matrix r = a;
        for (std::size_t i = 0; i < r.size(); ++i) r.entries_.data()[i] = static_cast<K>(r.entries_.data()[i] / k);
        return r;
    }

    constexpr matrix& operator+=(matrix const& b) { return *this = *this + b; }
    constexpr matrix& operator-=(matrix const& b) { return *this = *this - b; }

    // Same shape and same entries.
    friend constexpr bool operator==(matrix const& a, matrix const& b) {
        if (a.rows_ != b.rows_ || a.columns_ != b.columns_) {
            return false;
        }
        for (std::size_t k = 0; k < a.size(); ++k) {
            if (!(a.entries_.data()[k] == b.entries_.data()[k])) return false;
        }
        return true;
    }

private:
    constexpr std::size_t size() const noexcept { return rows_ * columns_; }

    constexpr void fill(K const& x) {
        for (std::size_t k = 0; k < size(); ++k) entries_.data()[k] = x;
    }

    constexpr matrix combine(matrix const& b, bool subtract) const {
        detail::matrices::check(rows_ == b.rows_ && columns_ == b.columns_);
        matrix r = *this;
        for (std::size_t k = 0; k < size(); ++k) {
            K& x = r.entries_.data()[k];
            x = subtract ? static_cast<K>(x - b.entries_.data()[k]) : static_cast<K>(x + b.entries_.data()[k]);
        }
        return r;
    }

    std::size_t rows_;
    std::size_t columns_;
    storage entries_;
};

// The matrix product: (ab)ᵢₖ = Σⱼ aᵢⱼ bⱼₖ. Inner extents that do not fit: refused at compile time,
// or lever::shape_mismatch at run time.
template <field K, std::size_t m, std::size_t n, std::size_t q, std::size_t p>
    requires detail::matrices::compatible<n, q>
constexpr matrix<K, m, p> operator*(matrix<K, m, n> const& a, matrix<K, q, p> const& b) {
    detail::matrices::check(a.columns() == b.rows());
    matrix<K, m, p> r;
    if constexpr (!detail::matrices::fixed<m, p>) {
        r = matrix<K, m, p>(a.rows(), b.columns());
    }
    for (std::size_t i = 0; i < a.rows(); ++i) {
        for (std::size_t k = 0; k < b.columns(); ++k) {
            K total(0);
            for (std::size_t j = 0; j < a.columns(); ++j) total = static_cast<K>(total + static_cast<K>(a[i, j] * b[j, k]));
            r[i, k] = total;
        }
    }
    return r;
}

// The image of a vector: (a v)ᵢ = Σⱼ aᵢⱼ vⱼ.
template <field K, std::size_t m, std::size_t n>
    requires(m != dynamic_extent && n != dynamic_extent)
constexpr vector<K, m> operator*(matrix<K, m, n> const& a, vector<K, n> const& v) {
    vector<K, m> r;
    for (std::size_t i = 0; i < m; ++i) {
        K total(0);
        for (std::size_t j = 0; j < n; ++j) total = static_cast<K>(total + static_cast<K>(a[i, j] * v[j]));
        r[i] = total;
    }
    return r;
}

template <field K, std::size_t m, std::size_t n>
constexpr matrix<K, n, m> transpose(matrix<K, m, n> const& a) {
    matrix<K, n, m> t;
    if constexpr (!detail::matrices::fixed<m, n>) {
        t = matrix<K, n, m>(a.columns(), a.rows());
    }
    for (std::size_t i = 0; i < a.rows(); ++i) {
        for (std::size_t j = 0; j < a.columns(); ++j) t[j, i] = a[i, j];
    }
    return t;
}

namespace detail::matrices {

// The reduced row echelon form of a (Gauss–Jordan: the first nonzero entry of a column as pivot, exact
// over an exact field), the columns of its pivots, and the determinant of the square part reduced.
template <class K, std::size_t m, std::size_t n>
struct echelon {
    matrix<K, m, n> reduced;
    buffer<std::size_t> pivots; // pivots.data()[r]: the column of the pivot of row r, r < rank
    std::size_t rank = 0;
    K determinant = K(1);       // of a square a: the product of the pivots, with the sign of the swaps
};

template <class K, std::size_t m, std::size_t n>
constexpr echelon<K, m, n> eliminate(matrix<K, m, n> const& a) {
    echelon<K, m, n> e{a, buffer<std::size_t>(a.rows() < a.columns() ? a.rows() : a.columns()), 0, K(1)};
    matrix<K, m, n>& r = e.reduced;
    std::size_t const rows = r.rows(), columns = r.columns();
    for (std::size_t j = 0; j < columns && e.rank < rows; ++j) {
        std::size_t pivot = e.rank;
        while (pivot < rows && r[pivot, j] == K(0)) ++pivot;
        if (pivot == rows) {
            e.determinant = K(0);
            continue;
        }
        if (pivot != e.rank) {
            for (std::size_t k = 0; k < columns; ++k) {
                K const t = r[pivot, k];
                r[pivot, k] = r[e.rank, k];
                r[e.rank, k] = t;
            }
            e.determinant = static_cast<K>(-e.determinant);
        }
        K const p = r[e.rank, j];
        e.determinant = static_cast<K>(e.determinant * p);
        K const inverse = static_cast<K>(K(1) / p);
        for (std::size_t k = j; k < columns; ++k) r[e.rank, k] = static_cast<K>(r[e.rank, k] * inverse);
        for (std::size_t i = 0; i < rows; ++i) {
            if (i == e.rank || r[i, j] == K(0)) continue;
            K const factor = r[i, j];
            for (std::size_t k = j; k < columns; ++k) {
                r[i, k] = static_cast<K>(r[i, k] - static_cast<K>(factor * r[e.rank, k]));
            }
        }
        e.pivots.data()[e.rank++] = j;
    }
    if (e.rank < rows) {
        e.determinant = K(0);
    }
    return e;
}

template <class K, std::size_t rows>
constexpr matrix<K, rows, dynamic_extent> with_columns(std::size_t r, std::size_t k) {
    return matrix<K, rows, dynamic_extent>(r, k);
}

} // namespace detail::matrices

// The reduced row echelon form.
template <field K, std::size_t m, std::size_t n>
constexpr matrix<K, m, n> rref(matrix<K, m, n> const& a) {
    return detail::matrices::eliminate(a).reduced;
}

// The rank: the dimension of the image.
template <field K, std::size_t m, std::size_t n>
constexpr std::size_t rank(matrix<K, m, n> const& a) {
    return detail::matrices::eliminate(a).rank;
}

// The determinant of a square matrix. Narrow contract for run-time extents: rows = columns.
template <field K, std::size_t m, std::size_t n>
    requires detail::matrices::compatible<m, n>
constexpr K det(matrix<K, m, n> const& a) {
    LEVER_PRE(a.rows() == a.columns());
    return detail::matrices::eliminate(a).determinant;
}

// The inverse of a square matrix; lever::outside_domain when it is singular. Narrow contract for
// run-time extents: rows = columns.
template <field K, std::size_t m, std::size_t n>
    requires detail::matrices::compatible<m, n>
constexpr matrix<K, m, n> inverse(matrix<K, m, n> const& a) {
    LEVER_PRE(a.rows() == a.columns());
    std::size_t const k = a.rows();
    if (k == 0) {
        return a; // the empty matrix is its own inverse
    }
    // Gauss–Jordan on [a | I].
    matrix<K> augmented(k, 2 * k);
    for (std::size_t i = 0; i < k; ++i) {
        for (std::size_t j = 0; j < k; ++j) augmented[i, j] = a[i, j];
        augmented[i, k + i] = K(1);
    }
    auto const e = detail::matrices::eliminate(augmented);
    if (e.rank < k || e.pivots.data()[k - 1] >= k) {
        throw lever::outside_domain("lever::inverse: the matrix is singular");
    }
    matrix<K, m, n> r = a;
    for (std::size_t i = 0; i < k; ++i) {
        for (std::size_t j = 0; j < k; ++j) r[i, j] = e.reduced[i, k + j];
    }
    return r;
}

// A basis of the kernel {x : a x = 0}, as the columns of an n × dim ker a matrix (the free variables of
// the reduced form set to 1 in turn).
template <field K, std::size_t m, std::size_t n>
constexpr matrix<K, n, dynamic_extent> kernel(matrix<K, m, n> const& a) {
    auto const e = detail::matrices::eliminate(a);
    std::size_t const columns = a.columns();
    matrix<K, n, dynamic_extent> basis(columns, columns - e.rank);
    std::size_t free = 0, next_pivot = 0;
    for (std::size_t j = 0; j < columns; ++j) {
        if (next_pivot < e.rank && e.pivots.data()[next_pivot] == j) {
            ++next_pivot;
            continue;
        }
        basis[j, free] = K(1);
        for (std::size_t r = 0; r < e.rank; ++r) basis[e.pivots.data()[r], free] = static_cast<K>(-e.reduced[r, j]);
        ++free;
    }
    return basis;
}

// A basis of the image {a x}, as the columns of an m × rank a matrix: the columns of a at the pivots.
template <field K, std::size_t m, std::size_t n>
constexpr matrix<K, m, dynamic_extent> image(matrix<K, m, n> const& a) {
    auto const e = detail::matrices::eliminate(a);
    matrix<K, m, dynamic_extent> basis(a.rows(), e.rank);
    for (std::size_t r = 0; r < e.rank; ++r) {
        for (std::size_t i = 0; i < a.rows(); ++i) basis[i, r] = a[i, e.pivots.data()[r]];
    }
    return basis;
}

namespace detail::matrices {

// The reduced form of [a | b], and whether a x = b has a solution (no pivot in b's columns).
template <class K, std::size_t m, std::size_t n, std::size_t q, std::size_t p>
constexpr echelon<K, dynamic_extent, dynamic_extent> augmented(matrix<K, m, n> const& a, matrix<K, q, p> const& b) {
    check(a.rows() == b.rows());
    std::size_t const rows = a.rows(), columns = a.columns(), k = b.columns();
    matrix<K> joined(rows, columns + k);
    for (std::size_t i = 0; i < rows; ++i) {
        for (std::size_t j = 0; j < columns; ++j) joined[i, j] = a[i, j];
        for (std::size_t j = 0; j < k; ++j) joined[i, columns + j] = b[i, j];
    }
    return eliminate(joined);
}

template <class K>
constexpr bool consistent(echelon<K, dynamic_extent, dynamic_extent> const& e, std::size_t columns) {
    return e.rank == 0 || e.pivots.data()[e.rank - 1] < columns;
}

template <class K, std::size_t n>
constexpr matrix<K, n, 1> column(vector<K, n> const& v) {
    matrix<K, n, 1> c;
    for (std::size_t i = 0; i < n; ++i) c[i, 0] = v[i];
    return c;
}

} // namespace detail::matrices

// A solution x of a x = b (b with as many rows as a; the free variables set to 0), or std::nullopt when
// there is none (rank a < rank [a | b]). Every solution is x + kernel(a) y.
template <field K, std::size_t m, std::size_t n, std::size_t q, std::size_t p>
    requires detail::matrices::compatible<m, q>
constexpr std::optional<matrix<K, n, p>> solve(matrix<K, m, n> const& a, matrix<K, q, p> const& b) {
    auto const e = detail::matrices::augmented(a, b);
    std::size_t const columns = a.columns(), k = b.columns();
    if (!detail::matrices::consistent(e, columns)) {
        return std::nullopt; // a row 0 = c ≠ 0
    }
    matrix<K, n, p> x;
    if constexpr (!detail::matrices::fixed<n, p>) {
        x = matrix<K, n, p>(columns, k);
    }
    for (std::size_t r = 0; r < e.rank; ++r) {
        for (std::size_t j = 0; j < k; ++j) x[e.pivots.data()[r], j] = e.reduced[r, columns + j];
    }
    return x;
}

template <field K, std::size_t m, std::size_t n>
    requires(m != dynamic_extent && n != dynamic_extent)
constexpr std::optional<vector<K, n>> solve(matrix<K, m, n> const& a, vector<K, m> const& b) {
    auto const x = solve(a, detail::matrices::column(b));
    if (!x) {
        return std::nullopt;
    }
    vector<K, n> r;
    for (std::size_t j = 0; j < n; ++j) r[j] = (*x)[j, 0];
    return r;
}

// lever::matrix m(x) from a family of rank 2: its element type and its extents, static ones kept.
template <class X>
    requires(!detail::matrices::is_matrix<std::remove_cvref_t<X>> && X::rank() == 2)
matrix(X const&) -> matrix<std::remove_cvref_t<decltype(detail::matrices::element_source<X>()[std::size_t{}, std::size_t{}])>,
                           X::static_extent(0), X::static_extent(1)>;

} // namespace lever
