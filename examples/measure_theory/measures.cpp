// Measures on the line with exact masses (docs/measure_theory/README.md): Lebesgue's, Dirac's,
// their sums, restrictions and images.
// Built and run as the test example.measure_theory.measures; it returns nonzero if a result differs.

#include <lever/measure_theory.hpp>
#include <lever/rational.hpp>

#include <cstdio>

int main() {
    namespace meas = lever::measure_theory;
    namespace sets = lever::sets;
    using lever::rational;
    using I = sets::interval<rational>;
    int failures = 0;

    auto const lambda = meas::lebesgue<rational>;
    failures += !(lambda(I(0, rational(1, 3))) == rational(1, 3));      // the length
    failures += !(lambda(I(0, sets::infinity)) == sets::infinity);     // +∞

    // ½λ + δ₀: a mixture of a density and an atom.
    auto const mu = rational(1, 2) * lambda + meas::dirac(rational(0));
    failures += !(mu(I(0, 1)) == rational(3, 2));                      // ½ · 1 + 1
    failures += !(mu(I(sets::open(rational(0)), rational(1))) == rational(1, 2)); // the atom excluded

    // λ restricted to [0, 1]: a probability measure.
    auto const uniform = meas::restriction(lambda, I(0, 1));
    failures += !(meas::total_mass(uniform) == 1);

    // The image of λ by x ↦ 3x + 1: f#λ = λ / 3.
    auto const image = meas::pushforward(lambda, meas::affine_map<rational>(3, 1));
    failures += !(image(I(1, 4)) == 1);
    std::printf("measures checked: %s\n", failures == 0 ? "all" : "some differ");
    return failures;
}
