# CI incidents

The index of every defect of the CI or of the circuit themselves: a wrong verdict (a failure that
is not the code's, a pass that should have failed), a hang or a timeout, a missing, duplicated or
lost run, a merge blocked or let through wrongly, a gap a check should have covered. A run of a pull
request that fails because the code is wrong is the CI doing its job: its lesson goes with the code
(design/decisions.md), not here; a background run that fails on `main` always is an incident (main
receives only green pull requests).

**The record is the issue, this file is its index** (design/decisions.md, S25 and S41). Each defect
is one issue labelled `ci-anomaly` (`anomalies.label` in `ci/circuit.yml`) with its Symptom, Cause
and Action, opened by the detector when it happens (`ci/engine/circuit/anomalies.py`) or by hand
from the issue template "CI anomaly"; closing it means it is explained, and the release waits while
one is open (`ci/engine/circuit/README.md`, "Anomaly issues"). Each release appends here, in the
release pull request, one line per issue closed since the previous one: the date it was opened, its
title, what closed it, the issue. Only the issues opened by the circuit or by a person with write
access count. A correction is a new issue, not an edit of a line.

The first entries were written by hand, before the issues; their full text (Symptom, Cause, Action,
Status) is in the history: `git show de88255:design/ci-incidents.md`.

| Opened | Incident | Fixed by | Issue |
|---|---|---|---|
| 2026-12-06 | PR #1, Verification · MSVC: compiler flags rewritten into paths | `MSYS2_ARG_CONV_EXCL` in the adapter's build; ASan's needs with MSVC | — |
| 2026-12-06 | PR #1, Verification · MSVC: job hanging in the tests | reports to stderr; `ctest --timeout`, a timeout for termination tests | — |
| 2026-12-06 | PR #2, Release · Clang 18 (both architectures): module scanning | `CMAKE_CXX_SCAN_FOR_MODULES OFF` | — |
| 2026-12-06 | after PR #3, Release: the release pull request is refused | repository setting enabled by the user; a warning meanwhile | — |
| 2026-12-06 | PR #2: Python bytecode caches committed | `__pycache__/` ignored | — |
| 2026-12-06 | PR #3: commit pushed after the auto-merge | later work on a new branch, by construction | — |
| 2026-12-06 | PR #4: green PR blocked by a cancelled duplicate run | no CI run on label events; the reconciliation re-runs the same run | — |
| 2026-12-06 | PR #10, Verification · GCC 16: flush not detected | the mode switch and its check kept apart from the optimizer | — |
| 2026-12-06 | Release PR #12: CI run waiting for approval | the reconciliation ignores runs held for approval | — |
| 2026-12-06 | PR #23: two runs on one commit after a push | the reconciliation waits for the head's run before acting | — |
| 2026-12-06 | integer branch, MSVC: exceptions without unwind semantics | the MSVC defaults restored before each variant's flags | — |
| 2026-12-06 | elementary branch: references that depend on the machine | reference cases chosen by exact or correctly rounded operations | — |
| 2026-12-06 | elementary branch, MSVC: another NaN at compile time | `to_float` narrows a NaN bit by bit | — |
| 2026-12-06 | PR #31, Verification · MSVC: a hang counted as a termination | `abort()` reported on stderr; a timeout fails a termination test | — |
| 2026-12-06 | PR #41: green but blocked after the reconciliation updated the branch | the extra approval removed from the ruleset of `main` (user) | — |
| 2026-12-06 | PR #42: a merge of `main` committed with its conflicts unresolved | `conflict_markers.sh` first in the plan job | — |
| 2026-12-06 | PRs #3 and #25: duplicate runs found by the anomaly detector | the fixes of PR #3 and #23; the detector finds them now | — |
| 2026-12-06 | the reconciliation could never re-run a run that failed only at the rules | the aggregating required check set aside, as the detector does | — |
| 2026-12-06 | probability.statistics at 94 % of its 300 s limit under MSVC Verification, then a timeout | split per law family; slow tests reported | [#56](https://github.com/wills31415/cpp-lever/issues/56) |
| 2026-12-06 | the branch of a pull request merged by the workflow token is not deleted | the reconciliation deleted them; since S41 the app merges | [#60](https://github.com/wills31415/cpp-lever/issues/60) |
| 2026-12-06 | release pull request green in a dispatched run, blocked as a pull request | the circuit writes as a GitHub App (#52) | [#54](https://github.com/wills31415/cpp-lever/issues/54) |
| 2026-12-08 | runner lost during a job, `Release · Apple Clang · macos-x86_64` | closed by hand | [#87](https://github.com/wills31415/cpp-lever/issues/87) |
| 2026-12-08 | a failed background run is neither reported nor analysed | closed by hand | [#85](https://github.com/wills31415/cpp-lever/issues/85) |
| 2026-12-08 | green pull request blocked, #93 | [#95](https://github.com/wills31415/cpp-lever/pull/95) | [#94](https://github.com/wills31415/cpp-lever/issues/94) |
| 2026-12-10 | the matrix report issue has no label | [#113](https://github.com/wills31415/cpp-lever/pull/113) | [#112](https://github.com/wills31415/cpp-lever/issues/112) |
| 2026-12-11 | job stopped at its time limit, `FMA · Apple Clang · macos-x86_64` | closed by hand | [#140](https://github.com/wills31415/cpp-lever/issues/140) |
| 2026-12-11 | run re-run after a failure, #139 | closed by hand | [#141](https://github.com/wills31415/cpp-lever/issues/141) |
| 2026-12-11 | the Daily runs late or not at all, and the matrix report waits for it | closed by hand | [#143](https://github.com/wills31415/cpp-lever/issues/143) |
| 2026-12-11 | apt index of the Ubuntu mirror refused during a sync, #146 | closed by hand | [#147](https://github.com/wills31415/cpp-lever/issues/147) |
| 2026-12-11 | run re-run after a failure, #146 | closed by hand | [#148](https://github.com/wills31415/cpp-lever/issues/148) |
| 2026-12-11 | unstable verdict, `Release · Clang 18 · linux-x86_64` | closed by hand | [#149](https://github.com/wills31415/cpp-lever/issues/149) |
| 2026-12-11 | unstable verdict, `Verification · Clang 23 · linux-x86_64` | closed by hand | [#150](https://github.com/wills31415/cpp-lever/issues/150) |
| 2026-12-14 | the repetition of every test saturates the Linux runners with core dumps, #154 | closed by hand | [#155](https://github.com/wills31415/cpp-lever/issues/155) |
| 2026-12-14 | job stopped at its time limit, `Release · Clang 18 · linux-arm64` | closed by hand | [#156](https://github.com/wills31415/cpp-lever/issues/156) |
| 2026-12-14 | job stopped at its time limit, `Verification · MSVC · windows-x86_64` | closed by hand | [#157](https://github.com/wills31415/cpp-lever/issues/157) |
| 2026-12-14 | run re-run after a failure, #164 | closed by hand | [#166](https://github.com/wills31415/cpp-lever/issues/166) |
| 2026-12-14 | job never acquired by a runner, `FMA · Apple Clang · macos-x86_64` | closed by hand | [#165](https://github.com/wills31415/cpp-lever/issues/165) |
| 2026-12-15 | job left without its runner, `Release · Apple Clang · macos-x86_64` | closed by hand | [#185](https://github.com/wills31415/cpp-lever/issues/185) |
| 2026-12-15 | run re-run after a failure, #184 | closed by hand | [#187](https://github.com/wills31415/cpp-lever/issues/187) |
| 2026-12-15 | job stopped at its time limit, `FMA · Apple Clang · macos-x86_64`, missed by the detector | closed by hand | [#186](https://github.com/wills31415/cpp-lever/issues/186) |
| 2026-12-15 | job stopped at its time limit, `Release · Apple Clang · macos-x86_64` | closed by hand | [#191](https://github.com/wills31415/cpp-lever/issues/191) |
| 2026-12-15 | run re-run after a failure, #190 | closed by hand | [#192](https://github.com/wills31415/cpp-lever/issues/192) |
