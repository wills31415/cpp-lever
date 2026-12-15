// Properties of the draws: R1 and R2 (the draws of substreams do not depend on the order, the
// threads or the consumption of the others), constant evaluation, contracts, the sequences a
// shuffle accepts, and the edge values.
#include <lever/random>
#include <lever/integer>
#include <lever/rational>

#include "../support/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

// A generator, in unevaluated operands only (outside the unnamed namespace: never defined).
lever::generators::philox4x64& g0();

namespace {

namespace rnd = lever::random;
using lever::generators::philox4x64;

// The draws of variable i, from its own substream: several draws of variable consumption.
struct variable {
    std::uint64_t below;
    double real;
    bool trial;
    lever::integer big;

    friend bool operator==(variable const&, variable const&) = default;
};

variable draw(philox4x64 const& g, std::uint64_t i) {
    philox4x64 s = g.substream(i);
    variable v{rnd::uniform_below((std::uint64_t{1} << 63) + 1, s), rnd::uniform_real<double>(s),
               rnd::bernoulli_trial(lever::rational(1, 3), s), lever::integer()};
    v.big = rnd::uniform_below(lever::integer(1) + lever::integer(~std::uint64_t{0}) * lever::integer(3), s);
    return v;
}

// Narrow contracts are not noexcept (Lakos rule, charter §4.4).
static_assert(!noexcept(rnd::uniform_below(1, g0())) && !noexcept(rnd::uniform_int(1, 2, g0())));
static_assert(!noexcept(rnd::bernoulli_trial(1, 2, g0())) && !noexcept(rnd::bernoulli_trial(0.5, g0())));
static_assert(!noexcept(rnd::uniform_below(lever::integer(1), g0())) && !noexcept(rnd::bernoulli_trial(lever::rational(1, 2), g0())));

// A temporary generator is accepted (a substream for one draw); a const one is not.
template <class G>
concept drawable_from = requires(G&& g) { rnd::random_bits(static_cast<G&&>(g)); };
static_assert(drawable_from<philox4x64> && drawable_from<philox4x64&> && !drawable_from<philox4x64 const&>);

// What a shuffle accepts: arrays and ranges of lvalues; not the proxies of std::vector<bool>.
template <class S>
concept shuffled = requires(S& s) { rnd::shuffle(s, g0()); };
static_assert(shuffled<int[3]> && shuffled<std::vector<int>> && !shuffled<std::vector<bool>> && !shuffled<int>);

// Every draw in constant evaluation, the same as at run time.
constexpr std::uint64_t compile_time_draws() {
    philox4x64 g(2026);
    int items[6] = {0, 1, 2, 3, 4, 5};
    rnd::shuffle(items, g);
    std::uint64_t h = 0;
    for (int const x : items) {
        h = h * 7 + static_cast<std::uint64_t>(x);
    }
    h ^= rnd::uniform_below(1000003, g);
    h ^= static_cast<std::uint64_t>(rnd::uniform_int(-50, 50, g) + 50) << 20;
    h ^= std::bit_cast<std::uint64_t>(rnd::uniform_real<double>(g));
    h ^= std::bit_cast<std::uint32_t>(rnd::uniform_real<float>(g));
    h ^= std::bit_cast<std::uint64_t>(rnd::uniform_dyadic<double>(g)) >> 1;
    h ^= rnd::bernoulli_trial(0.3, g) ? 1u : 2u;
    h ^= rnd::bernoulli_trial(1, 3, g) ? 4u : 8u;
    return h;
}
constexpr std::uint64_t at_compile_time = compile_time_draws();

} // namespace

int main() {
    LEVER_TEST_CHECK(compile_time_draws() == at_compile_time);

    // R1, R2: the draws of each variable depend on (seed, i) only: forward, backward, or on four
    // threads, each taking every fourth variable, the same values.
    {
        philox4x64 const g(42, 7);
        constexpr std::size_t n = 2000;
        std::vector<variable> forward(n), backward(n), threaded(n);
        for (std::size_t i = 0; i < n; ++i) {
            forward[i] = draw(g, i);
        }
        for (std::size_t i = n; i-- > 0;) {
            backward[i] = draw(g, i);
        }
        std::vector<std::thread> workers;
        for (std::size_t t = 0; t < 4; ++t) {
            workers.emplace_back([&, t] {
                for (std::size_t i = t; i < n; i += 4) {
                    threaded[i] = draw(g, i);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        LEVER_TEST_CHECK(forward == backward && forward == threaded);
        // And a stream or seed of its own changes them.
        LEVER_TEST_CHECK(!(draw(philox4x64(42, 8), 5) == forward[5]) && !(draw(philox4x64(43, 7), 5) == forward[5]));
    }

    // Edge values.
    {
        philox4x64 g(3);
        for (int i = 0; i < 1000; ++i) {
            LEVER_TEST_CHECK(rnd::uniform_below(1, g) == 0 && rnd::uniform_int(42u, 42u, g) == 42u);
            double const u = rnd::uniform_real<double>(g);
            float const f = rnd::uniform_real<float>(g);
            double const d = rnd::uniform_dyadic<double>(g);
            LEVER_TEST_CHECK(u >= 0 && u < 1 && f >= 0 && f < 1 && d >= 0 && d < 1);
            LEVER_TEST_CHECK(!rnd::bernoulli_trial(0.0, g) && rnd::bernoulli_trial(1.0, g));
            LEVER_TEST_CHECK(!rnd::bernoulli_trial(0, 5, g) && rnd::bernoulli_trial(5, 5, g));
            LEVER_TEST_CHECK(!rnd::bernoulli_trial(lever::rational(0), g) && rnd::bernoulli_trial(lever::rational(1), g));
            auto const k = rnd::uniform_int(lever::integer(-5), lever::integer(5), g);
            LEVER_TEST_CHECK(k >= lever::integer(-5) && k <= lever::integer(5));
        }
        // 0 and 1 cost no word for a binary64 p; num/den always reads as uniform_below(den).
        philox4x64 h(3), k(3);
        (void)rnd::bernoulli_trial(0.0, h);
        (void)rnd::bernoulli_trial(1.0, h);
        LEVER_TEST_CHECK(h == k);
        // A shuffle of 0 or 1 element reads nothing; of n, n − 1 draws.
        std::vector<int> empty, single{7}, many{1, 2, 3, 4, 5};
        rnd::shuffle(empty, h);
        rnd::shuffle(single, h);
        LEVER_TEST_CHECK(h == k && single[0] == 7);
        rnd::shuffle(many, h);
        for (std::uint64_t i = 5; i > 1; --i) {
            (void)rnd::uniform_below(i, k);
        }
        LEVER_TEST_CHECK(h == k);
        // The shuffle settles the first element first (S79): the element i is exchanged with the element
        // i + uniform_below(n − i), so that the first k elements are those of k draws without replacement.
        philox4x64 dealt(11), twin(11);
        std::vector<int> cards{10, 11, 12, 13, 14, 15, 16}, expected = cards;
        rnd::shuffle(cards, dealt);
        for (std::uint64_t i = 0; i + 1 < expected.size(); ++i) {
            std::uint64_t const j = i + rnd::uniform_below(expected.size() - i, twin);
            int const held = expected[i];
            expected[i] = expected[j];
            expected[j] = held;
        }
        LEVER_TEST_CHECK(cards == expected && dealt == twin);
        // The first card dealt is the one of the first draw, whatever the size of what follows.
        philox4x64 first(11);
        LEVER_TEST_CHECK(cards[0] == 10 + static_cast<int>(rnd::uniform_below(7, first)));
    }
    return LEVER_TEST_RESULT();
}
