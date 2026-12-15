// The numbers of combinatorics in rings of a user (tests/support/foreign.hpp): 𝔽₇, where 7! = 0; ℤ/6ℤ,
// a ring that is no integral domain; and a field of exact fractions. None is known to the library: a
// number of objects needs the ring only, of which it uses the sums and the products.
#include <lever/combinatorics>

#include "../support/check.hpp"
#include "../support/foreign.hpp"

#include <cstddef>
#include <cstdint>

namespace combin = lever::combinatorics;

namespace {

using foreign::fraction;
using foreign::gf7;
using foreign::z6;

// In 𝔽₇: the factorial vanishes from 7 on, the binomial coefficients are what they are.
static_assert(combin::factorial<gf7>(6) == gf7(720) && combin::factorial<gf7>(7) == gf7(0));
static_assert(combin::binomial<gf7>(10, 3) == gf7(120) && combin::binomial<gf7>(7, 7) == gf7(1));
static_assert(combin::binomial<gf7>(7, 3) == gf7(0) && combin::binomial<gf7>(8, 1) == gf7(1));
// In ℤ/6ℤ: 20 = 2, 14 = 2, 52 = 4, 15 = 3, and the product of two nonzero numbers of objects may be zero.
static_assert(combin::binomial<z6>(6, 3) == z6(2) && combin::catalan<z6>(4) == z6(2) && combin::bell<z6>(5) == z6(4));
static_assert(combin::stirling_second<z6>(5, 2) == z6(3) && combin::binomial<z6>(6, 3) * combin::stirling_second<z6>(5, 2) == z6(0));
// In the fractions: the numbers themselves.
static_assert(combin::factorial<fraction>(10) == fraction(3628800) && combin::binomial<fraction>(30, 15) == fraction(155117520));
static_assert(combin::multinomial<fraction>({2, 3, 5}) == fraction(2520) && combin::subfactorial<fraction>(10) == fraction(1334961));
static_assert(combin::falling_factorial<fraction>(10, 3) == fraction(720) && combin::rising_factorial<fraction>(10, 3) == fraction(1320));
static_assert(combin::stirling_first<fraction>(10, 3) == fraction(1172700) && combin::stirling_second<fraction>(10, 3) == fraction(9330));
static_assert(combin::catalan<fraction>(15) == fraction(9694845) && combin::bell<fraction>(12) == fraction(4213597));

// The image of a natural number below 2^31 in each ring.
template <class R>
R image(std::uint64_t n);
template <>
gf7 image<gf7>(std::uint64_t n) { return gf7(static_cast<int>(n % 7)); }
template <>
z6 image<z6>(std::uint64_t n) { return z6(static_cast<int>(n % 6)); }
template <>
fraction image<fraction>(std::uint64_t n) { return fraction(static_cast<int>(n)); }

// Every function on the small arguments, against triangles built here with machine integers.
template <class R>
void against_triangles() {
    constexpr std::size_t rows = 13;
    std::uint64_t pascal[rows + 1][rows + 2] = {}, cycles[rows][rows + 1] = {}, blocks[rows][rows + 1] = {};
    pascal[0][0] = cycles[0][0] = blocks[0][0] = 1;
    for (std::size_t n = 1; n <= rows; ++n) {
        pascal[n][0] = 1;
        for (std::size_t k = 1; k <= n; ++k) pascal[n][k] = pascal[n - 1][k - 1] + pascal[n - 1][k];
    }
    for (std::size_t n = 1; n < rows; ++n) {
        for (std::size_t k = 1; k <= n; ++k) {
            cycles[n][k] = (n - 1) * cycles[n - 1][k] + cycles[n - 1][k - 1];
            blocks[n][k] = k * blocks[n - 1][k] + blocks[n - 1][k - 1];
        }
    }
    std::uint64_t factorial = 1, derangements = 1;
    for (std::size_t n = 0; n < rows; ++n) {
        if (n > 0) {
            factorial *= n;
            derangements = n * derangements + (n % 2 == 0 ? 1 : std::uint64_t(0) - 1);
        }
        std::uint64_t partitions = 0, falling = 1;
        for (std::size_t k = 0; k <= n + 1; ++k) {
            LEVER_TEST_CHECK(combin::binomial<R>(n, k) == image<R>(pascal[n][k]));
            LEVER_TEST_CHECK(combin::stirling_first<R>(n, k) == image<R>(cycles[n][k]));
            LEVER_TEST_CHECK(combin::stirling_second<R>(n, k) == image<R>(blocks[n][k]));
            LEVER_TEST_CHECK(combin::falling_factorial<R>(n, k) == image<R>(falling));
            LEVER_TEST_CHECK(n == 0 || k == 0 || k > 7 || combin::rising_factorial<R>(n, k) == combin::falling_factorial<R>(n + k - 1, k));
            LEVER_TEST_CHECK(k > n || combin::multinomial<R>({k, n - k}) == image<R>(pascal[n][k]));
            partitions += blocks[n][k];
            falling *= k < n ? n - k : 0;
        }
        LEVER_TEST_CHECK(combin::factorial<R>(n) == image<R>(factorial));
        LEVER_TEST_CHECK(combin::subfactorial<R>(n) == image<R>(derangements));
        LEVER_TEST_CHECK(combin::bell<R>(n) == image<R>(partitions));
        LEVER_TEST_CHECK(n > 6 || combin::catalan<R>(n) == image<R>(pascal[2 * n][n] - pascal[2 * n][n + 1]));
    }
}

} // namespace

int main() {
    against_triangles<gf7>();
    against_triangles<z6>();
    against_triangles<fraction>();
    return LEVER_TEST_RESULT();
}
