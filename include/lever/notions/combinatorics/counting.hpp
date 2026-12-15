// The numbers of combinatorics (design/decisions.md S76): how many objects a classical family holds,
// given in the ring that its user chooses.
//
//     namespace combin = lever::combinatorics;
//     combin::factorial<lever::integer>(25);          // 15511210043330985984000000
//     combin::binomial<lever::integer>(10, 3);        // 120: the parts of 3 elements among 10
//     combin::binomial<lever::modular<7>>(10, 3);     // 1: 120 = 17 · 7 + 1
//     combin::binomial<lever::modular<7>>(7, 7);      // 1, although 7! = 0 there
//
// A number of objects is a natural number N. What a function gives is its image in R by the one
// morphism of rings ℤ → R, N · 1: N itself in ℤ or ℚ, its residue in ℤ/nℤ. So nothing is divided in
// R, where the quotient n! / (k! (n − k)!) may not exist (0 / 0 in the last line above): the divisions
// of the classical formulas are done beforehand, on the factors, in machine arithmetic, and R only
// multiplies and adds. R is any ring (lever::ring: it declares the structure); a machine integer
// overflows and is no ring, which is why the result has no default type.
//
// The arguments are natural numbers (std::uint64_t) and every contract is wide: a family that has no
// object has 0 of them (binomial(3, 5), the parts of 5 elements among 3). An integer is given to R as
// R(int), by digits of 30 bits.
//
//   function                     counts                                            costs, in operations of R
//   factorial(n)                 the permutations of n elements: n!                n · log₂ n / 64 products
//   falling_factorial(n, k)      the arrangements: n (n − 1) … (n − k + 1)         k · log₂ n / 64 products
//   rising_factorial(n, k)       n (n + 1) … (n + k − 1)                           k · log₂ (n + k) / 64 products
//   binomial(n, k)               the parts of k elements among n                   m · log₂ n / 64 products
//   multinomial({k₁, …, kᵣ})     the words with kᵢ letters of the i-th kind        a binomial for each part
//   subfactorial(n)              the permutations of n elements with no fixed point   n products and sums
//   catalan(n)                   the Dyck paths of 2n steps, the binary trees of n nodes   n · log₂ n / 64 products
//   stirling_first(n, k)         the permutations of n elements with k cycles      n · min(k, n − k + 1) products and sums
//   stirling_second(n, k)        the partitions of n elements in k blocks          n · min(k, n − k + 1) products and sums
//   bell(n)                      the partitions of n elements                      n² / 2 sums
//
// with m = min(k, n − k). The products of factorial, the factorials that fall and rise, binomial and
// catalan are at most that many: the factors are first multiplied in 64 bits, word after word.
// binomial and catalan also hold their m (their n) factors in memory, 9 bytes each; the two kinds of
// Stirling numbers hold k + 1 elements of R, bell n.
//
// stirling_first is the unsigned one, which counts (Graham, Knuth, Patashnik, Concrete Mathematics,
// 2nd ed., 1994, §6.1: the Stirling cycle numbers); the signed one, (−1)^(n − k) times it, is a
// coefficient of the polynomial X (X − 1) … (X − n + 1).
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/core/outside_domain.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace lever::combinatorics {

namespace detail {

using lever::detail::buffer;

// The image of n in R: R(int) gives the digits of 30 bits, the operations of R the rest.
template <ring R>
constexpr R image(std::uint64_t n) {
    constexpr std::uint64_t base = std::uint64_t{1} << 30;
    if (n < base) {
        return R(static_cast<int>(n));
    }
    R const high = static_cast<R>(image<R>(n >> 30) * R(static_cast<int>(base)));
    return static_cast<R>(high + R(static_cast<int>(n & (base - 1))));
}

// A product of natural numbers, given in R. The image of a product is the product of the images: the
// factors are multiplied in 64 bits while the product fits, and R multiplies the full words only.
template <ring R>
class product {
public:
    constexpr void times(std::uint64_t factor) {
        if (factor != 0 && word_ > ~std::uint64_t{0} / factor) {
            value_ = static_cast<R>(value_ * image<R>(word_));
            word_ = 1;
        }
        word_ *= factor;
    }
    constexpr R result() const { return static_cast<R>(value_ * image<R>(word_)); }

private:
    R value_ = R(1);
    std::uint64_t word_ = 1;
};

// first (first + 1) … (first + length − 1) / m!, for the cases where it is a whole number: m! is taken
// out of the factors prime by prime, in machine arithmetic (the exponent of p in m! is Legendre's sum
// of the m / pⁱ, and the multiples of p among consecutive numbers are p apart), and what is left of
// the factors is multiplied in R. The primes up to m come from a sieve.
template <ring R>
constexpr R product_over_factorial(std::uint64_t first, std::uint64_t length, std::uint64_t m) {
    buffer<std::uint64_t> factors(static_cast<std::size_t>(length));
    buffer<bool> composite(static_cast<std::size_t>(m) + 1);
    for (std::uint64_t j = 0; j < length; ++j) factors.data()[j] = first + j;
    for (std::uint64_t p = 2; p <= m; ++p) {
        if (composite.data()[p]) {
            continue;
        }
        if (p <= m / p) {
            for (std::uint64_t q = p * p; q <= m; q += p) composite.data()[q] = true;
        }
        std::uint64_t exponent = 0;
        for (std::uint64_t q = m / p; q > 0; q /= p) exponent += q;
        for (std::uint64_t j = (p - first % p) % p; j < length && exponent > 0; j += p) {
            while (exponent > 0 && factors.data()[j] % p == 0) {
                factors.data()[j] /= p;
                --exponent;
            }
        }
    }
    product<R> r;
    for (std::uint64_t j = 0; j < length; ++j) r.times(factors.data()[j]);
    return r.result();
}

} // namespace detail

// n! = 1 · 2 · … · n: the permutations of n elements. 0! = 1.
template <ring R>
constexpr R factorial(std::uint64_t n) {
    detail::product<R> r;
    for (std::uint64_t i = 2; i <= n && i != 0; ++i) r.times(i);
    return r.result();
}

// n (n − 1) … (n − k + 1), k factors: the arrangements of k elements among n, the injections of a set
// of k elements into one of n. 1 for k = 0; 0 for k > n (a factor is zero).
template <ring R>
constexpr R falling_factorial(std::uint64_t n, std::uint64_t k) {
    if (k > n) {
        return R(0);
    }
    detail::product<R> r;
    for (std::uint64_t i = 0; i < k; ++i) r.times(n - i);
    return r.result();
}

// n (n + 1) … (n + k − 1), k factors: the ways to set k flags on n poles, the order on each pole
// counting. 1 for k = 0.
template <ring R>
constexpr R rising_factorial(std::uint64_t n, std::uint64_t k) {
    if (k == 0 || k - 1 <= ~std::uint64_t{0} - n) {
        detail::product<R> r;
        for (std::uint64_t i = 0; i < k; ++i) r.times(n + i);
        return r.result();
    }
    // The last factors leave 64 bits: they are formed in R.
    R const base = detail::image<R>(n);
    R r(1);
    for (std::uint64_t i = 0; i < k; ++i) r = static_cast<R>(r * static_cast<R>(base + detail::image<R>(i)));
    return r;
}

// The binomial coefficient: the parts of k elements of a set of n. 0 for k > n.
template <ring R>
constexpr R binomial(std::uint64_t n, std::uint64_t k) {
    if (k > n) {
        return R(0);
    }
    std::uint64_t const m = k < n - k ? k : n - k; // C(n, k) = C(n, n − k)
    return m == 0 ? R(1) : detail::product_over_factorial<R>(n - m + 1, m, m);
}

namespace detail {

template <ring R>
constexpr R multinomial(std::uint64_t const* parts, std::size_t size) {
    R r(1);
    std::uint64_t n = 0;
    for (std::size_t i = 0; i < size; ++i) {
        if (parts[i] > ~std::uint64_t{0} - n) {
            throw outside_domain("lever::combinatorics::multinomial: the sum of the parts is below 2^64");
        }
        n += parts[i];
        r = static_cast<R>(r * binomial<R>(n, parts[i])); // the places of the i-th kind among the first n
    }
    return r;
}

} // namespace detail

// The multinomial coefficient (k₁ + … + kᵣ)! / (k₁! … kᵣ!): the words with kᵢ letters of the i-th kind,
// the ways to share k₁ + … + kᵣ elements into numbered boxes of sizes k₁, …, kᵣ. 1 for no part. The
// sum of the parts is below 2^64 (lever::outside_domain otherwise).
template <ring R>
constexpr R multinomial(std::initializer_list<std::uint64_t> parts) {
    return detail::multinomial<R>(parts.begin(), parts.size());
}

// The same from a contiguous sequence: anything that gives data() and size() (an array, a vector).
template <ring R, class C>
    requires requires(C const& c) {
        { c.data() } -> std::convertible_to<std::uint64_t const*>;
        { c.size() } -> std::convertible_to<std::size_t>;
    }
constexpr R multinomial(C const& parts) {
    return detail::multinomial<R>(parts.data(), static_cast<std::size_t>(parts.size()));
}

// !n: the derangements of n elements, the permutations with no fixed point. !0 = 1, !1 = 0, and
// !n = n · !(n − 1) + (−1)ⁿ.
template <ring R>
constexpr R subfactorial(std::uint64_t n) {
    R r(1);
    R const one(1);
    for (std::uint64_t i = 1; i <= n && i != 0; ++i) {
        R const scaled = static_cast<R>(r * detail::image<R>(i));
        r = i % 2 == 0 ? static_cast<R>(scaled + one) : static_cast<R>(scaled - one);
    }
    return r;
}

// The Catalan number Cₙ = (2n)! / (n! (n + 1)!) = (n + 2) (n + 3) … (2n) / n!: the Dyck paths of 2n
// steps, the binary trees of n nodes, the triangulations of a polygon of n + 2 sides. C₀ = 1.
template <ring R>
constexpr R catalan(std::uint64_t n) {
    return n < 2 ? R(1) : detail::product_over_factorial<R>(n + 2, n - 1, n);
}

// The Stirling number of the first kind, unsigned: the permutations of n elements with k cycles (the
// fixed points counted). c(0, 0) = 1, and c(n, k) = (n − 1) · c(n − 1, k) + c(n − 1, k − 1): the last
// element goes after one of the n − 1 others in its cycle, or is a cycle alone.
template <ring R>
constexpr R stirling_first(std::uint64_t n, std::uint64_t k) {
    if (k > n) {
        return R(0);
    }
    // row[j] = c(i, j), for the j that c(n, k) depends on: k − (n − i) ≤ j ≤ min(i, k).
    detail::buffer<R> row(static_cast<std::size_t>(k) + 1);
    for (std::uint64_t j = 0; j <= k; ++j) row.data()[j] = R(0);
    row.data()[0] = R(1);
    for (std::uint64_t i = 1; i <= n && i != 0; ++i) {
        R const others = detail::image<R>(i - 1);
        std::uint64_t const low = i > n - k ? i - (n - k) : 1;
        for (std::uint64_t j = i < k ? i : k; j >= low; --j) {
            row.data()[j] = static_cast<R>(static_cast<R>(others * row.data()[j]) + row.data()[j - 1]);
        }
        row.data()[0] = R(0);
    }
    return row.data()[k];
}

// The Stirling number of the second kind: the partitions of a set of n elements in k blocks, none
// empty. S(0, 0) = 1, and S(n, k) = k · S(n − 1, k) + S(n − 1, k − 1): the last element joins one of
// the k blocks, or is a block alone.
template <ring R>
constexpr R stirling_second(std::uint64_t n, std::uint64_t k) {
    if (k > n) {
        return R(0);
    }
    // row[j] = S(i, j), for the j that S(n, k) depends on: k − (n − i) ≤ j ≤ min(i, k).
    detail::buffer<R> row(static_cast<std::size_t>(k) + 1);
    for (std::uint64_t j = 0; j <= k; ++j) row.data()[j] = R(0);
    row.data()[0] = R(1);
    for (std::uint64_t i = 1; i <= n && i != 0; ++i) {
        std::uint64_t const low = i > n - k ? i - (n - k) : 1;
        for (std::uint64_t j = i < k ? i : k; j >= low; --j) {
            row.data()[j] = static_cast<R>(static_cast<R>(detail::image<R>(j) * row.data()[j]) + row.data()[j - 1]);
        }
        row.data()[0] = R(0);
    }
    return row.data()[k];
}

// The Bell number Bₙ: the partitions of a set of n elements, the sum over k of the S(n, k). B₀ = 1.
// By the triangle of Bell (Peirce): each row starts with the last number of the row above, and each
// number is the sum of the one on its left and the one above that one; Bₙ ends the n-th row.
template <ring R>
constexpr R bell(std::uint64_t n) {
    if (n == 0) {
        return R(1);
    }
    detail::buffer<R> row(static_cast<std::size_t>(n));
    row.data()[0] = R(1);
    for (std::uint64_t i = 1; i < n; ++i) {
        R next = row.data()[i - 1];
        for (std::uint64_t j = 0; j < i; ++j) {
            R const above = row.data()[j];
            row.data()[j] = next;
            next = static_cast<R>(next + above);
        }
        row.data()[i] = next;
    }
    return row.data()[n - 1];
}

} // namespace lever::combinatorics
