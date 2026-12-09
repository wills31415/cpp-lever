// lever::polynomial<K>: the polynomials K[X] in one indeterminate over a ring K, a construction of
// rings (design/decisions.md S36, S44). Exact when K is; regular; constexpr.
//
//     using P = lever::polynomial<lever::rational>;
//     P const p{1, 0, -2};                          // 1 − 2X²: coefficients by increasing degree
//     auto const X = P::monomial(1);
//     p == 1 - 2 * X * X;                           // the same polynomial, written with X
//     p(lever::rational(1, 2)) == lever::rational(1, 2);           // evaluation (Horner)
//     auto const [q, r] = divide(p, P{1, 1});       // Euclidean division, K a field
//     gcd(p * (X - 1), (X - 1) * (X + 2)) == X - 1;              // monic
//
// The coefficients are stored densely, a₀ first, without trailing zeros: equal polynomials have
// equal representations and == compares coefficients. p[k] is the coefficient of X^k, zero beyond
// the degree. The zero polynomial has no degree (−∞ in mathematics): degree(p) and leading(p) require
// p ≠ 0 (narrow contracts), p.is_zero() tells.
//
// K[X] is a ring when K is, commutative when K is (declared accordingly); over a field K it is a
// Euclidean ring: divide, gcd. Every value of K, and every value that converts to K, converts to the
// constant polynomial (K ⊂ K[X]): 2 * p, p + 1. A polynomial is evaluated at a value of K, or of any
// ring A that holds K (A(c) for c in K: a polynomial — composition —, later a matrix or a complex
// number).
//
// Costs, for degrees m and n: +, −, == O(m + n); · O(m · n) (schoolbook); evaluation O(n)
// operations; divide O((m − n + 1) · n); gcd O(m · n) divisions; derivative O(n); pow(p, k)
// O(k² n²). Every contract is wide except degree, leading (p ≠ 0), divide (b ≠ 0) and pow (k ≥ 0).
#pragma once

#include <lever/algebra/structures.hpp>
#include <lever/core/contract.hpp>

#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <type_traits>
#include <utility>

namespace lever {

namespace detail::poly {

// An owning array of n values of K, constexpr (new[] and delete[] within one evaluation).
template <class K>
class buffer {
public:
    constexpr buffer() noexcept = default;
    constexpr explicit buffer(std::size_t n) : data_(n == 0 ? nullptr : new K[n]()), size_(n) {}
    constexpr buffer(buffer const& other) : buffer(other.size_) {
        for (std::size_t i = 0; i < size_; ++i) data_[i] = other.data_[i];
    }
    constexpr buffer(buffer&& other) noexcept : data_(other.data_), size_(other.size_) {
        other.data_ = nullptr;
        other.size_ = 0;
    }
    constexpr buffer& operator=(buffer const& other) {
        if (this != &other) {
            buffer copy(other);
            swap(copy);
        }
        return *this;
    }
    constexpr buffer& operator=(buffer&& other) noexcept {
        buffer moved(std::move(other));
        swap(moved);
        return *this;
    }
    constexpr ~buffer() { delete[] data_; }

    constexpr void swap(buffer& other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
    }

    constexpr std::size_t size() const noexcept { return size_; }
    constexpr K* data() noexcept { return data_; }
    constexpr K const* data() const noexcept { return data_; }

    // The first n values, n ≤ size(): drops the trailing ones.
    constexpr void shrink(std::size_t n) {
        if (n == size_) {
            return;
        }
        buffer kept(n);
        for (std::size_t i = 0; i < n; ++i) kept.data_[i] = std::move(data_[i]);
        swap(kept);
    }

private:
    K* data_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace detail::poly

template <ring K>
class polynomial {
public:
    using lever_structure = std::conditional_t<commutative_ring<K>, structures::commutative_ring, structures::ring>;
    using coefficient_type = K;

    // Zero.
    constexpr polynomial() noexcept = default;

    // The constant c (K ⊂ K[X]), from anything that converts to K.
    template <class C>
        requires(!std::same_as<std::remove_cvref_t<C>, polynomial> && std::convertible_to<C const&, K>)
    constexpr polynomial(C const& c) : coefficients_(1) { // implicit: the canonical inclusion
        coefficients_.data()[0] = static_cast<K>(c);
        normalize();
    }

    // a₀ + a₁X + … + aₙXⁿ from {a₀, a₁, …, aₙ}: by increasing degree.
    constexpr polynomial(std::initializer_list<K> coefficients) : coefficients_(coefficients.size()) {
        std::size_t i = 0;
        for (K const& a : coefficients) coefficients_.data()[i++] = a;
        normalize();
    }

    // c · X^k.
    static constexpr polynomial monomial(std::size_t k, K const& c = K(1)) {
        polynomial p;
        p.coefficients_ = detail::poly::buffer<K>(k + 1);
        p.coefficients_.data()[k] = c;
        p.normalize();
        return p;
    }

    constexpr bool is_zero() const noexcept { return coefficients_.size() == 0; }

    // The coefficient of X^k (zero beyond the degree).
    constexpr K operator[](std::size_t k) const { return k < coefficients_.size() ? coefficients_.data()[k] : K(0); }

    // The degree; narrow contract: p ≠ 0.
    friend constexpr std::size_t degree(polynomial const& p) {
        LEVER_PRE(!p.is_zero());
        return p.coefficients_.size() - 1;
    }

    // The coefficient of the highest power; narrow contract: p ≠ 0.
    friend constexpr K const& leading(polynomial const& p) {
        LEVER_PRE(!p.is_zero());
        return p.coefficients_.data()[p.coefficients_.size() - 1];
    }

    // p(x) for x in K, by Horner's rule.
    constexpr K operator()(K const& x) const {
        K r(0);
        for (std::size_t k = coefficients_.size(); k-- > 0;) {
            r = static_cast<K>(r * x + coefficients_.data()[k]);
        }
        return r;
    }

    // p(x) for x in a ring A that holds K (A(c) for c in K) and multiplies with itself: a polynomial
    // (p(q) is the composition p ∘ q), later a matrix or a complex number.
    template <class A>
        requires(!std::convertible_to<A const&, K> && std::constructible_from<A, K const&> &&
                 requires(A const& a, A const& b) {
                     { a * b } -> std::convertible_to<A>;
                     { a + b } -> std::convertible_to<A>;
                 })
    constexpr A operator()(A const& x) const {
        A r(K(0));
        for (std::size_t k = coefficients_.size(); k-- > 0;) {
            r = static_cast<A>(static_cast<A>(r * x) + A(coefficients_.data()[k]));
        }
        return r;
    }

    constexpr polynomial operator+() const { return *this; }
    constexpr polynomial operator-() const {
        polynomial r = *this;
        for (std::size_t i = 0; i < r.coefficients_.size(); ++i) {
            r.coefficients_.data()[i] = static_cast<K>(-r.coefficients_.data()[i]);
        }
        return r;
    }

    friend constexpr polynomial operator+(polynomial const& a, polynomial const& b) { return combine(a, b, false); }
    friend constexpr polynomial operator-(polynomial const& a, polynomial const& b) { return combine(a, b, true); }

    // The product, coefficient by coefficient (Σ_{i+j=k} aᵢbⱼ, aᵢ on the left: K need not commute).
    friend constexpr polynomial operator*(polynomial const& a, polynomial const& b) {
        if (a.is_zero() || b.is_zero()) {
            return polynomial();
        }
        std::size_t const m = a.coefficients_.size(), n = b.coefficients_.size();
        polynomial r;
        r.coefficients_ = detail::poly::buffer<K>(m + n - 1);
        for (std::size_t i = 0; i < m + n - 1; ++i) r.coefficients_.data()[i] = K(0);
        for (std::size_t i = 0; i < m; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                K& c = r.coefficients_.data()[i + j];
                c = static_cast<K>(c + static_cast<K>(a.coefficients_.data()[i] * b.coefficients_.data()[j]));
            }
        }
        r.normalize(); // a ring may have zero divisors: the product of the leading terms may vanish
        return r;
    }

    constexpr polynomial& operator+=(polynomial const& b) { return *this = *this + b; }
    constexpr polynomial& operator-=(polynomial const& b) { return *this = *this - b; }
    constexpr polynomial& operator*=(polynomial const& b) { return *this = *this * b; }

    friend constexpr bool operator==(polynomial const& a, polynomial const& b) {
        if (a.coefficients_.size() != b.coefficients_.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.coefficients_.size(); ++i) {
            if (!(a.coefficients_.data()[i] == b.coefficients_.data()[i])) {
                return false;
            }
        }
        return true;
    }

    // The formal derivative Σ k aₖ X^(k−1); k aₖ is aₖ added k times (k need not be in K's range of
    // int, and K may have a characteristic: in 𝔽ₚ[X], (X^p)′ = 0).
    friend constexpr polynomial derivative(polynomial const& p) {
        std::size_t const n = p.coefficients_.size();
        if (n <= 1) {
            return polynomial();
        }
        polynomial r;
        r.coefficients_ = detail::poly::buffer<K>(n - 1);
        K k(0);
        for (std::size_t i = 1; i < n; ++i) {
            k = static_cast<K>(k + K(1));
            r.coefficients_.data()[i - 1] = static_cast<K>(k * p.coefficients_.data()[i]);
        }
        r.normalize();
        return r;
    }

private:
    // Drops the trailing zero coefficients.
    constexpr void normalize() {
        std::size_t n = coefficients_.size();
        while (n > 0 && coefficients_.data()[n - 1] == K(0)) {
            --n;
        }
        coefficients_.shrink(n);
    }

    static constexpr polynomial combine(polynomial const& a, polynomial const& b, bool subtract) {
        std::size_t const m = a.coefficients_.size(), n = b.coefficients_.size();
        polynomial r;
        r.coefficients_ = detail::poly::buffer<K>(m > n ? m : n);
        for (std::size_t i = 0; i < r.coefficients_.size(); ++i) {
            K const x = i < m ? a.coefficients_.data()[i] : K(0);
            K const y = i < n ? b.coefficients_.data()[i] : K(0);
            r.coefficients_.data()[i] = subtract ? static_cast<K>(x - y) : static_cast<K>(x + y);
        }
        r.normalize();
        return r;
    }

    detail::poly::buffer<K> coefficients_;
};

// p^k for k ≥ 0 (p^0 = 1), by binary exponentiation. Narrow contract: k ≥ 0.
template <class K, std::integral I>
constexpr polynomial<K> pow(polynomial<K> const& p, I k) {
    if constexpr (std::is_signed_v<I>) {
        LEVER_PRE(k >= 0);
    }
    auto e = static_cast<std::make_unsigned_t<I>>(k);
    polynomial<K> result(K(1)), base(p);
    for (; e != 0; e >>= 1) {
        if ((e & 1) != 0) {
            result *= base;
        }
        if (e > 1) {
            base *= base;
        }
    }
    return result;
}

template <class K>
struct polynomial_division {
    polynomial<K> quotient;
    polynomial<K> remainder;
};

// a = q · b + r with r = 0 or degree(r) < degree(b), over a field. Narrow contract: b ≠ 0.
template <field K>
constexpr polynomial_division<K> divide(polynomial<K> const& a, polynomial<K> const& b) {
    LEVER_PRE(!b.is_zero());
    std::size_t const n = degree(b);
    K const inverse = static_cast<K>(K(1) / leading(b));
    polynomial<K> q, r = a;
    while (!r.is_zero() && degree(r) >= n) {
        std::size_t const shift = degree(r) - n;
        polynomial<K> const term = polynomial<K>::monomial(shift, static_cast<K>(leading(r) * inverse));
        q += term;
        r -= term * b; // the leading coefficient of r cancels exactly: K is a field
    }
    return {std::move(q), std::move(r)};
}

// The monic greatest common divisor over a field; gcd(0, 0) = 0.
template <field K>
constexpr polynomial<K> gcd(polynomial<K> a, polynomial<K> b) {
    while (!b.is_zero()) {
        polynomial<K> r = divide(a, b).remainder;
        a = std::move(b);
        b = std::move(r);
    }
    if (a.is_zero()) {
        return a;
    }
    return a * polynomial<K>(static_cast<K>(K(1) / leading(a)));
}

} // namespace lever
