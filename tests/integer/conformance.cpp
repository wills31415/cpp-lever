// lever::integer opts in to the commutative rings, and its conformance suite holds on samples of
// every sign, zero, one and magnitudes of several words.
#include <lever/notions/algebra/conformance.hpp>
#include <lever/integer>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

namespace {

using lever::integer;

static_assert(lever::commutative_ring<integer>);
static_assert(!lever::field<integer>); // 2 has no inverse in ℤ

// Sample u (already spread by the suite): one case in eight each for 0, 1 and −1; otherwise up to
// 5 words, with runs of zero and all-ones words, and a sign.
integer sample(std::uint64_t u) {
    switch (u % 8) {
    case 0: return 0;
    case 1: return 1;
    case 2: return -1;
    default: break;
    }
    std::uint64_t state = u;
    auto const next = [&state] { return state = lever::mix(state, 1); };
    lever::big_integers::word_array words(next() % 6);
    for (auto& w : words) {
        switch (next() % 4) {
        case 0: w = 0; break;
        case 1: w = ~std::uint64_t{0}; break;
        default: w = next(); break;
        }
    }
    integer const n(integer::natural::from_words(std::move(words)));
    return (next() & 1) != 0 ? -n : n;
}

} // namespace

int main() {
    auto const report = lever::conformance::check_commutative_ring<integer>(sample, {.cases = 512});
    if (!report) {
        std::fprintf(stderr, "%s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == 512);
    return LEVER_TEST_RESULT();
}
