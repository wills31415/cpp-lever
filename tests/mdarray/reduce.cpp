// Reductions (design/decisions.md S19): values, the order of the terms (row-major whatever the
// layout, fused or not), the error bound of the pairwise sum against exact rationals, NaN.
#include <lever/mdarray.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace {

using D1 = lever::dims<1>;
using D2 = lever::dims<2>;
using V = lever::mdarray<double, D1>;

constexpr bool basics() {
    lever::mdarray<int, lever::extents<std::size_t, 2, 3>> const a{{1, 2, 3}, {4, 5, 6}};
    if (lever::sum(a) != 21 || lever::prod(a) != 720 || lever::min(a) != 1 || lever::max(a) != 6) return false;
    if (lever::sum(a * a) != 91 || lever::max(-a) != -1) return false;
    V const empty;
    return lever::sum(empty) == 0 && lever::prod(empty) == 1;
}
static_assert(basics());

// A deterministic stream of doubles of mixed signs and magnitudes (SplitMix64).
struct stream {
    std::uint64_t state;
    std::uint64_t next() {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    double value() {
        std::uint64_t const bits = next();
        double const mantissa = static_cast<double>(bits >> 11) / 9007199254740992.0; // [0, 1)
        int const scale = static_cast<int>((bits >> 3) % 40) - 20;
        double x = mantissa;
        for (int k = 0; k < (scale < 0 ? -scale : scale); ++k) x = scale < 0 ? x / 2 : x * 2;
        return (bits & 1) ? -x : x;
    }
};

V values(std::size_t n, std::uint64_t seed) {
    stream s{seed};
    V a(n);
    for (std::size_t k = 0; k < n; ++k) a[k] = s.value();
    return a;
}

// |sum − Σ| ≤ (32 + ⌈log₂ n⌉) u Σ|xᵢ|, u = 2⁻⁵³: a leaf adds at most 16 + 3 + 7 terms in a chain,
// and each level of the tree one rounding (Higham, 2nd ed., §4.2), compared exactly.
void error_bound() {
    for (std::size_t n : {1u, 2u, 7u, 8u, 9u, 15u, 16u, 17u, 127u, 128u, 129u, 255u, 1000u, 4097u, 20000u}) {
        V const a = values(n, 0x5eed + n);
        lever::rational exact(0), magnitude(0);
        for (double x : a) {
            exact += lever::rational(x);
            magnitude += lever::rational(x < 0 ? -x : x);
        }
        int depth = 0;
        while ((std::size_t{1} << depth) < n) ++depth;
        lever::rational const bound = magnitude * (32 + depth) / lever::pow(lever::rational(2), 53);
        lever::rational const error = abs(lever::rational(lever::sum(a)) - exact);
        LEVER_TEST_CHECK(error <= bound);
    }
}

// The order is row-major whatever the layout, and a fused expression sums the same terms in the
// same order as the array it would compute: the same bits.
void order() {
    std::size_t const m = 37, n = 53;
    V const flat = values(m * n, 7);
    lever::mdarray<double, D2> right(m, n);
    lever::mdarray<double, D2, lever::layout_left> left(m, n);
    for (std::size_t i = 0; i < m; ++i)
        for (std::size_t j = 0; j < n; ++j) right[i, j] = left[i, j] = flat[i * n + j];
    double const s = lever::sum(right);
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(s) == std::bit_cast<std::uint64_t>(lever::sum(left)));
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(s) == std::bit_cast<std::uint64_t>(lever::sum(flat)));
    lever::mdarray_view<double const, D2, lever::layout_left> const transposed(right.data(), n, m);
    lever::mdarray<double, D2> const t(transposed);
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(lever::sum(transposed)) == std::bit_cast<std::uint64_t>(lever::sum(t)));
    V const y = values(m * n, 8);
    V const product = flat * y;
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(lever::sum(flat * y)) ==
                     std::bit_cast<std::uint64_t>(lever::sum(product)));
}

// R2 by construction: the leaves of the tree, computed in any order and combined by the tree, give
// the bits of the sum, for every n.
void leaves() {
    V const a = values(5000, 11);
    auto const x = [&](std::size_t k) { return a[k]; };
    for (std::size_t n = 1; n <= a.size(); n += (n < 300 ? 1 : 97)) {
        std::vector<std::size_t> begins, ends;
        lever::detail::md::pairwise_leaves(0, n, [&](std::size_t b, std::size_t e) {
            begins.push_back(b);
            ends.push_back(e);
        });
        std::vector<double> partial(begins.size());
        for (std::size_t k = begins.size(); k-- > 0;) // backwards: the order does not matter
            partial[k] = lever::detail::md::pairwise<double>(x, begins[k], ends[k], lever::detail::md::add_op{});
        std::size_t next = 0;
        double const combined =
            lever::detail::md::pairwise_combine(0, n, partial.data(), next, lever::detail::md::add_op{});
        double const direct = lever::detail::md::pairwise<double>(x, 0, n, lever::detail::md::add_op{});
        LEVER_TEST_CHECK(next == partial.size());
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(combined) == std::bit_cast<std::uint64_t>(direct));
        for (std::size_t k = 0; k < begins.size(); ++k) LEVER_TEST_CHECK(ends[k] - begins[k] <= 128);
    }
}

void special_values() {
    V a{};
    a = V(D1(4), 1.0);
    a[2] = std::numeric_limits<double>::quiet_NaN();
    double const mn = lever::min(a), mx = lever::max(a);
    LEVER_TEST_CHECK(mn != mn && mx != mx);
    V b(D1(1), -0.0);
    LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(lever::sum(b)) == std::bit_cast<std::uint64_t>(-0.0));
    // Exact sums are exact: integers, and rationals.
    V c(1000);
    for (std::size_t k = 0; k < 1000; ++k) c[k] = static_cast<double>(k);
    LEVER_TEST_CHECK(lever::sum(c) == 499500.0);
    lever::mdarray<lever::rational, D1> q(300);
    for (std::size_t k = 0; k < 300; ++k) q[k] = lever::rational(1, static_cast<long>((k + 1) * (k + 2)));
    LEVER_TEST_CHECK(lever::sum(q) == lever::rational(300, 301)); // telescoping
    LEVER_TEST_CHECK(lever::min(q) == lever::rational(1, 300 * 301) && lever::max(q) == lever::rational(1, 2));
}

} // namespace

int main() {
    LEVER_TEST_CHECK(basics());
    error_bound();
    order();
    leaves();
    special_values();
    return LEVER_TEST_RESULT();
}
