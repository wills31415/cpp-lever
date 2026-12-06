// R2 (charter §2.3, §7.3): a reduction gives the same bits with 1, 2 and 4 threads. The library has
// no execution layer yet (it comes with its own step); this test plays its part: the leaves of the
// tree (blocks of a fixed size, never a function of the number of threads) are computed by T
// threads, each taking every T-th leaf, then combined by the tree (design/decisions.md S19).
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

namespace {

using V = lever::mdarray<double, lever::dims<1>>;

double parallel_sum(V const& a, std::size_t threads) {
    std::size_t const n = a.size();
    std::vector<std::size_t> begins, ends;
    lever::detail::md::pairwise_leaves(0, n, [&](std::size_t b, std::size_t e) {
        begins.push_back(b);
        ends.push_back(e);
    });
    std::vector<double> partial(begins.size());
    auto const x = [&](std::size_t k) { return a.data()[k]; };
    std::vector<std::thread> workers;
    for (std::size_t t = 0; t < threads; ++t) {
        workers.emplace_back([&, t] {
            for (std::size_t k = t; k < begins.size(); k += threads)
                partial[k] = lever::detail::md::pairwise<double>(x, begins[k], ends[k], lever::detail::md::add_op{});
        });
    }
    for (auto& w : workers) w.join();
    std::size_t next = 0;
    return lever::detail::md::pairwise_combine(0, n, partial.data(), next, lever::detail::md::add_op{});
}

} // namespace

int main() {
    for (std::size_t n : {1000u, 100003u, 1000000u}) {
        V a(n);
        std::uint64_t state = 0x1234 + n;
        for (std::size_t k = 0; k < n; ++k) {
            state = state * 6364136223846793005ULL + 1442695040888963407ULL;
            auto const bits = static_cast<std::int64_t>(state >> 11) - (std::int64_t{1} << 52);
            a[k] = static_cast<double>(bits) * (k % 3 == 0 ? 1e-8 : 1.0); // cancellations, mixed scales
        }
        auto const reference = std::bit_cast<std::uint64_t>(lever::sum(a));
        for (std::size_t threads : {1u, 2u, 4u})
            LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(parallel_sum(a, threads)) == reference);
    }
    return LEVER_TEST_RESULT();
}
