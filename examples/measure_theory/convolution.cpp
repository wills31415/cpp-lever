// The convolution (docs/measure_theory/README.md): the law of a sum of independent variables — two
// dice, two binomial laws, two geometric laws —, exactly, and a shift by a Dirac mass. Built and run as
// the test example.measure_theory.convolution; it returns nonzero if a result differs.

#include <lever/measure_theory>
#include <lever/probability>
#include <lever/rational>

#include <cstdint>
#include <cstdio>

int main() {
    namespace sets = lever::sets;
    namespace meas = lever::measure_theory;
    namespace laws = lever::probability::laws;
    using lever::rational;
    using counts = sets::interval<std::int64_t>;
    using mass = meas::extended_nonnegative<rational>;
    int failures = 0;

    // The sum of two dice: 7 is the likeliest, with 6 pairs of the 36.
    laws::discrete_uniform<rational> const die({.lower = 1, .upper = 6});
    auto const two_dice = meas::convolution(die, die);
    failures += !(two_dice(counts(7, 7)) == mass(rational(1, 6)) && two_dice(counts(10, sets::infinity)) == mass(rational(1, 6)));
    std::printf("the sum of two dice:");
    for (std::int64_t s = 2; s <= 12; ++s) {
        mass const m = two_dice(counts(s, s));
        std::printf(" %lld:%lld/36", static_cast<long long>(s), static_cast<long long>(static_cast<double>(m.value()) * 36 + 0.5));
    }
    std::printf("\n");

    // Two independent binomial laws of the same p: a binomial law. 20 fair coins give 10 heads with
    // probability C(20, 10) / 2^20.
    laws::binomial<rational> const ten({.trials = 10, .p = rational(1, 2)});
    auto const twenty = meas::convolution(ten, ten);
    failures += !(twenty(counts(10, 10)) == mass(rational(184756, 1048576)));

    // Two geometric laws: the failures before two successes. P(none) = p², P(at most 2) = 11/16.
    laws::geometric<rational> const g({.p = rational(1, 2)});
    auto const two_successes = meas::convolution(g, g);
    failures += !(two_successes(counts(0, 0)) == mass(rational(1, 4)) && two_successes(counts(-sets::infinity, 2)) == mass(rational(11, 16)));

    // On the line, a Dirac mass shifts: the uniform measure of [0, 1] moved by 1/2.
    auto const unit = meas::restriction(meas::lebesgue<rational>, sets::interval<rational>(0, 1));
    auto const moved = meas::convolution(unit, meas::dirac(rational(1, 2)));
    failures += !(moved(sets::interval<rational>(1, 2)) == mass(rational(1, 2)));

    std::printf("%s\n", failures == 0 ? "convolution: every result as expected" : "convolution: a result differs");
    return failures;
}
