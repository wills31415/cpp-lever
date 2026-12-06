# CI incidents

Every abnormal event of the CI or of the circuit, logged as soon as it is noticed: where, symptom
(with figures), cause, action, status (open, watched, closed). Open and watched entries are
reviewed at the end of each work session.

## 2026-12-06 — PR #1, Verification · MSVC: compiler flags rewritten into paths

- **Symptom**: CMake's compiler check failed; the command line showed
  `C:/Program Files/Git/fsanitize=address`.
- **Cause**: Git Bash (MSYS) rewrites arguments that look like POSIX paths, here
  `-DCMAKE_CXX_FLAGS=/fsanitize=address`.
- **Action**: `MSYS2_ARG_CONV_EXCL='*'` in `ci/adapters/cpp/build.sh`; ASan with MSVC also needs
  no `/RTC1`, no incremental linking, and its runtime on `PATH`.
- **Status**: closed (run 47591720105 green).

## 2026-12-06 — PR #1, Verification · MSVC: job hanging in the tests

- **Symptom**: "Build and test" still running after 4 minutes (other jobs: under 1 min 40 s);
  logs unavailable while the job runs; run cancelled by the next push.
- **Cause (probable)**: the debug C runtime reports `abort()` (termination test of the `enforce`
  contract semantic) in a dialog box that waits for a click.
- **Action**: the test sends the report to stderr (`_set_abort_behavior`, `_CrtSetReportMode`);
  `ctest --timeout 300` and a 120 s timeout in `cmake/expect_termination.cmake`, so a hanging test
  fails instead of holding the job until its 60-minute limit.
- **Status**: closed (run 47591720105: Verification · MSVC green).

## 2026-12-06 — PR #2, Release · Clang 18 (both architectures): module scanning

- **Symptom**: every compilation failed at `CMAKE_CXX_COMPILER_CLANG_SCAN_DEPS-NOTFOUND`; Clang 23,
  GCC and Apple Clang passed. Not seen in PR #1, whose bootstrap sample had no Clang 18 job.
- **Cause**: with C++20 or later and Ninja, CMake scans sources for modules by default and needs
  `clang-scan-deps`, which Ubuntu ships in `clang-tools-18`, not in `clang-18`.
- **Action**: `CMAKE_CXX_SCAN_FOR_MODULES OFF` (no modules, charter §5.4).
- **Status**: closed (run 47592170635: 25 jobs green).

## 2026-12-06 — after PR #3, Release: the release pull request is refused

- **Symptom**: the Release workflow (push on `main`, then dispatch by the reconciliation) failed:
  `GitHub Actions is not permitted to create or approve pull requests (createPullRequest)`.
  `release/next` was pushed; no pull request.
- **Cause**: repository setting "Allow GitHub Actions to create and approve pull requests" off
  (`can_approve_pull_request_reviews: false`). The automatic release PR (charter §7.2) and the
  platform watch need it.
- **Action**: enabling it is the owner's decision (left to the user). Meanwhile `release.py` ends
  with a warning that says what to enable, instead of failing every reconciliation.
- **Status**: closed (setting enabled by the user; the release PR #12 opened by itself).

## 2026-12-06 — PR #2: Python bytecode caches committed

- **Symptom**: five `__pycache__/*.pyc` files entered `main` with PR #2.
- **Cause**: `.gitignore` did not list `__pycache__/` before PR #3; the files were added with the
  engine.
- **Action**: `__pycache__/` ignored (PR #3), files untracked (this PR).
- **Status**: closed.

## 2026-12-06 — PR #3: commit pushed after the auto-merge

- **Symptom**: a commit pushed to `circuit` a few seconds after the auto-merge recreated the
  deleted branch on GitHub, outside any PR.
- **Cause**: the auto-merge fired on the green `Summary` while the commit was being prepared.
- **Action**: remote branch deleted; the commit moved to the next PR. Rule kept by construction:
  once `Summary` is green the PR is finished; later work goes to a new branch.
- **Status**: closed.

## 2026-12-06 — PR #4: green PR blocked by a cancelled duplicate run

- **Symptom**: `Summary` green (run 47592777922) but the PR stayed `BLOCKED`; a second `Summary`,
  failed, came from run 47592778007 on the same commit, cancelled by the concurrency group.
- **Cause**: `gh pr create --label` emits `opened` then `labeled`; both started the CI on the same
  commit. The cancelled run's `Summary` (which runs `always()`) failed, and a failed required check
  on the head commit blocks the merge whatever the other run says. Letting a cancelled run skip
  `Summary` is not an option: a skipped required check counts as passed.
- **Action**: no CI run on label events; a label change starts the reconciliation, which re-runs
  the same run when it failed only on the pull request rules and these now pass.
- **Status**: closed (every PR since #5 opened with its label ran CI once per commit).

## 2026-12-06 — PR #10, Verification · GCC 16 (x86-64 and arm64): flush not detected

- **Symptom**: `core.subnormals` failed only under GCC 16 at `-O1` with sanitizers: the check run
  after setting the flush-to-zero mode still saw subnormals. Every other configuration passed.
- **Cause (probable)**: the compiler does not model the floating-point mode as a dependency
  (GCC ignores `FENV_ACCESS`); without a barrier it may move the check's volatile reads across
  `_mm_setcsr` / `msr fpcr`.
- **Action**: compiler memory barriers around the mode switch were not enough (reproduced in
  the pinned GCC 16 image: `-O1` fails, `-O0` and `-O2` pass; the assembly shows the check's
  arithmetic placed independently of `ldmxcsr`). The result is now stored in a `volatile` before the
  barrier that precedes the restore: it must be computed under the flushing mode. GCC 16 passes
  from `-O0` to `-O3`, with and without sanitizers.
- **Status**: closed (run 47595143510: 25 jobs green).

## 2026-12-06 — Release PR #12: CI run waiting for approval

- **Symptom**: the CI run of the release PR, opened by the workflow token, ended
  `action_required` (waiting for an approval that nobody gives); the reconciliation counted it as
  a run and dispatched nothing.
- **Cause**: GitHub holds `pull_request` runs triggered by the Actions bot for approval.
- **Action**: run dispatched by hand once; `reconcile.py` no longer counts `action_required` runs,
  so it dispatches the CI itself.
- **Status**: closed with this change.

## 2026-12-06 — PR #23: two runs on one commit after a push (race with the reconciliation)

- **Symptom**: after a push to `algebra`, the `pull_request` run (03:58:32) and a `workflow_dispatch`
  run (03:58:37) started on the same commit; the second cancelled the first (same concurrency
  group). Its `Summary` did not run this time, so nothing blocked; had it run, the merge would have
  been blocked as in PR #4.
- **Cause**: a reconciliation running at that moment saw the new head before GitHub registered its
  `pull_request` run, and dispatched one.
- **Action**: before dispatching, the reconciliation waits up to 60 s for a run of the head to show
  up.
- **Status**: closed (no duplicate run since, PRs #24 to #31).

## 2026-12-06 — integer branch, MSVC: exceptions without unwind semantics

- **Symptom**: the first tests that throw (`std::domain_error`) gave warning C4530 ("C++ exception
  handler used, but unwind semantics are not enabled"), an error under `/WX`, in the three MSVC jobs.
- **Cause**: `ci/adapters/cpp/build.sh` passes `-DCMAKE_CXX_FLAGS=…`, which replaces CMake's MSVC
  defaults (`/DWIN32 /D_WINDOWS /EHsc /GR`); no test had used exceptions before.
- **Action**: the adapter restores the MSVC defaults in front of each variant's flags.
- **Status**: closed (run 47609740035, MSVC green).

## 2026-12-06 — elementary branch: references that depend on the machine

- **Symptom**: the References job regenerated `tests/elementary/vectors.hpp` and found it different
  from the committed file, generated on macOS.
- **Cause**: the generator chose some cases with the platform's libm (`2.0 ** t`, which calls C
  `pow`, and `math.log`): glibc and macOS differ by an ulp on some arguments, so the cases differed.
- **Action**: those calls go through mpmath, correctly rounded, the same everywhere; one line of the
  vectors changed. Rule for every generator: only exact or correctly rounded operations choose cases.
- **Status**: closed (run 47620887713: References green).

## 2026-12-06 — elementary branch, MSVC: another NaN at compile time

- **Symptom**: `static_assert`s comparing NaN bit patterns failed with MSVC only (binary32 results).
- **Cause**: narrowing a binary64 NaN with `static_cast<float>` in constant evaluation gave MSVC a
  NaN with other bits than the hardware conversion (charter R3: same bits everywhere).
- **Action**: `to_float` narrows a NaN bit by bit with the hardware's rule (sign and the 23 leading
  fraction bits, quiet bit set).

## 2026-12-06 — PR #31, Verification · MSVC: a hang counted as a termination, then a 60-minute timeout

- **Symptom**: the job exceeded its 60-minute limit in "Build and test"; each
  `fpa.subnormals_refused.*` test took exactly 120 s and "passed", and the new-test repetition (×5)
  multiplied it. The same job took 7 minutes on the branch before (no repetition there).
- **Cause**: the debug C runtime of MSVC shows a dialog box on `abort()`; only the contract test
  suppressed it (incident of PR #1). The termination script killed the hung test at its 120 s
  timeout and counted the kill as the expected termination.
- **Action**: every MSVC test executable reports `abort()` on stderr (`tests/support/
  windows_abort.cpp`, linked by `lever_test_options`); a timeout is now a failure of a termination
  test, never a pass.
- **Status**: closed (run 47620887713, MSVC green).

## 2026-12-06 — PR #41: green but blocked after the reconciliation updated the branch

- **Symptom**: `main` moved while #41 was open; the circuit rules failed ("2 commit(s) behind"), the
  reconciliation updated the branch and dispatched CI on the new head, and `Summary` passed on that
  head; the PR stayed `BLOCKED` with auto-merge enabled.
- **Cause**: the ruleset of `main` requires extra approval for unattributed changes; the head commit
  of the update is written by `github-actions[bot]` (the reconciliation's `GITHUB_TOKEN`), so the
  PR waits for an approval that no one in the circuit gives.
- **Action**: a commit by the PR's author on top of the bot's merge (this entry): #41 merged as soon
  as its run was green. Until then, a PR the reconciliation updates gets the author's commit (merge
  `main` locally rather than wait for the bot). The durable choice (the rule, or the identity the
  reconciliation updates branches with) is a repository setting, the user's decision.
- **Status**: closed (2026-12-06): the user removed the extra approval for unattributed changes
  from the ruleset of `main`; a branch the reconciliation updates merges on a green run.

## 2026-12-06 — PR #42: a merge of `main` committed with its conflicts unresolved

- **Symptom**: the merge of `main` into `sets` (before opening #42) stopped on two conflicts
  (`ci/project/compile_budget.yml`, `design/decisions.md`); the next scripted `git commit -a`
  committed the merge with its markers, and it was pushed with the PR. Nothing in the CI looked for
  them.
- **Action**: auto-merge disabled on #42 at once, the conflicts resolved in a new commit (both sides
  kept, S20 then S21); `ci/engine/conflict_markers.sh` now runs first in the plan job and fails on
  any committed marker.
- **Status**: closed once the check is merged.

## 2026-12-06 — branch `probability-laws`, Release · MSVC: the beta law built with a wrong shape

- **Symptom**: `probability.vectors_gamma` failed on MSVC Release only (1,185 cases): every function of
  the beta and Fisher F laws, exact moments included, as if the second parameter equalled the first.
- **Cause**: an optimizer defect of MSVC (VS 18, `cl` 14.52): the members assigned in the constructor's
  body after default construction, the constructor inlined into the test's loop. Bisected with
  temporary probes on a branch `msvc-probe` (never merged): isolated constructions, the same lambdas on
  two cases, `static_assert`s and designators were all right; the loop over every case was not.
- **Action**: beta and Fisher F build every member in the initializer list (design/decisions.md S24).
- **Status**: closed (probe run 47657542862: the vectors pass on MSVC Release).

## 2026-12-06 — branch `mdarray-axes` (before #41), MSVC: C2248 in position comparisons

- **Symptom**: the three MSVC jobs failed to compile `include/lever/mdarray/position.hpp` (C2248,
  `values_` private) on the branch's full run (47639487105); Clang and GCC were green.
- **Cause**: hidden friends of one specialization (`mdposition<N, I>`, `mddisplacement<N, D>`) read the
  private members of another specialization (other component type); the standard does not allow it,
  MSVC enforces it.
- **Action**: comparisons and the position difference read the public components
  (`component_unchecked`); the pitfall added to the transplant instructions.
- **Status**: closed (run 47640195994 green, then #41).

## 2026-12-06 — branch `sets` (before #42), MSVC: C4146 and C2131

- **Symptom**: run 47640483872: Release and Verification · MSVC failed on `sets/interval.hpp` (C4146,
  unary minus on an unsigned type); after the fix, run 47641408987: Verification · MSVC failed on a
  `static_assert` of `tests/measure_theory/measures.cpp` (C2131, "allocated storage not deallocated").
- **Cause**: C4146 in the dead branch of a `?:` for unsigned types; C2131 from the constant evaluation
  of MSVC's debug runtime with a `?:` between two exact values (`rational`) in the affine map, isolated
  by checking each measure in its own `static_assert`.
- **Action**: `if constexpr` for the unsigned case; `if` instead of `?:` between values of
  non-trivially destructible types; both pitfalls added to the transplant instructions.
- **Status**: closed (run 47642020714 green, then #42).

## 2026-12-06 — branch `mdarray-masks` (before #44), Release and FMA: optimizer warnings as errors

- **Symptom**: run 47645468959 of the branch: every Release and FMA job of Clang, Apple Clang and GCC 16
  failed; the debug builds (local and CI) were green. Clang: "loop not vectorized" (`-Wpass-failed`)
  at the user's call site; GCC 16 (`-O2 -march=x86-64-v3`): `-Warray-bounds` on a 6-term operand.
- **Cause**: the forced vectorization hint applied to mask loops, which branch (integers compared on
  their values); GCC's false positive on the dead 8-accumulator version of a pairwise leaf. The
  transplant had been validated in debug builds only.
- **Action**: no forced hint for truth values; the false positive silenced around `pairwise_leaf`
  (design/decisions.md S22); every transplant now also validates a local Release build and the FMA
  job's flags in the GCC 16 container.
- **Status**: closed (run 47646495331 green, then #44).
