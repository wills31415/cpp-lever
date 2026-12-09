// lever::complex<double> against exact fractions correctly rounded by CPython
// (tools/references/complex.py, charter §2.2): each part of z · w, z / w and |z|² bit for bit —
// cancellations, underflow into the subnormals, overflow, signed zeros; the exceptional values of
// C's Annex G; complex<float> against lever::rational rounded once.
#include <lever/complex.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

using C = lever::complex<double>;
namespace vectors = lever::test::complex_vectors;

double from(std::uint64_t b) { return std::bit_cast<double>(b); }
bool same(double x, std::uint64_t expected) { return std::bit_cast<std::uint64_t>(x) == expected; }

void check_vectors() {
    int index = 0;
    for (auto const& c : vectors::cases) {
        C const z{from(c.a), from(c.b)}, w{from(c.c), from(c.d)};
        C const p = z * w;
        if (!same(p.real(), c.product_re) || !same(p.imag(), c.product_im)) {
            std::fprintf(stderr, "case %d: product (%a, %a)\n", index, p.real(), p.imag());
            ++lever::test::failures;
        }
        if (c.divisible) {
            C const q = z / w;
            if (!same(q.real(), c.quotient_re) || !same(q.imag(), c.quotient_im)) {
                std::fprintf(stderr, "case %d: quotient (%a, %a)\n", index, q.real(), q.imag());
                ++lever::test::failures;
            }
        }
        if (!same(norm(z), c.norm)) {
            std::fprintf(stderr, "case %d: norm %a\n", index, norm(z));
            ++lever::test::failures;
        }
        ++index;
    }
    std::printf("%d vectors\n", index);
}

void check_exceptional() {
    double const inf = std::numeric_limits<double>::infinity();
    double const nan = std::numeric_limits<double>::quiet_NaN();
    auto const is_nan = [](double x) { return x != x; };
    // A nonzero number over zero is infinite (Annex G), 0/0 is NaN.
    C const q = C{1.0, 2.0} / C{0.0, 0.0};
    LEVER_TEST_CHECK(q.real() == inf && q.imag() == inf);
    C const zero_over_zero = C{0.0, 0.0} / C{0.0, 0.0};
    LEVER_TEST_CHECK(is_nan(zero_over_zero.real()) && is_nan(zero_over_zero.imag()));
    // An infinite number over a finite one is infinite; a finite one over an infinite one is zero.
    C const big = C{inf, 1.0} / C{2.0, 0.0};
    LEVER_TEST_CHECK(big.real() == inf);
    C const small = C{1.0, 2.0} / C{inf, 0.0};
    LEVER_TEST_CHECK(small.real() == 0.0 && small.imag() == 0.0);
    // Infinite or NaN parts: the textbook formula, NaN propagates.
    C const p = C{inf, 0.0} * C{1.0, 0.0};
    LEVER_TEST_CHECK(p.real() == inf);
    LEVER_TEST_CHECK(is_nan((C{nan, 1.0} * C{1.0, 1.0}).real()));
    LEVER_TEST_CHECK(norm(C{nan, inf}) == inf && is_nan(norm(C{nan, 1.0})));
}

// complex<float>: each part against the exact value rounded once by lever::rational.
void check_float() {
    using F = lever::complex<float>;
    using lever::rational;
    float const values[] = {0.1f, -0.3f, 1e-30f, 3e30f, 1.17549435e-38f, 7.0f, -2.5e-20f, 1e20f};
    int checked = 0;
    for (float const a : values) {
        for (float const b : values) {
            for (float const c : values) {
                float const d = values[(checked * 3 + 1) % 8];
                F const z{a, b}, w{c, d};
                rational const ra(a), rb(b), rc(c), rd(d);
                F const p = z * w;
                LEVER_TEST_CHECK(p.real() == static_cast<float>(ra * rc - rb * rd));
                LEVER_TEST_CHECK(p.imag() == static_cast<float>(ra * rd + rb * rc));
                F const q = z / w;
                rational const n = rc * rc + rd * rd;
                LEVER_TEST_CHECK(q.real() == static_cast<float>((ra * rc + rb * rd) / n));
                LEVER_TEST_CHECK(q.imag() == static_cast<float>((rb * rc - ra * rd) / n));
                ++checked;
            }
        }
    }
}

} // namespace

int main() {
    check_vectors();
    check_exceptional();
    check_float();
    return LEVER_TEST_RESULT();
}
