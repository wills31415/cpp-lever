// The view behind select(x, v): the elements of a sequence v of the user that an object x made of
// indices designates — a word (v[w₀], v[w₁], …, in the order of the word), a subset (its elements,
// increasing). It copies nothing: it keeps the address of v, and of x, or x itself when x was a
// temporary.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/outside_domain.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace lever::combinatorics {

namespace detail {

// What a view keeps of the object that designates: the object itself when it was a temporary, its
// address otherwise.
template <class X, bool kept>
struct designator;
template <class X>
struct designator<X, true> {
    X object;
    constexpr X const& get() const noexcept { return object; }
};
template <class X>
struct designator<X, false> {
    X const* address;
    constexpr X const& get() const noexcept { return *address; }
};

// The elements of the sequence v that the object x designates, in the order of x: v[x₀], v[x₁], …
// (x gives its indices as a contiguous sequence: begin(), size()).
template <class X, bool kept, class V>
class selection {
public:
    constexpr selection(designator<X, kept> x, V const& v) : designator_(static_cast<designator<X, kept>&&>(x)), sequence_(&v) {
        std::size_t const length = static_cast<std::size_t>(v.size());
        for (std::size_t const index : designator_.get()) {
            if (index >= length) {
                throw outside_domain("lever::combinatorics::select: what designates is made of indices of the sequence");
            }
        }
    }

    constexpr std::size_t size() const noexcept { return designator_.get().size(); }

    // The i-th element designated; narrow contract: i < size().
    constexpr decltype(auto) operator[](std::size_t i) const {
        LEVER_PRE(i < size());
        return (*sequence_)[designator_.get().begin()[i]];
    }

    class iterator {
    public:
        using difference_type = std::ptrdiff_t;
        using value_type = std::remove_cvref_t<decltype(std::declval<V const&>()[std::size_t()])>;

        constexpr iterator() noexcept = default;
        constexpr iterator(selection const& view, std::size_t position) noexcept : view_(&view), position_(position) {}
        constexpr decltype(auto) operator*() const { return (*view_->sequence_)[view_->designator_.get().begin()[position_]]; }
        constexpr iterator& operator++() noexcept {
            ++position_;
            return *this;
        }
        constexpr iterator operator++(int) noexcept {
            iterator const before = *this;
            ++position_;
            return before;
        }
        friend constexpr bool operator==(iterator const& a, iterator const& b) noexcept { return a.position_ == b.position_; }

    private:
        selection const* view_ = nullptr;
        std::size_t position_ = 0;
    };

    constexpr iterator begin() const noexcept { return iterator(*this, 0); }
    constexpr iterator end() const noexcept { return iterator(*this, size()); }

private:
    designator<X, kept> designator_;
    V const* sequence_;
};

template <class V>
concept indexed_sequence = requires(V const& v, std::size_t i) {
    { v.size() } -> std::convertible_to<std::size_t>;
    v[i];
};

} // namespace detail

// A temporary sequence would not live as long as the view: select(x, a temporary) is refused.
template <class X, detail::indexed_sequence V>
void select(X&&, V const&&) = delete;

} // namespace lever::combinatorics
