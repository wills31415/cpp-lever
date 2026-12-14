// lever::rational opts in to the fields, and its conformance suite holds on samples of every sign,
// zero, one, integers, and small and large numerators and denominators.
#include <lever/notions/algebra/conformance.hpp>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

namespace {

using lever::integer;
using lever::rational;

static_assert(lever::field<rational>);
static_assert(!lever::field<integer>); // ℤ is no field; ℚ, its field of fractions, is

// An integer of up to `words` words drawn from `state`, with runs of zero and all-ones words.
integer drawn_integer(std::uint64_t& state, std::uint64_t words) {
    auto const next = [&state] { return state = lever::mix(state, 1); };
    lever::big_integers::word_array digits(next() % (words + 1));
    for (auto& w : digits) {
        switch (next() % 4) {
        case 0: w = 0; break;
        case 1: w = ~std::uint64_t{0}; break;
        default: w = next(); break;
        }
    }
    return integer(integer::natural::from_words(std::move(digits)));
}

// Sample u (already spread by the suite): one case in eight each for 0, 1 and −1, one for a small
// fraction n/d (|n|, d < 8); otherwise up to 4 words over up to 3 (an integer when the denominator
// drawn is zero), with a sign.
rational sample_rational(std::uint64_t u) {
    switch (u % 8) {
    case 0: return 0;
    case 1: return 1;
    case 2: return -1;
    case 3: return rational(static_cast<int>(u / 8 % 15) - 7, static_cast<int>(u / 120 % 7) + 1);
    default: break;
    }
    std::uint64_t state = u;
    integer const p = drawn_integer(state, 4);
    integer q = drawn_integer(state, 3);
    if (q.is_zero()) {
        q = 1;
    }
    rational const x(p, q);
    return (lever::mix(state, 2) & 1) != 0 ? -x : x;
}

} // namespace

int main() {
    auto const report = lever::conformance::check_field<rational>(sample_rational, {.cases = 512});
    if (!report) {
        std::fprintf(stderr, "%s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == 512);
    return LEVER_TEST_RESULT();
}
