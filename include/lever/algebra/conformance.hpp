// Conformance suites (charter §4.6, §7.3; design/decisions.md S3): the axioms of a structure,
// checked on samples of a type that opts in to it.
//
//     auto const report = lever::conformance::check_field<gf7>(
//         [](std::uint64_t u) { return gf7(static_cast<int>(u % 7)); });
//     // report.passed; report.failure: the first axiom that failed and the sample indices.
//
// Samples are drawn by index through lever::mix(seed, index): the same seed gives the same
// samples, whatever the order (charter R1). The verdict is exact equality: the skeleton's types
// are exact; certified and approximate verdicts (charter §2.2) come with the first such type.
#pragma once

#include <lever/algebra/structures.hpp>
#include <lever/core/mix.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace lever::conformance {

struct report {
    bool passed = true;
    std::size_t cases = 0;  // tuples of samples checked
    std::string failure;    // the first axiom that failed, with its sample indices

    explicit operator bool() const noexcept { return passed; }
};

struct options {
    std::size_t cases = 256;
    std::uint64_t seed = 0;
};

namespace detail {

// Draws the samples of case `c`: indices are lever::mix(seed, 3c), (3c + 1), (3c + 2).
template <class T, class Sample>
struct case_samples {
    std::uint64_t ia, ib, ic;
    T a, b, c;

    case_samples(Sample const& sample, std::uint64_t seed, std::size_t index)
        : ia(lever::mix(seed, 3 * index)), ib(lever::mix(seed, 3 * index + 1)), ic(lever::mix(seed, 3 * index + 2)),
          a(sample(ia)), b(sample(ib)), c(sample(ic)) {}
};

inline std::string where(char const* axiom, std::uint64_t a, std::uint64_t b, std::uint64_t c) {
    return std::string(axiom) + " fails for the samples of indices " + std::to_string(a) + ", " +
           std::to_string(b) + ", " + std::to_string(c);
}

// Runs `law(samples) -> char const*` (nullptr: holds) on every case; stops at the first failure.
template <class T, class Sample, class Law>
report run(Sample const& sample, options const& opts, Law const& law) {
    report r;
    for (std::size_t i = 0; i < opts.cases; ++i) {
        case_samples<T, Sample> s(sample, opts.seed, i);
        ++r.cases;
        if (char const* axiom = law(s)) {
            r.passed = false;
            r.failure = where(axiom, s.ia, s.ib, s.ic);
            return r;
        }
    }
    return r;
}

template <class T>
T value(auto const& expression) {
    return static_cast<T>(expression); // a lazy expression is evaluated here (charter §4.2)
}

template <class T, class S>
char const* ring_laws(S const& s) {
    T const zero(0), one(1);
    T const& a = s.a;
    T const& b = s.b;
    T const& c = s.c;
    if (value<T>(value<T>(a + b) + c) != value<T>(a + value<T>(b + c))) return "associativity of +";
    if (value<T>(a + b) != value<T>(b + a)) return "commutativity of +";
    if (value<T>(a + zero) != a) return "0 is the identity of +";
    if (value<T>(a + value<T>(-a)) != zero) return "-a is the opposite of a";
    if (value<T>(a - b) != value<T>(a + value<T>(-b))) return "a - b = a + (-b)";
    if (value<T>(value<T>(a * b) * c) != value<T>(a * value<T>(b * c))) return "associativity of *";
    if (value<T>(a * one) != a || value<T>(one * a) != a) return "1 is the identity of *";
    if (value<T>(a * value<T>(b + c)) != value<T>(value<T>(a * b) + value<T>(a * c))) return "left distributivity";
    if (value<T>(value<T>(a + b) * c) != value<T>(value<T>(a * c) + value<T>(b * c))) return "right distributivity";
    return nullptr;
}

} // namespace detail

// The sample generator is taken by value: a function name decays to a pointer (a reference to a
// function type would carry a meaningless `const`, which MSVC reports as C4180).
template <ring T, class Sample>
report check_ring(Sample sample, options const& opts = {}) {
    return detail::run<T>(sample, opts, [](auto const& s) { return detail::ring_laws<T>(s); });
}

template <commutative_ring T, class Sample>
report check_commutative_ring(Sample sample, options const& opts = {}) {
    return detail::run<T>(sample, opts, [](auto const& s) -> char const* {
        if (char const* broken = detail::ring_laws<T>(s)) return broken;
        if (detail::value<T>(s.a * s.b) != detail::value<T>(s.b * s.a)) return "commutativity of *";
        return nullptr;
    });
}

template <field T, class Sample>
report check_field(Sample sample, options const& opts = {}) {
    return detail::run<T>(sample, opts, [](auto const& s) -> char const* {
        if (char const* broken = detail::ring_laws<T>(s)) return broken;
        T const zero(0), one(1);
        if (detail::value<T>(s.a * s.b) != detail::value<T>(s.b * s.a)) return "commutativity of *";
        if (zero == one) return "0 differs from 1";
        if (s.a != zero && detail::value<T>(s.a * detail::value<T>(one / s.a)) != one) return "a * (1 / a) = 1";
        if (s.b != zero && detail::value<T>(detail::value<T>(s.a / s.b) * s.b) != s.a) return "(a / b) * b = a";
        return nullptr;
    });
}

} // namespace lever::conformance
