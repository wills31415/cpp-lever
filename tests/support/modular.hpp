// Z/pZ for a prime p, a toy finite field for the tests: constexpr, and declared a field by explicit
// opt-in (design/decisions.md S2). Its axioms are checked in tests/algebra/conformance.cpp.
#pragma once

#include <lever/notions/algebra/structures.hpp>

#include <cstdint>

namespace lever::test {

template <int p>
struct modular {
    using lever_structure = lever::structures::field;
    int v = 0;

    constexpr modular() = default;
    constexpr modular(int x) : v(((x % p) + p) % p) {}

    friend constexpr modular operator+(modular a, modular b) { return a.v + b.v; }
    friend constexpr modular operator-(modular a, modular b) { return a.v - b.v; }
    friend constexpr modular operator-(modular a) { return -a.v; }
    friend constexpr modular operator*(modular a, modular b) { return a.v * b.v; }
    // b^(p - 2) = 1 / b for b ≠ 0 (Fermat); dividing by zero is the caller's bug, as for any field.
    friend constexpr modular operator/(modular a, modular b) {
        modular inverse(1);
        for (int k = 0; k < p - 2; ++k) inverse = inverse * b;
        return a * inverse;
    }
    friend constexpr bool operator==(modular, modular) = default;
};

// A sample of Z/pZ drawn from an index (conformance suites).
template <int p>
constexpr modular<p> sample_modular(std::uint64_t u) {
    return modular<p>(static_cast<int>(u % p));
}

} // namespace lever::test
