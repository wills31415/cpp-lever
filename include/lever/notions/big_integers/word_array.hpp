// lever::big_integers::word_array: the storage of the big integers, a growable array of 64-bit words, usable
// in constant evaluation (C++20 allocates there: new[] and delete[] within one evaluation). It
// replaces std::vector, whose header cost the libraries built on big integers about 770 M instructions
// of compile time under GCC, half of `rational` (design/decisions.md S27): what the big integers use
// of a vector, nothing more.
//
//     lever::big_integers::word_array w(3);          // three zero words
//     w.push_back(7);  w.resize(5);  w[0] = 1; // amortized growth, the new words zero
//
// Regular: copies are deep, moves leave the source empty; == compares the words. Contracts: the
// index of operator[], back() and pop_back() on a nonempty array (narrow, LEVER_PRE). Costs: as a
// vector — O(1) amortized push_back, O(n) copies and resizes.
#pragma once

#include <lever/notions/core/contract.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::big_integers {

class word_array {
public:
    using value_type = std::uint64_t;
    using size_type = std::size_t;

    constexpr word_array() noexcept = default;
    constexpr explicit word_array(size_type n, value_type value = 0) { assign(n, value); }

    constexpr word_array(word_array const& other) {
        if (other.size_ != 0) {
            data_ = allocate(other.size_);
            capacity_ = other.size_;
            for (size_type i = 0; i < other.size_; ++i) data_[i] = other.data_[i];
            size_ = other.size_;
        }
    }
    constexpr word_array(word_array&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }
    constexpr word_array& operator=(word_array const& other) {
        if (this != &other) {
            if (capacity_ < other.size_) {
                word_array copy(other);
                swap(copy);
            } else {
                for (size_type i = 0; i < other.size_; ++i) data_[i] = other.data_[i];
                size_ = other.size_;
            }
        }
        return *this;
    }
    constexpr word_array& operator=(word_array&& other) noexcept {
        if (this != &other) {
            release();
            data_ = other.data_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.capacity_ = 0;
        }
        return *this;
    }
    constexpr ~word_array() { release(); }

    constexpr size_type size() const noexcept { return size_; }
    constexpr bool empty() const noexcept { return size_ == 0; }

    constexpr value_type& operator[](size_type i) {
        LEVER_PRE(i < size_);
        return data_[i];
    }
    constexpr value_type const& operator[](size_type i) const {
        LEVER_PRE(i < size_);
        return data_[i];
    }
    constexpr value_type& back() {
        LEVER_PRE(size_ > 0);
        return data_[size_ - 1];
    }
    constexpr value_type const& back() const {
        LEVER_PRE(size_ > 0);
        return data_[size_ - 1];
    }
    constexpr value_type* data() noexcept { return data_; }
    constexpr value_type const* data() const noexcept { return data_; }
    constexpr value_type* begin() noexcept { return data_; }
    constexpr value_type* end() noexcept { return data_ + size_; }
    constexpr value_type const* begin() const noexcept { return data_; }
    constexpr value_type const* end() const noexcept { return data_ + size_; }

    constexpr void push_back(value_type value) {
        if (size_ == capacity_) grow(size_ + 1);
        data_[size_++] = value;
    }
    constexpr void pop_back() {
        LEVER_PRE(size_ > 0);
        --size_;
    }
    // n words: the first min(n, size()) kept, the others `value`.
    constexpr void resize(size_type n, value_type value = 0) {
        if (n > capacity_) grow(n);
        for (size_type i = size_; i < n; ++i) data_[i] = value;
        size_ = n;
    }
    // n words, each `value`.
    constexpr void assign(size_type n, value_type value) {
        if (n > capacity_) {
            release();
            data_ = allocate(n);
            capacity_ = n;
        }
        for (size_type i = 0; i < n; ++i) data_[i] = value;
        size_ = n;
    }
    constexpr void clear() noexcept { size_ = 0; }

    constexpr void swap(word_array& other) noexcept {
        value_type* const d = data_;
        size_type const s = size_, c = capacity_;
        data_ = other.data_;
        size_ = other.size_;
        capacity_ = other.capacity_;
        other.data_ = d;
        other.size_ = s;
        other.capacity_ = c;
    }

    friend constexpr bool operator==(word_array const& a, word_array const& b) noexcept {
        if (a.size_ != b.size_) return false;
        for (size_type i = 0; i < a.size_; ++i) {
            if (a.data_[i] != b.data_[i]) return false;
        }
        return true;
    }

private:
    static constexpr value_type* allocate(size_type n) { return new value_type[n]{}; }

    constexpr void release() noexcept {
        delete[] data_;
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }

    // At least `needed` words, doubling: amortized O(1) push_back.
    constexpr void grow(size_type needed) {
        size_type capacity = capacity_ < 4 ? 4 : 2 * capacity_;
        if (capacity < needed) capacity = needed;
        value_type* const fresh = allocate(capacity);
        for (size_type i = 0; i < size_; ++i) fresh[i] = data_[i];
        delete[] data_;
        data_ = fresh;
        capacity_ = capacity;
    }

    value_type* data_ = nullptr;
    size_type size_ = 0;
    size_type capacity_ = 0;
};

} // namespace lever::big_integers
