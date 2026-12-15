// Sorting natural numbers in place, for the objects of combinatorics: a heap sort — O(k log k), no
// memory, constant evaluation, and no <algorithm> in the headers of the library.
#pragma once

#include <cstddef>

namespace lever::combinatorics::detail {

// a[0], …, a[k − 1] in increasing order.
constexpr void sort(std::size_t* a, std::size_t k) noexcept {
    auto const sift = [a](std::size_t root, std::size_t end) {
        for (std::size_t child = 2 * root + 1; child < end; child = 2 * root + 1) {
            if (child + 1 < end && a[child] < a[child + 1]) {
                ++child;
            }
            if (!(a[root] < a[child])) {
                return;
            }
            std::size_t const held = a[root];
            a[root] = a[child];
            a[child] = held;
            root = child;
        }
    };
    for (std::size_t start = k / 2; start-- > 0;) sift(start, k);
    for (std::size_t end = k; end-- > 1;) {
        std::size_t const held = a[0];
        a[0] = a[end];
        a[end] = held;
        sift(0, end);
    }
}

} // namespace lever::combinatorics::detail
