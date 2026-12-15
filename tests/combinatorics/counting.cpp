// The numbers of lever::combinatorics: every function against the reference vectors (SymPy and
// Python's int, tests/combinatorics/counting_vectors.hpp), in ℤ and, by the morphism ℤ → R, in ℚ, in
// fields 𝔽ₚ and in rings ℤ/nℤ that are no fields; the identities that tie the functions together;
// what is refused; constant evaluation.
#include <lever/combinatorics>
#include <lever/integer>
#include <lever/modular>
#include <lever/notions/big_integers/text.hpp>
#include <lever/rational>

#include "../support/check.hpp"
#include "counting_vectors.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <vector>

namespace combin = lever::combinatorics;

namespace {

using lever::integer;
using lever::modular;
using lever::rational;
namespace vectors = lever::test::counting_vectors;

// The results have no default type, and a machine integer is no ring.
template <class R>
concept counts_in = requires { combin::factorial<R>(5); };
static_assert(counts_in<integer> && counts_in<rational> && counts_in<modular<12>>);
static_assert(!counts_in<int> && !counts_in<std::uint64_t> && !counts_in<double>);

// In constant evaluation; 7! = 0 in 𝔽₇, where the binomial coefficients are nonetheless what they are.
using F7 = modular<7>;
static_assert(combin::factorial<F7>(6) == F7(720) && combin::factorial<F7>(7) == F7(0));
static_assert(combin::binomial<F7>(10, 3) == F7(1) && combin::binomial<F7>(7, 7) == F7(1) && combin::binomial<F7>(7, 3) == F7(0));
static_assert(combin::falling_factorial<F7>(10, 3) == F7(720) && combin::rising_factorial<F7>(10, 3) == F7(1320));
static_assert(combin::multinomial<F7>({2, 3, 5}) == F7(2520) && combin::subfactorial<F7>(4) == F7(9));
static_assert(combin::catalan<F7>(4) == F7(14) && combin::bell<F7>(5) == F7(52));
static_assert(combin::stirling_first<F7>(5, 2) == F7(50) && combin::stirling_second<F7>(5, 2) == F7(15));

integer parse(std::string_view text) {
    auto const magnitude = lever::big_integers::from_hex(text);
    if (!magnitude) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(text.size()), text.data());
        ++lever::test::failures;
        return integer();
    }
    return integer(*magnitude);
}

// Every vector in the ring R: the function gives the image of the reference value. `small` keeps to
// the arguments below 64 (the fractions pay a gcd at each operation).
template <class R>
void against_vectors(bool small = false) {
    auto const kept = [small](std::uint64_t n) { return !small || n < 64; };
    auto const unary = [&](auto const& rows, auto function) {
        for (auto const& v : rows) {
            if (kept(v.n)) {
                LEVER_TEST_CHECK(function(v.n) == R(parse(v.value)));
            }
        }
    };
    auto const binary = [&](auto const& rows, auto function) {
        for (auto const& v : rows) {
            if (kept(v.n) && kept(v.k)) {
                LEVER_TEST_CHECK(function(v.n, v.k) == R(parse(v.value)));
            }
        }
    };
    unary(vectors::factorial, [](std::uint64_t n) { return combin::factorial<R>(n); });
    unary(vectors::subfactorial, [](std::uint64_t n) { return combin::subfactorial<R>(n); });
    unary(vectors::catalan, [](std::uint64_t n) { return combin::catalan<R>(n); });
    unary(vectors::bell, [](std::uint64_t n) { return combin::bell<R>(n); });
    binary(vectors::falling_factorial, [](std::uint64_t n, std::uint64_t k) { return combin::falling_factorial<R>(n, k); });
    binary(vectors::rising_factorial, [](std::uint64_t n, std::uint64_t k) { return combin::rising_factorial<R>(n, k); });
    binary(vectors::binomial, [](std::uint64_t n, std::uint64_t k) { return combin::binomial<R>(n, k); });
    binary(vectors::stirling_first, [](std::uint64_t n, std::uint64_t k) { return combin::stirling_first<R>(n, k); });
    binary(vectors::stirling_second, [](std::uint64_t n, std::uint64_t k) { return combin::stirling_second<R>(n, k); });
    for (auto const& v : vectors::multinomial) {
        std::vector<std::uint64_t> const parts(v.parts, v.parts + v.count);
        LEVER_TEST_CHECK(combin::multinomial<R>(parts) == R(parse(v.value)));
    }
}

template <class F>
bool refuses_as_outside_domain(F compute) {
    try {
        compute();
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    against_vectors<integer>();
    against_vectors<rational>(true);
    against_vectors<modular<7>>();
    against_vectors<modular<1000000007>>();
    against_vectors<modular<12>>();                     // no field: 12 = 2² · 3
    against_vectors<modular<4294967296>>();             // ℤ/2³²ℤ

    // The forms of multinomial; a sum of parts that leaves 64 bits.
    LEVER_TEST_CHECK(combin::multinomial<integer>({2, 3, 5}) == integer(2520) && combin::multinomial<integer>({}) == integer(1));
    LEVER_TEST_CHECK(combin::multinomial<integer>(std::array<std::uint64_t, 2>{3, 7}) == combin::binomial<integer>(10, 3));
    LEVER_TEST_CHECK(refuses_as_outside_domain([] { return combin::multinomial<integer>({~std::uint64_t{0}, 1}); }));

    // The identities that tie the functions together, in ℤ.
    using Z = integer;
    for (std::uint64_t n = 0; n <= 24; ++n) {
        Z subsets(0), cycles(0), blocks(0), fixed(0);
        for (std::uint64_t k = 0; k <= n; ++k) {
            subsets = subsets + combin::binomial<Z>(n, k);
            cycles = cycles + combin::stirling_first<Z>(n, k);
            blocks = blocks + combin::stirling_second<Z>(n, k);
            fixed = fixed + combin::binomial<Z>(n, k) * combin::subfactorial<Z>(n - k);   // by the set of the fixed points
            // Pascal; an arrangement is a part and an order on it; a rising product is a falling one.
            LEVER_TEST_CHECK(combin::binomial<Z>(n + 1, k + 1) == combin::binomial<Z>(n, k) + combin::binomial<Z>(n, k + 1));
            LEVER_TEST_CHECK(combin::falling_factorial<Z>(n, k) == combin::binomial<Z>(n, k) * combin::factorial<Z>(k));
            LEVER_TEST_CHECK(k == 0 || combin::rising_factorial<Z>(n, k) == combin::falling_factorial<Z>(n + k - 1, k));
            LEVER_TEST_CHECK(combin::multinomial<Z>({k, n - k}) == combin::binomial<Z>(n, k));
        }
        Z two_to_n(1), trees(0);
        for (std::uint64_t i = 0; i < n; ++i) two_to_n = two_to_n * Z(2);
        LEVER_TEST_CHECK(subsets == two_to_n && cycles == combin::factorial<Z>(n) && blocks == combin::bell<Z>(n));
        LEVER_TEST_CHECK(fixed == combin::factorial<Z>(n) && combin::falling_factorial<Z>(n, n) == combin::factorial<Z>(n));
        // A binary tree of n + 1 nodes is a root, a left tree and a right one.
        for (std::uint64_t i = 0; i <= n; ++i) trees = trees + combin::catalan<Z>(i) * combin::catalan<Z>(n - i);
        LEVER_TEST_CHECK(trees == combin::catalan<Z>(n + 1));
        LEVER_TEST_CHECK(combin::catalan<Z>(n) == combin::binomial<Z>(2 * n, n) - combin::binomial<Z>(2 * n, n + 1));
        // xⁿ is the sum of the S(n, k) x (x − 1) … (x − k + 1): the maps into x elements, by their image.
        Z maps(0), power(1);
        for (std::uint64_t k = 0; k <= n; ++k) maps = maps + combin::stirling_second<Z>(n, k) * combin::falling_factorial<Z>(9, k);
        for (std::uint64_t i = 0; i < n; ++i) power = power * Z(9);
        LEVER_TEST_CHECK(maps == power);
    }
    return LEVER_TEST_RESULT();
}
