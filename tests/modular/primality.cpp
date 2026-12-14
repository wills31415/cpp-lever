// lever::is_prime against SymPy's Baillie–PSW test (tools/references/modular.py): small numbers,
// Carmichael numbers, strong pseudoprimes to several bases, primes and products of primes near 2^32
// and 2^64, draws; at compile time as well.
#include <lever/notions/modular/prime.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstdint>
#include <cstdio>

namespace vectors = lever::test::modular_vectors;

static_assert(!lever::is_prime(0) && !lever::is_prime(1) && lever::is_prime(2) && lever::is_prime(37));
static_assert(lever::is_prime(41) && !lever::is_prime(561));                // 561 = 3 · 11 · 17
static_assert(!lever::is_prime(3825123056546413051u));                       // strong pseudoprime, bases 2–23
static_assert(lever::is_prime(18446744073709551557u) && !lever::is_prime(18446744073709551615u));

int main() {
    int cases = 0;
    for (auto const& c : vectors::primality_cases) {
        ++cases;
        if (lever::is_prime(c.n) != c.prime) {
            std::fprintf(stderr, "is_prime(%llu) should be %s\n", static_cast<unsigned long long>(c.n),
                         c.prime ? "true" : "false");
            ++lever::test::failures;
        }
    }
    std::printf("%d numbers\n", cases);
    return LEVER_TEST_RESULT();
}
