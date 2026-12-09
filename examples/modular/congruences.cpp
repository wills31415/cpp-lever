// Modular arithmetic (docs/modular/README.md): ℤ/nℤ, the prime fields, and the Chinese remainders.
// Built and run as the test example.modular.congruences; it returns nonzero if a result differs.

#include <lever/modular.hpp>

#include <cstdint>
#include <cstdio>

int main() {
    int failures = 0;

    // 𝔽₇, a field: every nonzero residue has an inverse, and a^6 = 1 (Fermat's little theorem).
    using F7 = lever::modular<7>;
    for (int a = 1; a < 7; ++a) {
        failures += !(pow(F7(a), 6) == 1 && F7(a) * (1 / F7(a)) == 1);
    }

    // ℤ/12ℤ, a ring: −1 is 11; 5 is a unit (5 · 5 = 25 = 1), 4 is not (it shares 2 with 12).
    using Z12 = lever::modular<12>;
    failures += !(Z12(-1).value() == 11 && inverse(Z12(5)) == 5 && !is_unit(Z12(4)));
    try {
        static_cast<void>(inverse(Z12(4)));
        failures += 1; // not reached
    } catch (lever::outside_domain const& e) {
        std::printf("inverse(4 mod 12): %s\n", e.what());
    }

    // The largest prime below 2^64: products of residues on 128 bits, exact.
    constexpr std::uint64_t p = 18446744073709551557u; // 2^64 − 59
    static_assert(lever::is_prime(p));
    using Fp = lever::modular<p>;
    Fp const x = 1234567890123456789u;
    failures += !(pow(x, p - 1) == 1 && x * inverse(x) == 1 && pow(x, -3) * pow(x, 3) == 1);

    // A big integer has its residue: 10^30 mod 1 000 000 007.
    lever::integer const big = pow(lever::integer(10), 30);
    std::printf("10^30 mod 1000000007 = %llu\n",
                static_cast<unsigned long long>(lever::modular<1'000'000'007>(big).value()));
    failures += lever::modular<1'000'000'007>(big) != pow(lever::modular<1'000'000'007>(10), 30);

    // The Chinese remainders: x ≡ 2 (mod 3), x ≡ 3 (mod 5), x ≡ 2 (mod 7) gives x ≡ 23 (mod 105).
    auto const solution = lever::crt({{2, 3}, {3, 5}, {2, 7}});
    failures += !(solution && solution->residue == 23 && solution->modulus == 105);
    // Moduli that are not coprime: a solution modulo their lcm, or none.
    failures += !(lever::crt({{3, 4}, {5, 6}}) == lever::congruence{11, 12});
    failures += lever::crt({{1, 4}, {2, 6}}).has_value(); // x odd and x even
    return failures;
}
