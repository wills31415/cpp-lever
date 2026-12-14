// The fast path of complex<double>'s product, quotient and norm (issue #105, design/decisions.md S45)
// against the exact value computed here with lever::rational and rounded once: the same bits on
// random operands over the whole exponent range, on cancellations, and on quotients exactly at or
// within 2⁻¹⁰⁰ of a midpoint between two doubles that the double-double division cannot compute
// exactly — where the fast path must hand over to the exact one —, subnormal results included.
// Exactly zero parts are checked for being zero (their sign: floating.cpp).
#include <lever/complex>
#include <lever/integer>
#include <lever/rational>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>

namespace {

using C = lever::complex<double>;
using lever::integer;
using lever::rational;

// xoshiro-like 64-bit mixing, fixed seed: the same operands on every platform.
struct source {
    std::uint64_t state;
    std::uint64_t next() {
        std::uint64_t z = (state += 0x9e3779b97f4a7c15u);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
        return z ^ (z >> 31);
    }
    double unit() { return static_cast<double>(next() >> 11) * 0x1p-53; } // [0, 1)
    double sign() { return (next() & 1) != 0 ? -1.0 : 1.0; }
    // A random double with exponent in [lo, hi] and a random significand.
    double spread(int lo, int hi) {
        int const e = lo + static_cast<int>(next() % static_cast<std::uint64_t>(hi - lo + 1));
        return sign() * (1.0 + unit()) * lever::floating_point_arithmetic::detail::two_to<double>(e);
    }
};

// The decision of the fast path: every real in [q + ρ − δ, q + ρ + δ] rounds to q. Around 1.5 the
// midpoints are 1.5 ± 2⁻⁵³; around 1.0, a power of two, 1 + 2⁻⁵³ above and 1 − 2⁻⁵⁴ below.
namespace fast = lever::detail::complex_numbers::fast;
static_assert(fast::rounds_to(1.5, 0.0, 0.0) && fast::rounds_to(1.5, 0x1p-60, 0x1p-70));
static_assert(!fast::rounds_to(1.5, 0x1p-53, 0.0) && !fast::rounds_to(1.5, -0x1p-53, 0.0)); // at a midpoint
static_assert(fast::rounds_to(1.5, 0x1p-53 - 0x1p-80, 0x1p-82) && !fast::rounds_to(1.5, 0x1p-53 - 0x1p-80, 0x1p-79));
static_assert(fast::rounds_to(1.5, -0x1p-53 + 0x1p-80, 0x1p-82) && !fast::rounds_to(1.5, -0x1p-53 + 0x1p-80, 0x1p-79));
static_assert(fast::rounds_to(1.0, 0x1p-53 - 0x1p-80, 0x1p-82));                              // above: the wide gap
static_assert(!fast::rounds_to(1.0, -0x1p-54, 0.0) && fast::rounds_to(1.0, -0x1p-54 + 0x1p-80, 0x1p-82)); // below: narrow
static_assert(!fast::rounds_to(1.0, -0x1p-53 + 0x1p-80, 0x1p-82));                            // beyond the lower midpoint
static_assert(!fast::rounds_to(-1.0, 0x1p-54, 0.0) && fast::rounds_to(-1.0, -0x1p-53 + 0x1p-80, 0x1p-82)); // signs mirrored

double rounded(rational const& x) { return static_cast<double>(x); }

bool same(double x, double expected) {
    if (expected == 0.0) {
        return x == 0.0;
    }
    return std::bit_cast<std::uint64_t>(x) == std::bit_cast<std::uint64_t>(expected);
}

int checked = 0;

void check(C const& z, C const& w, char const* what) {
    rational const a(z.real()), b(z.imag()), c(w.real()), d(w.imag());
    C const p = z * w;
    double const p_re = rounded(a * c - b * d), p_im = rounded(a * d + b * c);
    if (!same(p.real(), p_re) || !same(p.imag(), p_im)) {
        std::fprintf(stderr, "%s: (%a, %a) * (%a, %a) = (%a, %a), expected (%a, %a)\n", what, z.real(), z.imag(),
                     w.real(), w.imag(), p.real(), p.imag(), p_re, p_im);
        ++lever::test::failures;
    }
    if (!(c == 0 && d == 0)) {
        rational const n = c * c + d * d;
        C const q = z / w;
        double const q_re = rounded((a * c + b * d) / n), q_im = rounded((b * c - a * d) / n);
        if (!same(q.real(), q_re) || !same(q.imag(), q_im)) {
            std::fprintf(stderr, "%s: (%a, %a) / (%a, %a) = (%a, %a), expected (%a, %a)\n", what, z.real(), z.imag(),
                         w.real(), w.imag(), q.real(), q.imag(), q_re, q_im);
            ++lever::test::failures;
        }
    }
    double const expected_norm = rounded(a * a + b * b);
    if (!same(norm(z), expected_norm)) {
        std::fprintf(stderr, "%s: norm(%a, %a) = %a, expected %a\n", what, z.real(), z.imag(), norm(z), expected_norm);
        ++lever::test::failures;
    }
    ++checked;
}

} // namespace

int main() {
    source g{2026'12'11};

    // Ordinary operands, then the whole exponent range (results may overflow or be subnormal).
    for (int i = 0; i < 1000; ++i) {
        check(C{g.sign() * g.unit(), g.sign() * g.unit()}, C{g.sign() * g.unit(), g.sign() * g.unit()}, "uniform");
    }
    for (int i = 0; i < 1000; ++i) {
        check(C{g.spread(-1074 + 53, 1023), g.spread(-1074 + 53, 1023)}, C{g.spread(-1074 + 53, 1023), g.spread(-1074 + 53, 1023)},
              "exponents");
    }
    // Parts far apart in magnitude within an operand (the scaling of the quotient).
    for (int i = 0; i < 500; ++i) {
        check(C{g.spread(-20, 20), g.spread(-900, 900)}, C{g.spread(-900, 900), g.spread(-20, 20)}, "apart");
    }

    // Cancellations: a·c ≈ −b·d, so the real part of the quotient (and the product's) is tiny.
    for (int i = 0; i < 500; ++i) {
        double const c = g.spread(-30, 30), d = g.spread(-30, 30), a = g.spread(-30, 30);
        double const b = -a * c / d;                     // ac + bd ≈ 0
        check(C{a, b}, C{c, d}, "cancellation");
        check(C{a, b}, C{c, -d}, "cancellation");        // ac − b(−d)... the product's real part
    }

    // Quotients at a midpoint or within 1/D of one, D up to 2⁴⁶ (2⁻¹⁰⁰ relative): w = 1 + d·i,
    // D = 1 + d², M an odd integer of 54 bits (a midpoint between two doubles), b ≈ D·M/d a double and
    // a = D·M + t − b·d a small integer, so that Re(z / w) = (a + b·d)/D = M + t/D exactly, which the
    // double-double division cannot compute exactly (D is no power of two). Scaled by 2^±700 too.
    for (int i = 0; i < 600; ++i) {
        integer const d(static_cast<std::int64_t>(1 + (g.next() >> (64 - 23 + (i % 20)))));
        integer const big_d = 1 + d * d;
        integer const m = integer(static_cast<std::int64_t>((g.next() >> 11) | (std::uint64_t{1} << 53) | 1)); // [2⁵³, 2⁵⁴), odd
        double const b = static_cast<double>(rational(big_d * m, d));
        for (int const t : {0, 1, -1}) {
            rational const a_exact = rational(big_d * m + t) - rational(b) * rational(d);
            double const a = static_cast<double>(a_exact);
            if (rational(a) != a_exact) {
                continue; // a not a double: no exact construction for this draw
            }
            double const dd = static_cast<double>(d);
            for (int const e : {0, 700, -700}) {
                double const s = lever::floating_point_arithmetic::detail::two_to<double>(e);
                check(C{a * s, b * s}, C{1.0, dd}, "near a midpoint");
            }
        }
    }

    // Exactly at a midpoint, and within 2⁻¹⁰⁰ of one: with w = 1 + i, (z · w).re = a − b and
    // (z / w).re = (a + b)/2, which are midpoints when b is an odd multiple of half an ulp of a; scaled
    // into the subnormals too. The fast path cannot decide these: the exact path must.
    for (int i = 0; i < 60; ++i) {
        double const a = 1.0 + g.unit();
        double const half_ulp = 0x1p-53;
        double const k = static_cast<double>(2 * (g.next() % 1000) + 1);
        for (double const nudge : {0.0, 0x1p-100, -0x1p-100}) {
            double const b = k * half_ulp + nudge;
            for (int const e : {0, 600, -600, -1030, -1060}) {
                double const s = lever::floating_point_arithmetic::detail::two_to<double>(e < -1022 ? -1022 : e) * (e < -1022 ? lever::floating_point_arithmetic::detail::two_to<double>(e + 1022) : 1.0);
                check(C{a * s, b * s}, C{1.0, 1.0}, "midpoint");
                check(C{a * s, b * s}, C{2.0, -2.0}, "midpoint");
                check(C{b * s, a * s}, C{0.5, 0.5}, "midpoint");
            }
        }
    }

    std::printf("%d operand pairs, each product, quotient and norm against the exact value\n", checked);
    return LEVER_TEST_RESULT();
}
