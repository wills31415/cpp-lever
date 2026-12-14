// The frame of the conformance suites (charter §4.6, §7.3; design/decisions.md S3, S62): a report,
// the options of a run, and the loop over cases that stops at the first counterexample. The suites
// themselves belong to the libraries of their notions (structures in <lever/algebra>, set operations
// in <lever/sets>, measures in <lever/measure_theory>); the frame is in the core so that every
// stratum can use it.
//
// A report is data, not a text (S62: no <string>, so the suites cost nothing to the users of a
// structure): the axiom that failed, and the indices of the samples of its counterexample, from
// which the generators the test gave draw the values again. Whoever shows it composes the message:
//
//     auto const report = lever::conformance::check_field<gf7>(draw);
//     if (!report) {                    // "<axiom> fails for the samples of indices i, j, k"
//         std::printf("%s fails for", report.axiom);
//         for (auto const& group : report.counterexample.groups) {
//             for (std::size_t i = 0; i < group.count; ++i) {
//                 std::printf("%s %llu", i == 0 ? group.what : ",", static_cast<unsigned long long>(group.indices[i]));
//             }
//         }
//     }
#pragma once

#include <cstddef>
#include <cstdint>

namespace lever::conformance {

// Some samples of a counterexample: what they are ("the samples of indices", "the point of index";
// nullptr for no group) and the indices they were drawn at.
struct sample_group {
    char const* what = nullptr;
    std::uint64_t indices[3] = {};
    std::size_t count = 0;
};

// The samples of the case that refuted an axiom, in at most two groups (vectors and scalars, sets
// and points).
struct counterexample {
    sample_group groups[2] = {};
};

struct report {
    bool passed = true;
    std::size_t cases = 0;                          // tuples of samples checked
    char const* axiom = nullptr;                    // the first axiom that failed; nullptr when passed
    conformance::counterexample counterexample{};   // the samples it failed for

    explicit operator bool() const noexcept { return passed; }
};

struct options {
    std::size_t cases = 256;
    std::uint64_t seed = 0;
};

namespace detail {

// Runs `law(draw(c)) -> char const*` (nullptr: holds) on every case c; stops at the first failure,
// reported with `draw(c).where()`, the samples of the case.
template <class Draw, class Law>
report run_cases(options const& opts, Draw const& draw, Law const& law) {
    report r;
    for (std::size_t i = 0; i < opts.cases; ++i) {
        auto const s = draw(i);
        ++r.cases;
        if (char const* axiom = law(s)) {
            r.passed = false;
            r.axiom = axiom;
            r.counterexample = s.where();
            return r;
        }
    }
    return r;
}

} // namespace detail

} // namespace lever::conformance
