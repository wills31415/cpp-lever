// lever::modular<n> opts in to the fields when n is prime, to the commutative rings otherwise, and the
// conformance suites hold on samples of each: small and large moduli, below and above 2^32 (one-word
// and double-word products), the zero ring. Kⁿ over 𝔽ₚ is a vector space (S36: a construction of
// modules over a construction of rings).
#include <lever/notions/algebra/conformance.hpp>
#include <lever/linear_algebra>
#include <lever/modular>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <cstdint>
#include <cstdio>

namespace {

template <std::uint64_t n>
lever::modular<n> sample(std::uint64_t u) {
    switch (u % 8) {
    case 0: return 0;
    case 1: return 1;
    case 2: return -1;
    default: return u;
    }
}

void expect(lever::conformance::report const& report) {
    if (!report) {
        std::fprintf(stderr, "%s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
}

template <std::uint64_t p>
void field() {
    expect(lever::conformance::check_field<lever::modular<p>>(sample<p>, {.cases = 256}));
}

template <std::uint64_t n>
void ring() {
    expect(lever::conformance::check_commutative_ring<lever::modular<n>>(sample<n>, {.cases = 256}));
}

lever::vector<lever::modular<7>, 3> sample_vector(std::uint64_t u) {
    return {sample<7>(u), sample<7>(u >> 3), sample<7>(u >> 6)};
}

} // namespace

int main() {
    field<2>();
    field<7>();
    field<1'000'000'007>();
    field<(std::uint64_t{1} << 61) - 1>();
    field<18446744073709551557u>(); // 2^64 − 59
    ring<1>();
    ring<12>();
    ring<std::uint64_t{1} << 32>();
    ring<std::uint64_t{1} << 63>();
    ring<18446744073709551615u>();  // 2^64 − 1 = 3 · 5 · 17 · 257 · 641 · 65537 · 6700417
    expect(lever::conformance::check_vector_space<lever::vector<lever::modular<7>, 3>, lever::modular<7>>(
        sample_vector, sample<7>, {.cases = 256}));
    return LEVER_TEST_RESULT();
}
