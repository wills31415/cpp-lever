// The frame of the conformance suites (charter §4.6, §7.3; design/decisions.md S3): a report, the
// options of a run, and the loop over cases that stops at the first counterexample. The suites
// themselves belong to the libraries of their notions (structures in <lever/algebra/conformance.hpp>,
// set operations in <lever/sets/conformance.hpp>, measures in <lever/measure_theory/conformance.hpp>);
// the frame is in the core so that every stratum can use it. Not included by <lever/core.hpp>
// (design/decisions.md S4: <string> is paid by the tests only).
#pragma once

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

// Runs `law(draw(c)) -> char const*` (nullptr: holds) on every case c; stops at the first failure,
// reported with `draw(c).where()`, which names the samples of the case.
template <class Draw, class Law>
report run_cases(options const& opts, Draw const& draw, Law const& law) {
    report r;
    for (std::size_t i = 0; i < opts.cases; ++i) {
        auto const s = draw(i);
        ++r.cases;
        if (char const* axiom = law(s)) {
            r.passed = false;
            r.failure = std::string(axiom) + " fails for " + s.where();
            return r;
        }
    }
    return r;
}

} // namespace detail

} // namespace lever::conformance
