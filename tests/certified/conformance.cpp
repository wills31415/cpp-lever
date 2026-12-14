// lever::certified<F> does not adhere to the field structure (x − x is not 0, its equality is
// three-valued: design/decisions.md S14), but it encloses the field ℝ: every axiom of a field,
// evaluated on enclosures, is never refuted (the verdict "certified" of charter §2.2). The check is
// itself checked: it refutes a type whose operations round to nearest and claim decided equalities.
#include <lever/notions/algebra/conformance.hpp>
#include <lever/certified>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "check.hpp"

#include <concepts>
#include <cstdint>
#include <cstdio>
#include <string>

namespace {

using lever::certified;
using lever::rational;

static_assert(!lever::field<certified<double>> && !lever::adheres_to<certified<double>, lever::structures::ring>);
static_assert(!std::equality_comparable<certified<double>>); // its == says undecided, not false
static_assert(lever::conformance::enclosure_syntax<certified<double>> && lever::conformance::enclosure_syntax<certified<float>>);

// Sample u: a small integer, a small fraction (enclosed), a drawn enclosure, or a computed one
// (√ of a fraction, a sum of fractions), so that points, neighbours and wider enclosures meet.
template <class F>
certified<F> sample(std::uint64_t u) {
    auto const small = [&](std::uint64_t k) { return static_cast<int>(lever::mix(u, k) % 41) - 20; };
    switch (u % 6) {
    case 0: return certified<F>(small(1));
    case 1: {
        int const d = small(2);
        return rational(small(1), d == 0 ? 7 : d);
    }
    case 2:
    case 3: return lever::test::drawn_enclosure<F>(lever::mix(u, 3));
    case 4: return sqrt(certified<F>(rational(static_cast<int>(lever::mix(u, 4) % 1000), 7)));
    default: return certified<F>(rational(small(5), 3)) + certified<F>(rational(small(6), 11)) * rational(1, 13);
    }
}

// A point rounded to nearest that claims its equalities decided: the arithmetic of double, dressed
// as an enclosure. Associativity fails on it, and the suite must say so.
struct rounded_point {
    double v = 0;
    constexpr rounded_point() = default;
    constexpr rounded_point(int n) : v(n) {}
    explicit constexpr rounded_point(double x) : v(x) {}
    friend constexpr rounded_point operator+(rounded_point a, rounded_point b) { return rounded_point(a.v + b.v); }
    friend constexpr rounded_point operator-(rounded_point a, rounded_point b) { return rounded_point(a.v - b.v); }
    friend constexpr rounded_point operator*(rounded_point a, rounded_point b) { return rounded_point(a.v * b.v); }
    friend constexpr rounded_point operator/(rounded_point a, rounded_point b) { return rounded_point(a.v / b.v); }
    constexpr rounded_point operator-() const { return rounded_point(-v); }
    friend constexpr lever::tribool operator==(rounded_point a, rounded_point b) { return a.v == b.v; }
};

rounded_point sample_point(std::uint64_t u) {
    return rounded_point(static_cast<double>(lever::mix(u, 1) % 1000000) / 7.0);
}

} // namespace

int main() {
    auto const doubles = lever::conformance::check_encloses_field<certified<double>>(sample<double>, {.cases = 1024});
    if (!doubles) {
        std::fprintf(stderr, "certified<double>: %s\n", lever::test::failure(doubles).c_str());
    }
    LEVER_TEST_CHECK(doubles.passed && doubles.cases == 1024);
    auto const floats = lever::conformance::check_encloses_field<certified<float>>(sample<float>, {.cases = 1024});
    if (!floats) {
        std::fprintf(stderr, "certified<float>: %s\n", lever::test::failure(floats).c_str());
    }
    LEVER_TEST_CHECK(floats.passed && floats.cases == 1024);

    // The check refutes rounding to nearest, and names the axiom.
    auto const points = lever::conformance::check_encloses_field<rounded_point>(sample_point, {.cases = 1024});
    LEVER_TEST_CHECK(!points.passed && lever::test::failure(points).find("fails for the samples of indices") != std::string::npos);
    return LEVER_TEST_RESULT();
}
