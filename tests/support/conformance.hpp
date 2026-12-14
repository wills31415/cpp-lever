// The message of a conformance report (design/decisions.md S62): a report is data — the axiom that
// failed and the indices of its samples —; the tests compose its text here, where <string> costs
// only them: "<axiom> fails for the samples of indices i, j, k", "… the vectors of indices i, j, k
// and the scalars of indices l, m, n". Empty for a report that passed.
#pragma once

#include <lever/notions/core/conformance.hpp>

#include <cstddef>
#include <string>

namespace lever::test {

inline std::string failure(lever::conformance::report const& report) {
    if (report.passed) {
        return {};
    }
    std::string text = std::string(report.axiom) + " fails for ";
    bool first = true;
    for (auto const& group : report.counterexample.groups) {
        if (group.what == nullptr) {
            continue;
        }
        text += first ? "" : " and ";
        first = false;
        text += group.what;
        for (std::size_t i = 0; i < group.count; ++i) {
            text += (i == 0 ? " " : ", ") + std::to_string(group.indices[i]);
        }
    }
    return text;
}

} // namespace lever::test
