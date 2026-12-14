// Every operation of lever::modular<n> against the reference vectors of Python's int
// (tools/references/modular.py, charter §2.2), for each modulus of the vectors: sums, differences,
// products, units and inverses, powers of every sign, and the residues of machine and big integers.
#include <lever/notions/big_integers/text.hpp>
#include <lever/modular>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <utility>

namespace {

using lever::integer;
namespace vectors = lever::test::modular_vectors;

// A signed hexadecimal vector ("-1f").
integer parse(std::string_view text) {
    bool const negative = !text.empty() && text.front() == '-';
    if (negative) {
        text.remove_prefix(1);
    }
    auto const magnitude = lever::big_integers::from_hex(text);
    if (!magnitude) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(text.size()), text.data());
        ++lever::test::failures;
        return integer();
    }
    integer const m(*magnitude);
    return negative ? -m : m;
}

template <std::uint64_t n>
bool raises_outside_domain(lever::modular<n> const& a) {
    try {
        static_cast<void>(inverse(a));
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

template <std::uint64_t n>
int check_modulus() {
    using M = lever::modular<n>;
    int cases = 0;
    for (auto const& c : vectors::arithmetic_cases) {
        if (c.n != n) {
            continue;
        }
        ++cases;
        M const a = c.a, b = c.b;
        LEVER_TEST_CHECK(a.value() == c.a && b.value() == c.b);
        LEVER_TEST_CHECK((a + b).value() == c.sum);
        LEVER_TEST_CHECK((a - b).value() == c.difference);
        LEVER_TEST_CHECK((a * b).value() == c.product);
        LEVER_TEST_CHECK((-a + a) == 0 && (a - b) == a + (-b));
        M x = a;
        x += b;
        LEVER_TEST_CHECK(x.value() == c.sum);
        x = a;
        x -= b;
        LEVER_TEST_CHECK(x.value() == c.difference);
        x = a;
        x *= b;
        LEVER_TEST_CHECK(x.value() == c.product);
        LEVER_TEST_CHECK(is_unit(a) == c.unit);
        if (c.unit) {
            LEVER_TEST_CHECK(inverse(a).value() == c.inverse);
        } else {
            LEVER_TEST_CHECK(raises_outside_domain(a));
        }
        LEVER_TEST_CHECK(pow(a, c.k).value() == c.power);
        if constexpr (lever::is_prime(n)) {
            if (b != 0) {
                LEVER_TEST_CHECK((a / b) * b == a);
            }
        }
    }
    for (auto const& c : vectors::reduction_cases) {
        if (c.n != n) {
            continue;
        }
        ++cases;
        integer const value = parse(c.value);
        LEVER_TEST_CHECK(M(value).value() == c.residue);
    }
    if (cases == 0) {
        std::fprintf(stderr, "no vector for the modulus %llu\n", static_cast<unsigned long long>(n));
        ++lever::test::failures;
    }
    return cases;
}

template <std::size_t... i>
int check_moduli(std::index_sequence<i...>) {
    return (check_modulus<vectors::moduli[i]>() + ...);
}

// The residues of machine integers, of every width and sign, including the extremes.
template <std::uint64_t n>
void check_machine() {
    using M = lever::modular<n>;
    LEVER_TEST_CHECK(M(INT64_MIN) == M(integer(INT64_MIN)));
    LEVER_TEST_CHECK(M(INT64_MAX) == M(integer(INT64_MAX)));
    LEVER_TEST_CHECK(M(UINT64_MAX) == M(integer(UINT64_MAX)));
    LEVER_TEST_CHECK(M(std::int8_t{-128}) == M(-128) && M(std::uint16_t{65535}) == M(65535));
    LEVER_TEST_CHECK(M(-1).value() == n - 1 || n == 1);
    LEVER_TEST_CHECK(pow(M(-1), INT64_MIN) == 1);
}

// What the type promises at compile time.
static_assert(lever::field<lever::modular<2>> && lever::field<lever::modular<7>>);
static_assert(lever::field<lever::modular<18446744073709551557u>>); // 2^64 − 59
static_assert(!lever::field<lever::modular<1>> && lever::commutative_ring<lever::modular<1>>);
static_assert(!lever::field<lever::modular<12>> && lever::commutative_ring<lever::modular<12>>);
static_assert(!lever::field<lever::modular<3825123056546413051u>>); // a strong pseudoprime
template <class M>
concept divisible = requires(M a) { a / a; };
static_assert(divisible<lever::modular<7>> && !divisible<lever::modular<12>>);
static_assert(!std::totally_ordered<lever::modular<7>>); // ℤ/nℤ is not ordered
static_assert(sizeof(lever::modular<7>) == sizeof(std::uint64_t));

constexpr bool compile_time() {
    lever::modular<7> const a = 3, b = 5;
    lever::modular<18446744073709551557u> const big = -2;
    return a * b == 1 && 1 / a == 5 && pow(a, 6) == 1 && pow(a, -1) == 5 && big * big == 4 &&
           inverse(big) * big == 1 && lever::modular<1>(5) == 0 && is_unit(lever::modular<1>(0));
}
static_assert(compile_time());

} // namespace

int main() {
    int const cases = check_moduli(std::make_index_sequence<std::size(vectors::moduli)>{});
    check_machine<1>();
    check_machine<7>();
    check_machine<(std::uint64_t{1} << 32) + 15>();
    check_machine<18446744073709551615u>();
    std::printf("%d vectors\n", cases);
    return LEVER_TEST_RESULT();
}
