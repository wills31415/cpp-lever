// Reals between threads (design/decisions.md S17): concurrent reads of one graph, whose nodes are
// shared, give the same bits as a read in a single thread, whatever the order (charter R1); copies and
// destructions of reals that share nodes, in several threads, keep the counts right (no leak and no
// double deletion: AddressSanitizer and ThreadSanitizer). Comparisons of equal reals drive every node
// to the precision ceiling, so every level is computed concurrently.
#include <lever/elementary/real.hpp>
#include <lever/real.hpp>

#include "../support/check.hpp"
#include "check.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace {

using lever::real;
using lever::test::read64;

struct outcome {
    std::uint64_t value = 0;
    std::uint64_t other = 0;
    std::uint64_t function = 0;
    bool undecided = false;
};

// A graph with shared subgraphs, built fresh (nothing cached yet); π is shared by the program.
real graph() {
    real const three = sqrt(real(3));
    real const five = sqrt(real(5));
    real const shared = three + five / 7;
    return shared * shared + lever::numbers::pi_v<real> * shared;
}

// The transcendental functions of the graph, read at the first levels only.
real transcendental(real const& x) { return lever::exp(x) * lever::sin(x) + lever::atan(x); }

} // namespace

int main() {
    constexpr std::size_t threads = 8;
    // The reference: the same graph read in one thread.
    real const alone = graph();
    std::uint64_t const expected = read64(alone);
    std::uint64_t const expected_other = read64(sqrt(alone) / 3);
    std::uint64_t const expected_function = read64(transcendental(alone));

    for (int round = 0; round < 2; ++round) {
        real const x = graph();
        real const y = sqrt(x);
        real const derived = y / 3;
        real const f = transcendental(x);
        std::vector<outcome> results(threads);
        std::atomic<std::size_t> ready{0};
        std::vector<std::thread> pool;
        for (std::size_t k = 0; k < threads; ++k) {
            pool.emplace_back([&, k] {
                ready.fetch_add(1);
                while (ready.load() < threads) {
                }
                real const copy = x; // counts changed concurrently
                if (k % 2 == 0) {    // some read first, others compare first
                    results[k].value = read64(copy);
                    results[k].undecided = (derived * 3 == y).is_undecided();
                } else {
                    results[k].undecided = (derived * 3 == y).is_undecided();
                    results[k].value = read64(copy);
                }
                results[k].other = read64(derived);
                results[k].function = read64(f);
            });
        }
        for (auto& t : pool) {
            t.join();
        }
        for (auto const& r : results) {
            LEVER_TEST_CHECK(r.value == expected && r.other == expected_other && r.function == expected_function &&
                             r.undecided);
        }
    }

    // Constants: their immortal nodes are shared by the whole program.
    std::vector<std::uint64_t> pis(threads);
    std::vector<std::thread> pool;
    for (std::size_t k = 0; k < threads; ++k) {
        pool.emplace_back([&, k] { pis[k] = read64(lever::numbers::pi_v<real> * (k + 1) / (k + 1)); });
    }
    for (auto& t : pool) {
        t.join();
    }
    for (auto const p : pis) {
        LEVER_TEST_CHECK(p == lever::test::bits_of(lever::numbers::pi_v<double>));
    }
    return LEVER_TEST_RESULT();
}
