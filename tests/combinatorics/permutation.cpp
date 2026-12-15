// lever::permutation: the constructions and what they refuse; composition, inverse, powers, signature,
// inversions, cycles and fixed points against the reference vectors (SymPy, tests/combinatorics/
// vectors.hpp); the laws of the group Sₙ and of its action on sequences, on samples; constant
// evaluation.
#include <lever/combinatorics>
#include <lever/notions/core/mix.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using lever::permutation;
namespace vectors = lever::test::permutation_vectors;

static_assert(std::regular<permutation> && std::totally_ordered<permutation>);

// The order of a dictionary on the images; a permutation that begins another one comes first.
constexpr bool order() {
    return permutation{0, 1, 2} < permutation{0, 2, 1} && permutation{0, 2, 1} < permutation{1, 0, 2} && permutation{2, 0, 1} > permutation{1, 2, 0} &&
           permutation{0, 1} < permutation{0, 1, 2} && permutation() < permutation{0} && !(permutation{1, 0} < permutation{1, 0}) &&
           permutation{1, 0} <= permutation{1, 0} && permutation{2, 0, 1}.data()[0] == 2;
}
static_assert(order());
static_assert(!std::convertible_to<std::vector<std::size_t>, permutation>);   // from a sequence: explicit

constexpr bool notation() {
    permutation const s{2, 0, 1};
    auto const t = permutation::from_cycles(3, {{0, 1}});
    return s(0) == 2 && s(1) == 0 && s(2) == 1 && s.size() == 3 && t == permutation{1, 0, 2} &&
           (s * t)(0) == 0 && (s * t)(1) == 2 && (s * t)(2) == 1 &&       // s(t(i)): t first
           inverse(s) * s == permutation::identity(3) && s * inverse(s) == permutation::identity(3) &&
           sign(s) == 1 && sign(t) == -1 && pow(s, -1) == inverse(s) && pow(s, 3).is_identity() &&
           inversions(s) == 2 && cycle_count(s) == 1 && cycle_count(t) == 2 && fixed_points(t) == 1;
}
static_assert(notation());

constexpr bool empty_and_one() {
    permutation const none;
    return none.size() == 0 && none.is_identity() && none == permutation::identity(0) && none * none == none &&
           inverse(none) == none && pow(none, 5) == none && sign(none) == 1 && inversions(none) == 0 &&
           cycle_count(none) == 0 && permutation{0}.is_identity() && permutation{0} != none &&
           permutation::from_cycles(4, {}) == permutation::identity(4) &&
           permutation::from_cycles(5, {{0, 2, 4}, {1, 3}}) == permutation{2, 3, 4, 1, 0};
}
static_assert(empty_and_one());

constexpr bool action() {
    permutation const s{2, 0, 1}, t{1, 0, 2};
    std::array<int, 3> const v{10, 20, 30};
    return permute(s, v) == std::array<int, 3>{20, 30, 10} &&                 // the element of index i goes to s(i)
           permute(s * t, v) == permute(s, permute(t, v)) && permute(permutation::identity(3), v) == v;
}
static_assert(action());

template <class F>
bool refuses_as_outside_domain(F build) {
    try {
        build();
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

template <class F>
bool refuses_as_shape_mismatch(F build) {
    try {
        build();
    } catch (lever::shape_mismatch const&) {
        return true;
    }
    return false;
}

permutation of(std::size_t const* images, std::size_t n) { return permutation(std::vector<std::size_t>(images, images + n)); }

// A permutation of size n drawn by index: Fisher–Yates on lever::mix.
permutation drawn(std::size_t n, std::uint64_t u) {
    std::vector<std::size_t> images(n);
    for (std::size_t i = 0; i < n; ++i) images[i] = i;
    for (std::size_t i = n; i > 1; --i) {
        std::size_t const j = static_cast<std::size_t>(lever::mix(u, i) % i);
        std::size_t const held = images[i - 1];
        images[i - 1] = images[j];
        images[j] = held;
    }
    return permutation(images);
}

} // namespace

int main() {
    // What is no permutation is outside the domain of the type.
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return permutation{0, 0, 1}; }));
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return permutation{1, 2, 3}; }));
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return permutation(std::vector<std::size_t>{2, 2}); }));
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return permutation::from_cycles(3, {{0, 1}, {1, 2}}); }));   // they meet
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return permutation::from_cycles(3, {{0, 3}}); }));           // 3 ∉ {0, 1, 2}
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return permutation::from_cycles(3, {{0, 0}}); }));
    // Sizes that do not fit.
    LEVER_TEST_CHECK(refuses_as_shape_mismatch([] { return permutation{1, 0} * permutation{0, 1, 2}; }));
    LEVER_TEST_CHECK(refuses_as_shape_mismatch([] { return permute(permutation{1, 0}, std::vector<int>{1, 2, 3}); }));
    LEVER_TEST_CHECK(permutation{1, 0} != permutation{1, 0, 2});          // different sizes: different, not an error

    // From an array, from a vector; the images in order.
    permutation const from_array(std::array<std::size_t, 4>{3, 1, 0, 2});
    std::size_t expected = 0;
    for (std::size_t const image : from_array) expected = expected * 10 + image;
    LEVER_TEST_CHECK(expected == 3102 && from_array == permutation{3, 1, 0, 2});
    LEVER_TEST_CHECK(permute(permutation{1, 2, 0}, std::vector<char>{'a', 'b', 'c'}) == std::vector<char>{'c', 'a', 'b'});

    // The reference vectors.
    for (auto const& v : vectors::compositions) {
        permutation const s = of(v.s, v.n), t = of(v.t, v.n);
        LEVER_TEST_CHECK(s * t == of(v.product, v.n));
        LEVER_TEST_CHECK(inverse(s) == of(v.inverse, v.n));
        LEVER_TEST_CHECK(pow(s, v.k) == of(v.power, v.n));
        LEVER_TEST_CHECK(sign(s) == v.sign && inversions(s) == v.inversions);
        LEVER_TEST_CHECK(cycle_count(s) == v.cycles && fixed_points(s) == v.fixed);
        LEVER_TEST_CHECK((inversions(s) % 2 == 0) == (sign(s) == 1));     // the parity of the inversions
    }

    // The laws of the group and of its action, on drawn permutations of many sizes.
    for (std::uint64_t u = 0; u < 400; ++u) {
        std::size_t const n = static_cast<std::size_t>(u % 23);
        permutation const a = drawn(n, 3 * u), b = drawn(n, 3 * u + 1), c = drawn(n, 3 * u + 2), e = permutation::identity(n);
        LEVER_TEST_CHECK((a * b) * c == a * (b * c));
        LEVER_TEST_CHECK(a * e == a && e * a == a && a * inverse(a) == e && inverse(a) * a == e);
        LEVER_TEST_CHECK(inverse(a * b) == inverse(b) * inverse(a) && sign(a * b) == sign(a) * sign(b));
        std::int64_t const j = static_cast<std::int64_t>(u % 11) - 5, k = static_cast<std::int64_t>(u % 7) - 3;
        LEVER_TEST_CHECK(pow(a, j + k) == pow(a, j) * pow(a, k) && pow(a, j * k) == pow(pow(a, j), k));
        permutation product = e;
        for (int i = 0; i < 6; ++i) product *= a;
        LEVER_TEST_CHECK(pow(a, 6) == product && inversions(a) == inversions(inverse(a)));
        std::vector<std::size_t> v(n);
        for (std::size_t i = 0; i < n; ++i) v[i] = 100 + i;
        LEVER_TEST_CHECK(permute(a * b, v) == permute(a, permute(b, v)));
        bool moved = true;
        for (std::size_t i = 0; i < n; ++i) moved = moved && permute(a, v)[a(i)] == v[i];
        LEVER_TEST_CHECK(moved);
    }
    return LEVER_TEST_RESULT();
}
