// Conformance suites (charter §4.6, §7.3; design/decisions.md S3): the axioms of a structure,
// checked on samples of a type that opts in to it.
//
//     auto const report = lever::conformance::check_field<gf7>(
//         [](std::uint64_t u) { return gf7(static_cast<int>(u % 7)); });
//     // report.passed; report.failure: the first axiom that failed and the sample indices.
//     auto const plane = lever::conformance::check_vector_space<lever::vector<gf7, 2>, gf7>(
//         sample_vector, sample_scalar); // vectors and scalars, each a function of an index
//
// Samples are drawn by index through lever::mix(seed, index): the same seed gives the same
// samples, whatever the order (charter R1). The verdict is exact equality for the exact types; for
// a type of enclosures (lever::certified<F>), check_encloses_field gives the verdict "certified" of
// charter §2.2: each axiom's sides must not be certainly different. Approximate verdicts come with
// the first approximate type.
//
//     auto const enclosures = lever::conformance::check_encloses_field<lever::certified<double>>(draw);
#pragma once

#include <lever/algebra/structures.hpp>
#include <lever/core/conformance.hpp>
#include <lever/core/mix.hpp>

#include <cstddef>
#include <cstdint>
#include <string>

namespace lever::conformance {

namespace detail {

// Three samples of T drawn at the indices lever::mix(seed, first), (first + 1), (first + 2).
template <class T, class Sample>
struct samples {
    std::uint64_t ia, ib, ic;
    T a, b, c;

    samples(Sample const& draw, std::uint64_t seed, std::uint64_t first)
        : ia(lever::mix(seed, first)), ib(lever::mix(seed, first + 1)), ic(lever::mix(seed, first + 2)),
          a(draw(ia)), b(draw(ib)), c(draw(ic)) {}

    std::string indices() const {
        return std::to_string(ia) + ", " + std::to_string(ib) + ", " + std::to_string(ic);
    }
};

// Case `c` of a structure on one set: its samples are drawn at positions 3c, 3c + 1, 3c + 2.
template <class T, class Sample>
struct case_samples : samples<T, Sample> {
    case_samples(Sample const& draw, std::uint64_t seed, std::size_t index)
        : samples<T, Sample>(draw, seed, 3 * std::uint64_t(index)) {}

    std::string where() const { return "the samples of indices " + this->indices(); }
};

// Case `c` of a vector space: vectors u, v, w at positions 6c to 6c + 2, scalars a, b, c at
// positions 6c + 3 to 6c + 5 (independent of the vectors drawn with them).
template <class V, class K, class SampleV, class SampleK>
struct vector_case_samples {
    samples<V, SampleV> vectors;
    samples<K, SampleK> scalars;

    vector_case_samples(SampleV const& draw_vector, SampleK const& draw_scalar, std::uint64_t seed,
                        std::size_t index)
        : vectors(draw_vector, seed, 6 * std::uint64_t(index)),
          scalars(draw_scalar, seed, 6 * std::uint64_t(index) + 3) {}

    std::string where() const {
        return "the vectors of indices " + vectors.indices() + " and the scalars of indices " + scalars.indices();
    }
};

// The cases of a structure on one set T.
template <class T, class Sample, class Law>
report run(Sample const& draw, options const& opts, Law const& law) {
    return run_cases(opts, [&](std::size_t i) { return case_samples<T, Sample>(draw, opts.seed, i); }, law);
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

// The axioms of a vector space V over K, on vectors u, v, w and scalars a, b.
template <class V, class K, class S>
char const* vector_space_laws(S const& s) {
    V const zero{};
    K const one(1);
    V const& u = s.vectors.a;
    V const& v = s.vectors.b;
    V const& w = s.vectors.c;
    K const& a = s.scalars.a;
    K const& b = s.scalars.b;
    if (value<V>(value<V>(u + v) + w) != value<V>(u + value<V>(v + w))) return "associativity of +";
    if (value<V>(u + v) != value<V>(v + u)) return "commutativity of +";
    if (value<V>(u + zero) != u) return "V() is the identity of +";
    if (value<V>(u + value<V>(-u)) != zero) return "-u is the opposite of u";
    if (value<V>(u - v) != value<V>(u + value<V>(-v))) return "u - v = u + (-v)";
    if (value<V>(value<K>(a + b) * u) != value<V>(value<V>(a * u) + value<V>(b * u)))
        return "(a + b)u = au + bu";
    if (value<V>(a * value<V>(u + v)) != value<V>(value<V>(a * u) + value<V>(a * v))) return "a(u + v) = au + av";
    if (value<V>(value<K>(a * b) * u) != value<V>(a * value<V>(b * u))) return "(ab)u = a(bu)";
    if (value<V>(one * u) != u) return "1u = u";
    if (value<V>(u * a) != value<V>(a * u)) return "ua = au";
    return nullptr;
}

} // namespace detail

// The sample generator, `draw` (not `sample`, a name tests give their generators: MSVC C4459), is
// taken by value: a function name decays to a pointer (a reference to a function type would carry
// a meaningless `const`, which MSVC reports as C4180).
template <ring T, class Sample>
report check_ring(Sample draw, options const& opts = {}) {
    return detail::run<T>(draw, opts, [](auto const& s) { return detail::ring_laws<T>(s); });
}

template <commutative_ring T, class Sample>
report check_commutative_ring(Sample draw, options const& opts = {}) {
    return detail::run<T>(draw, opts, [](auto const& s) -> char const* {
        if (char const* broken = detail::ring_laws<T>(s)) return broken;
        if (detail::value<T>(s.a * s.b) != detail::value<T>(s.b * s.a)) return "commutativity of *";
        return nullptr;
    });
}

template <field T, class Sample>
report check_field(Sample draw, options const& opts = {}) {
    return detail::run<T>(draw, opts, [](auto const& s) -> char const* {
        if (char const* broken = detail::ring_laws<T>(s)) return broken;
        T const zero(0), one(1);
        if (detail::value<T>(s.a * s.b) != detail::value<T>(s.b * s.a)) return "commutativity of *";
        if (zero == one) return "0 differs from 1";
        if (s.a != zero && detail::value<T>(s.a * detail::value<T>(one / s.a)) != one) return "a * (1 / a) = 1";
        if (s.b != zero && detail::value<T>(detail::value<T>(s.a / s.b) * s.b) != s.a) return "(a / b) * b = a";
        return nullptr;
    });
}

// The syntax of a type of enclosures of the real numbers (certified numbers): the field operations,
// the identities from int, and an equality whose verdict may be undecided (`is_false()` when the
// enclosures are certainly different, `is_true()` when certainly equal).
template <class T>
concept enclosure_syntax = std::copy_constructible<T> && std::constructible_from<T, int> &&
                           requires(T const a, T const b) {
                               { a + b } -> std::convertible_to<T>;
                               { a - b } -> std::convertible_to<T>;
                               { -a } -> std::convertible_to<T>;
                               { a * b } -> std::convertible_to<T>;
                               { a / b } -> std::convertible_to<T>;
                               { (a == b).is_false() } -> std::convertible_to<bool>;
                               { (a == b).is_true() } -> std::convertible_to<bool>;
                           };

// The axioms of a field, evaluated on enclosures (charter §2.2, the verdict "certified": encloses
// the reference). A type of enclosures is no field (x − x is not 0, design/decisions.md S14), but
// its operations enclose the exact operations of ℝ, so the two sides of each axiom enclose the same
// real number: they must never be certainly different. A counterexample is a refutation, an axiom
// whose sides are disjoint. Inverses are checked for a sample certainly nonzero only.
template <class T, class Sample>
    requires enclosure_syntax<T>
report check_encloses_field(Sample draw, options const& opts = {}) {
    return detail::run<T>(draw, opts, [](auto const& s) -> char const* {
        T const zero(0), one(1);
        T const& a = s.a;
        T const& b = s.b;
        T const& c = s.c;
        auto const refuted = [](T const& lhs, T const& rhs) { return static_cast<bool>((lhs == rhs).is_false()); };
        using detail::value;
        if (refuted(value<T>(value<T>(a + b) + c), value<T>(a + value<T>(b + c)))) return "associativity of +";
        if (refuted(value<T>(a + b), value<T>(b + a))) return "commutativity of +";
        if (refuted(value<T>(a + zero), a)) return "0 is the identity of +";
        if (refuted(value<T>(a + value<T>(-a)), zero)) return "-a is the opposite of a";
        if (refuted(value<T>(a - b), value<T>(a + value<T>(-b)))) return "a - b = a + (-b)";
        if (refuted(value<T>(value<T>(a * b) * c), value<T>(a * value<T>(b * c)))) return "associativity of *";
        if (refuted(value<T>(a * one), a) || refuted(value<T>(one * a), a)) return "1 is the identity of *";
        if (refuted(value<T>(a * b), value<T>(b * a))) return "commutativity of *";
        if (refuted(value<T>(a * value<T>(b + c)), value<T>(value<T>(a * b) + value<T>(a * c))))
            return "left distributivity";
        if (refuted(value<T>(value<T>(a + b) * c), value<T>(value<T>(a * c) + value<T>(b * c))))
            return "right distributivity";
        if (!static_cast<bool>((zero == one).is_false())) return "0 differs from 1";
        if ((a == zero).is_false() && refuted(value<T>(a * value<T>(one / a)), one)) return "a * (1 / a) = 1";
        if ((b == zero).is_false() && refuted(value<T>(value<T>(a / b) * b), a)) return "(a / b) * b = a";
        return nullptr;
    });
}

// V over K: vectors drawn by `draw_vector`, scalars by `draw_scalar`, both functions of an index
// taken by value, as above.
template <class V, class K, class SampleV, class SampleK>
    requires vector_space<V, K>
report check_vector_space(SampleV draw_vector, SampleK draw_scalar, options const& opts = {}) {
    return detail::run_cases(
        opts,
        [&](std::size_t i) {
            return detail::vector_case_samples<V, K, SampleV, SampleK>(draw_vector, draw_scalar, opts.seed, i);
        },
        [](auto const& s) { return detail::vector_space_laws<V, K>(s); });
}

// A over K: the ring axioms on elements, the vector space axioms on elements and scalars, and the
// compatibility k(ab) = (ka)b = a(kb).
template <class A, class K, class SampleA, class SampleK>
    requires algebra_over<A, K>
report check_algebra_over(SampleA draw_element, SampleK draw_scalar, options const& opts = {}) {
    return detail::run_cases(
        opts,
        [&](std::size_t i) {
            return detail::vector_case_samples<A, K, SampleA, SampleK>(draw_element, draw_scalar, opts.seed, i);
        },
        [](auto const& s) -> char const* {
            if (char const* broken = detail::ring_laws<A>(s.vectors)) return broken;
            if (char const* broken = detail::vector_space_laws<A, K>(s)) return broken;
            using detail::value;
            A const& a = s.vectors.a;
            A const& b = s.vectors.b;
            K const& k = s.scalars.a;
            A const product = value<A>(a * b);
            if (value<A>(k * product) != value<A>(value<A>(k * a) * b)) return "k(ab) = (ka)b";
            if (value<A>(k * product) != value<A>(a * value<A>(k * b))) return "k(ab) = a(kb)";
            return nullptr;
        });
}

} // namespace lever::conformance
