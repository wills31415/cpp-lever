// The generators against the reference vectors (tools/references/generators.py: NumPy, and the
// published algorithms checked over GF(2)), at run time and in constant evaluation; then their
// properties: seek and discard against stepping, substreams independent of the position, the
// standard's concept, equality.
#include <lever/generators.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstddef>
#include <cstdint>
#include <random>

namespace {

namespace vectors = lever::test::generator_vectors;
using lever::generators::pcg64;
using lever::generators::philox4x64;
using lever::generators::philox_counter;
using lever::generators::philox_key;
using lever::generators::splitmix64;
using lever::generators::uint128;
using lever::generators::xoshiro256pp;

template <class G, std::size_t n>
constexpr bool gives(G g, std::uint64_t const (&expected)[n]) {
    for (std::uint64_t const word : expected) {
        if (g() != word) {
            return false;
        }
    }
    return true;
}

constexpr uint128 pair(std::uint64_t const (&words)[2]) { return {words[0], words[1]}; }

constexpr pcg64 numpy_pcg64() { return pcg64::from_state(pair(vectors::pcg64_state), pair(vectors::pcg64_increment)); }

constexpr philox_key reference_key{{vectors::philox_key[0], vectors::philox_key[1]}};

// Every generator satisfies both concepts: LEVER's and the standard's.
static_assert(lever::generators::bit_generator<splitmix64> && std::uniform_random_bit_generator<splitmix64>);
static_assert(lever::generators::bit_generator<xoshiro256pp> && std::uniform_random_bit_generator<xoshiro256pp>);
static_assert(lever::generators::bit_generator<pcg64> && std::uniform_random_bit_generator<pcg64>);
static_assert(lever::generators::bit_generator<philox4x64> && std::uniform_random_bit_generator<philox4x64>);
static_assert(lever::generators::bit_generator<std::mt19937> && lever::generators::bit_generator<std::minstd_rand>);
static_assert(!lever::generators::bit_generator<int> && !lever::generators::bit_generator<std::uint64_t (*)()>);

// Wide contracts are noexcept; the narrow ones (a state of xoshiro256++, an increment of pcg64) are
// not (Lakos rule, charter §4.4).
static_assert(noexcept(philox4x64(1)()) && noexcept(xoshiro256pp(1)()) && noexcept(pcg64(1)()) && noexcept(splitmix64(1)()));
static_assert(!noexcept(xoshiro256pp(1, 2, 3, 4)) && !noexcept(pcg64::from_state({}, {0, 1})) &&
              !noexcept(xoshiro256pp(1).state(0)));

// The vectors in constant evaluation.
static_assert(gives(splitmix64(0), vectors::splitmix64_state_0));
static_assert(gives(splitmix64(1234567), vectors::splitmix64_state_1234567));
static_assert(gives(xoshiro256pp(1, 2, 3, 4), vectors::xoshiro_state_1234));
static_assert(gives(xoshiro256pp(42), vectors::xoshiro_seed_42));
static_assert(gives(numpy_pcg64(), vectors::pcg64_words));
static_assert(gives(pcg64(uint128{0, 42}, uint128{0, 54}), vectors::pcg64_seed_42_stream_54));
static_assert(gives(philox4x64(reference_key, philox_counter{{5, 0, 0, 0}}), vectors::philox_counter_5));
static_assert(gives(philox4x64(reference_key, {}).substream(7, 8, 9), vectors::philox_substream_7_8_9));
static_assert(gives(philox4x64(2026, 3), vectors::philox_seed_2026_stream_3));
static_assert([] {
    xoshiro256pp g(1, 2, 3, 4);
    g.jump();
    return g.state(0) == vectors::xoshiro_1234_jump_state[0] && g.state(3) == vectors::xoshiro_1234_jump_state[3];
}());

// The i-th word of splitmix64 is lever::mix(seed, i).
static_assert([] {
    splitmix64 g(99);
    for (std::uint64_t i = 0; i < 100; ++i) {
        if (g() != lever::mix(99, i)) {
            return false;
        }
    }
    return true;
}());

} // namespace

int main() {
    // The vectors at run time.
    LEVER_TEST_CHECK(gives(splitmix64(0), vectors::splitmix64_state_0));
    LEVER_TEST_CHECK(gives(splitmix64(1234567), vectors::splitmix64_state_1234567));
    LEVER_TEST_CHECK(gives(xoshiro256pp(1, 2, 3, 4), vectors::xoshiro_state_1234));
    LEVER_TEST_CHECK(gives(xoshiro256pp(42), vectors::xoshiro_seed_42));
    {
        xoshiro256pp const seeded(42);
        xoshiro256pp jumped(1, 2, 3, 4), long_jumped(1, 2, 3, 4);
        jumped.jump();
        long_jumped.long_jump();
        for (std::size_t i = 0; i < 4; ++i) {
            LEVER_TEST_CHECK(seeded.state(i) == vectors::xoshiro_seed_42_state[i]);
            LEVER_TEST_CHECK(jumped.state(i) == vectors::xoshiro_1234_jump_state[i]);
            LEVER_TEST_CHECK(long_jumped.state(i) == vectors::xoshiro_1234_long_jump_state[i]);
        }
    }
    LEVER_TEST_CHECK(gives(numpy_pcg64(), vectors::pcg64_words));
    {
        pcg64 g = numpy_pcg64();
        g.advance(uint128{5, 0x6BC75E2D63100000ull}); // 10^20
        LEVER_TEST_CHECK(gives(g, vectors::pcg64_after_advance_1e20));
    }
    LEVER_TEST_CHECK(gives(pcg64(uint128{0, 42}, uint128{0, 54}), vectors::pcg64_seed_42_stream_54));
    LEVER_TEST_CHECK(gives(philox4x64(reference_key, philox_counter{{5, 0, 0, 0}}), vectors::philox_counter_5));
    LEVER_TEST_CHECK(gives(philox4x64(reference_key, {}).substream(7, 8, 9), vectors::philox_substream_7_8_9));
    LEVER_TEST_CHECK(gives(philox4x64(reference_key, philox_counter{{~std::uint64_t{0}, 7, 8, 9}}),
                           vectors::philox_substream_wrap));
    LEVER_TEST_CHECK(gives(philox4x64(2026, 3), vectors::philox_seed_2026_stream_3));
    {
        auto const block = philox4x64::block(reference_key, philox_counter{{5, 0, 0, 0}});
        for (std::size_t i = 0; i < 4; ++i) {
            LEVER_TEST_CHECK(block.words[i] == vectors::philox_counter_5[i]);
        }
    }

    // discard and seek agree with stepping, from every position within a block.
    for (std::uint64_t const n : {0ull, 1ull, 3ull, 4ull, 5ull, 17ull, 1000ull, 4003ull}) {
        for (std::uint64_t start = 0; start < 5; ++start) {
            philox4x64 a(9), b(9);
            splitmix64 c(9), d(9);
            xoshiro256pp e(9), f(9);
            pcg64 g(9), h(9);
            for (std::uint64_t i = 0; i < start; ++i) {
                a();
                b();
                c();
                d();
                e();
                f();
                g();
                h();
            }
            a.discard(n);
            c.discard(n);
            e.discard(n);
            g.discard(n);
            for (std::uint64_t i = 0; i < n; ++i) {
                b();
                d();
                f();
                h();
            }
            LEVER_TEST_CHECK(a == b && a.position() == start + n && a() == b());
            LEVER_TEST_CHECK(c == d && c() == d());
            LEVER_TEST_CHECK(e == f && e() == f());
            LEVER_TEST_CHECK(g == h && g() == h());
            philox4x64 s(9);
            s.seek(start + n);
            philox4x64 t(9);
            t.discard(start + n);
            LEVER_TEST_CHECK(s == t && s() == t());
        }
    }

    // A substream does not depend on the position or the substream it is taken from.
    {
        philox4x64 g(5, 1);
        auto const first = g.substream(3, 1, 4);
        g.discard(12345);
        LEVER_TEST_CHECK(g.substream(3, 1, 4) == first && g.substream(3, 1, 4).substream(3, 1, 4) == first);
        LEVER_TEST_CHECK(first.position() == 0 && first.counter() == (philox_counter{{0, 3, 1, 4}}));
        LEVER_TEST_CHECK(!(g.substream(3) == g.substream(4)) && !(philox4x64(5, 1) == philox4x64(5, 2)));
        // The seed and the stream are the key.
        LEVER_TEST_CHECK(philox4x64(5, 1).key() == (philox_key{{5, 1}}));
    }

    // The engines feed the standard's distributions (their concept is the standard's).
    {
        philox4x64 g(1);
        std::uniform_int_distribution<int> die(1, 6);
        int const roll = die(g);
        LEVER_TEST_CHECK(roll >= 1 && roll <= 6);
    }
    return LEVER_TEST_RESULT();
}
