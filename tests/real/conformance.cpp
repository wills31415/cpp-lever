// lever::real does not adhere to the field structure: ℝ is a field, and real computes in it exactly,
// but its equality is not decidable (a three-valued ==, design/decisions.md S17), so the type is not
// std::regular and cannot satisfy the concept honestly. What it guarantees is the verdict "certified"
// of charter §2.2, checked by lever::conformance::check_encloses_field (S14): no axiom of a field is
// ever refuted, its two sides being enclosures of the same real number at every level.
#include <lever/notions/algebra/conformance.hpp>
#include <lever/real>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <concepts>
#include <cstdint>
#include <cstdio>

namespace {

using lever::rational;
using lever::real;

static_assert(!lever::field<real> && !lever::adheres_to<real, lever::structures::ring>);
static_assert(!std::equality_comparable<real>); // its == says undecided, not false
static_assert(lever::conformance::enclosure_syntax<real>);

// Sample u: a small integer, a fraction, a double, a square root, or π times a fraction, so that
// exact balls and rounded ones meet.
real sample(std::uint64_t u) {
    auto const small = [&](std::uint64_t k) { return static_cast<int>(lever::mix(u, k) % 41) - 20; };
    switch (u % 5) {
    case 0: return small(1);
    case 1: {
        int const d = small(2);
        return rational(small(1), d == 0 ? 7 : d);
    }
    case 2: return real(static_cast<double>(lever::mix(u, 3) % 1000000) / 1024.0);
    case 3: return sqrt(real(rational(static_cast<int>(lever::mix(u, 4) % 1000), 7)));
    default: return lever::numbers::pi_v<real> * rational(small(5), 3);
    }
}

} // namespace

int main() {
    auto const report = lever::conformance::check_encloses_field<real>(sample, {.cases = 48});
    if (!report) {
        std::fprintf(stderr, "real: %s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == 48);
    return LEVER_TEST_RESULT();
}
