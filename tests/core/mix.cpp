// lever::mix depends on (seed, index) only, and spreads its values.
#include <lever/notions/core/mix.hpp>

#include "../support/check.hpp"

#include <bit>
#include <set>

static_assert(lever::mix(0, 0) == lever::mix(0, 0));
static_assert(lever::mix(0, 0) != lever::mix(0, 1) && lever::mix(0, 0) != lever::mix(1, 0));

int main() {
    // Reference values: SplitMix64 from state 0 gives 0xE220A8397B1DCDAF first (Vigna's reference
    // implementation, splitmix64.c).
    LEVER_TEST_CHECK(lever::mix(0, 0) == 0xE220A8397B1DCDAFull);
    std::set<std::uint64_t> seen;
    int ones = 0;
    for (std::uint64_t i = 0; i < 1000; ++i) {
        seen.insert(lever::mix(42, i));
        ones += std::popcount(lever::mix(42, i));
    }
    LEVER_TEST_CHECK(seen.size() == 1000);
    LEVER_TEST_CHECK(ones > 31000 && ones < 33000); // about half of 64 000 bits
    return LEVER_TEST_RESULT();
}
