// Kⁿ, the vector space of n-tuples over a field K (design/decisions.md S8).
//
//     lever::vector<rational, 3> u{1, 2, 3}, v{4, 5, 6};
//     auto w = 2 * u - v / 3;  // the operations of Kⁿ, exact when K is
//     rational p = dot(u, v);  // Σ uᵢvᵢ
//
// Regular, and a vector space over K by explicit opt-in. Operations are evaluated at once (eager):
// lazy expressions (charter §4.2) come after measuring them on the skeleton. Every operation is
// exact relative to the arithmetic of K (charter §4.6) and costs O(n) operations of K.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/contract.hpp>

#include <concepts>
#include <cstddef>

namespace lever {

template <field K, std::size_t n>
class vector {
public:
    using lever_structure = structures::vector_space<K>;
    using scalar_type = K;

    // The zero vector.
    constexpr vector() {
        for (std::size_t i = 0; i < n; ++i) components_[i] = K(0);
    }

    // From exactly n components, each convertible to K: vector<K, 3>{a, b, c}. Explicit for n = 1,
    // where it would otherwise turn a scalar into a vector.
    template <std::convertible_to<K>... T>
        requires(sizeof...(T) == n)
    constexpr explicit(n == 1) vector(T const&... components) : components_{static_cast<K>(components)...} {}

    // The dimension n.
    static constexpr std::size_t size() noexcept { return n; }

    // The i-th component, 0 ≤ i < n (narrow contract: never noexcept, charter §4.4).
    constexpr K& operator[](std::size_t i) {
        LEVER_PRE(i < n);
        return components_[i];
    }
    constexpr K const& operator[](std::size_t i) const {
        LEVER_PRE(i < n);
        return components_[i];
    }

    friend constexpr vector operator+(vector const& u, vector const& v) {
        vector w;
        for (std::size_t i = 0; i < n; ++i) w.components_[i] = u.components_[i] + v.components_[i];
        return w;
    }

    friend constexpr vector operator-(vector const& u, vector const& v) {
        vector w;
        for (std::size_t i = 0; i < n; ++i) w.components_[i] = u.components_[i] - v.components_[i];
        return w;
    }

    friend constexpr vector operator-(vector const& u) {
        vector w;
        for (std::size_t i = 0; i < n; ++i) w.components_[i] = -u.components_[i];
        return w;
    }

    friend constexpr vector operator*(K const& k, vector const& u) {
        vector w;
        for (std::size_t i = 0; i < n; ++i) w.components_[i] = k * u.components_[i];
        return w;
    }

    friend constexpr vector operator*(vector const& u, K const& k) {
        vector w;
        for (std::size_t i = 0; i < n; ++i) w.components_[i] = u.components_[i] * k;
        return w;
    }

    // Division by a nonzero scalar: dividing by zero violates the precondition of K's division.
    friend constexpr vector operator/(vector const& u, K const& k) {
        vector w;
        for (std::size_t i = 0; i < n; ++i) w.components_[i] = u.components_[i] / k;
        return w;
    }

    friend constexpr bool operator==(vector const&, vector const&) = default;

private:
    // A built-in array, not std::array: <array> would triple the compile cost of the domain
    // (design/decisions.md S8). K⁰ keeps one slot, never exposed and always K(), so that equality
    // and copies stay those of the zero space.
    K components_[n == 0 ? 1 : n]{};
};

// The standard bilinear form Σ uᵢvᵢ. Symmetric, not always an inner product: over Z/pZ some
// nonzero vectors are orthogonal to themselves, and over ℂ there is no conjugation.
template <field K, std::size_t n>
constexpr K dot(vector<K, n> const& u, vector<K, n> const& v) {
    K total(0);
    for (std::size_t i = 0; i < n; ++i) total = total + u[i] * v[i];
    return total;
}

} // namespace lever
