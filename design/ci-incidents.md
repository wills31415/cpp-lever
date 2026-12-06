# CI incidents

The archive of every defect of the CI or of the circuit themselves: a wrong verdict (a failure that
is not the code's, a pass that should have failed), a hang or a timeout, a missing, duplicated or
lost run, a merge blocked or let through wrongly, a gap a check should have covered. A run that
fails because the code is wrong is the CI doing its job: its lesson goes with the code
(design/decisions.md), not here.

**The living record is an issue, this file is its archive** (design/decisions.md, S25). Each defect
is one issue labelled `ci-anomaly` (`anomalies.label` in `ci/circuit.yml`), with three sections:
Symptom, Cause, Action.

- The detector opens it when the anomaly happens (`ci/engine/circuit/anomalies.py`: at the end of
  each CI run; the reconciliation for an open pull request left blocked; a daily sweep for a missed
  event), with the Symptom prefilled; a new occurrence of the same kind on the same job (or pull
  request) is a comment of the open issue. A defect found by reading is opened by hand from the
  issue template "CI anomaly".
- Closing an issue means it is explained: one closed with an empty Cause or Action is reopened.
- The CI of the release pull request, and of it only, fails while an issue is open; closing the
  last one re-runs its `Summary` job.
- Each release appends here, in the release pull request, one entry per issue closed since the
  previous one, not yet archived (title, date, link to the issue, Symptom, Cause, Action, status
  with the closing reference). Only the issues opened by the circuit or by a person with write
  access count, for the gate and here. A correction is a new issue, not an edit of an entry.

The entries before the first archived issue were written by hand, before the issues (the detector
never reports a run id they cite). The last of them, the release PR #12 entry, watched when this changed,
continues as the first `ci-anomaly` issue and will be archived with it.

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

- **Symptom**: after a push to `algebra`, the `pull_request` run (03:58:32, run 47605886803) and a
  `workflow_dispatch` run (03:58:37, run 47605892459) started on the same commit; the second cancelled the first (same concurrency
  group). Its `Summary` did not run this time, so nothing blocked; had it run, the merge would have
  been blocked as in PR #4.
- **Cause**: a reconciliation running at that moment saw the new head before GitHub registered its
  `pull_request` run, and dispatched one.
- **Action**: before dispatching, the reconciliation waits up to 60 s for a run of the head to show
  up.
- **Status**: closed (one more duplicate in PR #25, from a reconciliation started before this fix
  was merged: see the entry of the anomaly detector below; none since).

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

- **Symptom**: the job exceeded its 60-minute limit in "Build and test" (run 47617042469); each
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
  head (run 47640992529, 11:00:26); the PR stayed `BLOCKED` with auto-merge enabled (10.5 minutes
  between that green run and the merge, which needed the commit below).
- **Cause** (corrected after the release PR's block, see that entry): the update pushed by
  `github-actions[bot]` (the reconciliation's `GITHUB_TOKEN`) started a `pull_request` run waiting for
  approval (47640900909), and the run the reconciliation dispatched instead (47640992529) does not
  count for the pull request's required check. The extra approval for unattributed changes, removed
  from the ruleset, was not the blocker.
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
- **Status**: closed (#43 merged: the check runs first in the plan job).

## 2026-12-06 — PRs #3 and #25: duplicate runs found by the anomaly detector

- **Symptom**: the first report of `ci/engine/circuit/anomalies.py` over the day found two
  duplicate runs never logged. PR #3: two `pull_request` runs on `adc969c9` (runs 47592453424,
  cancelled, and 47592453519). PR #25: the `pull_request` run 47606822454 (04:09:46), cancelled by
  the dispatched run 47606830300 (04:09:52) on the same commit `dcb829d6`.
- **Cause**: PR #3, the `opened` then `labeled` events of `gh pr create --label` (the cause of the
  PR #4 entry, fixed there). PR #25, the race of the PR #23 entry: the reconciliation that
  dispatched (`workflow_run` on `1beb6904`, started 04:08:35) ran the code from before PR #24's
  fix, merged at 04:08:35.
- **Action**: none beyond those entries' fixes; the detector now finds such runs by itself.
- **Status**: closed (no duplicate run after PR #25 in the history read).

## 2026-12-06 — the reconciliation could never re-run a run that failed only at the rules

- **Symptom**: found by reading, while writing the anomaly detector: in run 47640833899 (#41, branch
  behind `main`), the plan failed at "Circuit rules" and `Summary` failed with it; the
  reconciliation's `rerun_if_rules_fixed` returns as soon as a failed step is not the rules step, so
  `Summary`'s own failed step made it give up. It did not matter so far: every PR was opened with its
  label, and #41 was updated and re-dispatched instead.
- **Cause**: the required check that aggregates the other jobs fails with them; the test counted its
  step as a failure of its own.
- **Action**: `failed_only_at_rules` (`ci/engine/circuit/reconcile.py`) sets aside the required check
  whose failure is derived from another job's, as the detector does; unit-tested.
- **Status**: closed once merged.

## 2026-12-06 — release PR #12: green in a dispatched run, blocked as a pull request

- **Symptom**: #12 (opened and updated by the workflow token) showed `BLOCKED` while `Summary`
  succeeded on its head 3bdccb9 in run 47664221617, dispatched by the reconciliation; its two
  `pull_request` runs (CI 47664222900, Circuit 47664222969) waited for approval (`action_required`).
- **Cause** (confirmed): a required check is satisfied, for a pull request, only by a run of the pull
  request's own event; a run dispatched on the same commit does not count. Once the user approved the
  waiting runs of the next head 2a55482 (CI 47668705862, Circuit 47668705883), #12 became `CLEAN` and
  was merged (0.1.0 published, 15:58 UTC). A push by the workflow token (the release branch, or the
  reconciliation's update of a branch) starts `pull_request` runs that wait for approval: the
  reconciliation's dispatch can never unblock such a pull request. This was also the cause for #41
  (see its entry).
- **Action**: 0.1.0 merged after the user approved the waiting runs. Then (decided by the user) the
  circuit writes as a GitHub App installed on this repository only: the release and watch workflows
  push and open their pull requests with its installation token, the reconciliation updates branches
  with it, so `pull_request` runs start without approval. The reconciliation no longer dispatches
  the CI of a pull request (a dispatched run cannot satisfy the required check): a head without a
  run of its pull request, or with one held for approval, is reported (log and one comment per
  head). The app's key never reaches code under review (`ci/engine/secret_scope.py`, in the plan
  job); auto-merge is for authors with write access, never a bot. `ci/engine/circuit/README.md`,
  "The circuit's writer".
- **Status**: watched, carried over to issue #54 (the living record since S25): to be confirmed by the
  next release PR's runs starting without approval.
