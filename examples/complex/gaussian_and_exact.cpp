// Complex numbers over a ring or a number type (docs/complex/README.md): ℚ(i) exact, the Gaussian
// integers, the finite field 𝔽₄₉, and complex<double> with each part correctly rounded. Built and run
// as the test example.complex.gaussian_and_exact; it returns nonzero if a result differs.

#include <lever/complex.hpp>
#include <lever/elementary/complex.hpp>
#include <lever/integer.hpp>
#include <lever/modular.hpp>
#include <lever/rational.hpp>

#include <cstdio>

int main() {
    using lever::complex;
    using lever::rational;
    int failures = 0;

    // ℚ(i), a field: exact division.
    complex<rational> const z{1, 2};
    failures += !(z * conj(z) == 5 && 1 / z == complex<rational>{rational(1, 5), rational(-2, 5)});

    // The Gaussian integers ℤ[i]: 5 = (2 + i)(2 − i) is not prime there; 3 + 4i has norm 25.
    using G = complex<lever::integer>;
    failures += !(G{2, 1} * G{2, -1} == 5 && norm(G{3, 4}) == 25);

    // 𝔽₇[i] = 𝔽₄₉ (7 ≡ 3 mod 4): every nonzero element has an inverse.
    using F49 = complex<lever::modular<7>>;
    static_assert(lever::field<F49>);
    failures += !(F49{2, 3} * (1 / F49{2, 3}) == 1);
    // 𝔽₅[i] is no field (5 ≡ 1 mod 4, −1 = 2²): (2 + i)(2 − i) = 5 = 0.
    static_assert(!lever::field<complex<lever::modular<5>>>);
    failures += !(complex<lever::modular<5>>{2, 1} * complex<lever::modular<5>>{2, -1} == 0);

    // complex<double>: each part of a product is the exact value rounded once. With a = 1 + 2⁻³⁰ and
    // c = 1 − 2⁻³⁰, the real part of (a + i)(c + i) is ac − 1 = −2⁻⁶⁰ exactly; the textbook formula
    // rounds ac to 1 first and gives 0.
    double const a = 1.0 + 0x1p-30, c = 1.0 - 0x1p-30;
    complex<double> const w = complex<double>{a, 1.0} * complex<double>{c, 1.0};
    std::printf("Re((a + i)(c + i)) = %a (the textbook formula: %a)\n", w.real(), a * c - 1.0);
    failures += !(w.real() == -0x1p-60 && w.imag() == a + c);

    // Functions (asked for with lever::approximate): e^(iπ) = −1, within the bound of exp; the branch
    // cut of log along the negative reals, its side named by the sign of the imaginary zero.
    complex<double> const euler = lever::exp(complex<double>{0.0, 0x1.921fb54442d18p+1}, lever::approximate);
    std::printf("e^(i pi) = %g %+gi\n", euler.real(), euler.imag());
    failures += !(euler.real() == -1.0 && euler.imag() < 1e-15);
    failures += !(lever::log(complex<double>{-1.0, -0.0}, lever::approximate).imag() == -0x1.921fb54442d18p+1);
    return failures;
}
