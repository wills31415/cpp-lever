// lever::detail::buffer<T>: an owning array of n values of T, usable in constant evaluation (new[] and
// delete[] within one evaluation, C++20), without <vector>, <memory> or <utility> (design/decisions.md
// S32, S46: they would cost every includer).
// The storage of the polynomials and of the matrices of run-time size. Copies are deep, moves leave
// the source empty.
#pragma once

#include <cstddef>

namespace lever::detail {

template <class K>
class buffer {
public:
    constexpr buffer() noexcept = default;
    constexpr explicit buffer(std::size_t n) : data_(n == 0 ? nullptr : new K[n]()), size_(n) {}
    constexpr buffer(buffer const& other) : buffer(other.size_) {
        for (std::size_t i = 0; i < size_; ++i) data_[i] = other.data_[i];
    }
    constexpr buffer(buffer&& other) noexcept : data_(other.data_), size_(other.size_) {
        other.data_ = nullptr;
        other.size_ = 0;
    }
    constexpr buffer& operator=(buffer const& other) {
        if (this != &other) {
            buffer copy(other);
            swap(copy);
        }
        return *this;
    }
    constexpr buffer& operator=(buffer&& other) noexcept {
        buffer moved(static_cast<buffer&&>(other));
        swap(moved);
        return *this;
    }
    constexpr ~buffer() { delete[] data_; }

    constexpr void swap(buffer& other) noexcept {
        K* const held = data_;
        std::size_t const length = size_;
        data_ = other.data_;
        size_ = other.size_;
        other.data_ = held;
        other.size_ = length;
    }

    constexpr std::size_t size() const noexcept { return size_; }
    constexpr K* data() noexcept { return data_; }
    constexpr K const* data() const noexcept { return data_; }

    // The first n values, n ≤ size(): drops the trailing ones.
    constexpr void shrink(std::size_t n) {
        if (n == size_) {
            return;
        }
        buffer kept(n);
        for (std::size_t i = 0; i < n; ++i) kept.data_[i] = static_cast<K&&>(data_[i]);
        swap(kept);
    }

private:
    K* data_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace lever::detail
