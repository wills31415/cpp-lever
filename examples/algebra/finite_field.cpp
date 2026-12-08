// Structures by explicit opt-in (docs/algebra/README.md): a type declares the structure it has, and
// its conformance suite checks the axioms on samples.
// Built and run as the test example.algebra.finite_field; it returns nonzero if a result differs.

#include <lever/algebra.hpp>
#include <lever/algebra/conformance.hpp>

#include <cstdint>
#include <cstdio>

// Z/7Z, the integers modulo 7: a field.
struct gf7 {
    using lever_structure = lever::structures::field; // the declaration: having + and * is not enough
    int value = 0;

    constexpr gf7() = default;
    constexpr explicit gf7(int v) : value(((v % 7) + 7) % 7) {}

    friend constexpr gf7 operator+(gf7 a, gf7 b) { return gf7(a.value + b.value); }
    friend constexpr gf7 operator-(gf7 a, gf7 b) { return gf7(a.value - b.value); }
    friend constexpr gf7 operator-(gf7 a) { return gf7(-a.value); }
    friend constexpr gf7 operator*(gf7 a, gf7 b) { return gf7(a.value * b.value); }
    friend constexpr gf7 operator/(gf7 a, gf7 b) { return a * inverse(b); }
    friend constexpr bool operator==(gf7, gf7) = default;

    // b⁻¹ = b⁵ (Fermat: b⁶ = 1 for b ≠ 0).
    friend constexpr gf7 inverse(gf7 b) { return b * b * b * b * b; }
};

static_assert(lever::field<gf7>);
static_assert(!lever::field<double>); // double rounds: it does not declare itself a field
static_assert(!lever::ring<int>);     // int overflows: neither

int main() {
    auto const report = lever::conformance::check_field<gf7>(
        [](std::uint64_t u) { return gf7(static_cast<int>(u % 7)); });
    std::printf("field axioms on gf7: %s\n", report.passed ? "hold" : "fail");
    return report.passed ? 0 : 1;
}
