// Opt-in is explicit: operators alone never make a structure.
#include <lever/notions/algebra/structures.hpp>

#include "../support/check.hpp"

#include <cstdint>
#include <type_traits>

namespace {

// Z/7Z, a finite field; `Declared` says whether it declares the structure in the type.
template <bool Declared>
struct z7 {
    // A member alias naming no structure (void) declares nothing.
    using lever_structure = std::conditional_t<Declared, lever::structures::field, void>;
    int v = 0;
    z7() = default;
    z7(int x) : v(((x % 7) + 7) % 7) {}
    friend z7 operator+(z7 a, z7 b) { return z7(a.v + b.v); }
    friend z7 operator-(z7 a, z7 b) { return z7(a.v - b.v); }
    friend z7 operator-(z7 a) { return z7(-a.v); }
    friend z7 operator*(z7 a, z7 b) { return z7(a.v * b.v); }
    friend z7 operator/(z7 a, z7 b) { return a * z7(b.v * b.v * b.v * b.v * b.v); } // b^5 = b^-1
    friend bool operator==(z7, z7) = default;
};

using gf7 = z7<true>;

// Declared from outside the type (as for a type one cannot edit): see the specialization below.
using outside = z7<false>;

// Operators but no declaration: not a structure.
struct undeclared {
    int v = 0;
    undeclared() = default;
    undeclared(int x) : v(x) {}
    friend undeclared operator+(undeclared a, undeclared b) { return a.v + b.v; }
    friend undeclared operator-(undeclared a, undeclared b) { return a.v - b.v; }
    friend undeclared operator-(undeclared a) { return -a.v; }
    friend undeclared operator*(undeclared a, undeclared b) { return a.v * b.v; }
    friend bool operator==(undeclared, undeclared) = default;
};

// A declaration without the syntax: not a ring either.
struct declared_only {
    using lever_structure = lever::structures::ring;
    friend bool operator==(declared_only, declared_only) = default;
};

} // namespace

template <>
struct lever::structure_of<outside> {
    using type = lever::structures::commutative_ring;
};

static_assert(lever::field<gf7> && lever::commutative_ring<gf7> && lever::ring<gf7>);
static_assert(lever::commutative_ring<outside> && !lever::field<outside>);
static_assert(!lever::ring<undeclared> && lever::ring_syntax<undeclared>);
static_assert(!lever::ring<declared_only> && lever::adheres_to<declared_only, lever::structures::ring>);
// Machine numbers have the operators, not the laws: they are no structure.
static_assert(!lever::ring<int> && !lever::ring<std::int64_t> && !lever::field<double>);

int main() {
    LEVER_TEST_CHECK(lever::adheres_to<gf7 const&, lever::structures::field>);
    // The operators of `undeclared` work; only the declaration is missing.
    LEVER_TEST_CHECK(undeclared(2) * undeclared(3) - undeclared(1) + -undeclared(0) == undeclared(5));
    LEVER_TEST_CHECK(gf7(3) / gf7(5) * gf7(5) == gf7(3));
    LEVER_TEST_CHECK(declared_only{} == declared_only{});
    return LEVER_TEST_RESULT();
}
