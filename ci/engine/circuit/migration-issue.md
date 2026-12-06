---
title: "CI anomaly: release pull request green in a dispatched run, blocked as a pull request"
labels: ci-anomaly
---

Carried over from `design/ci-incidents.md` (entry "release PR #12: green in a dispatched run, blocked
as a pull request", status watched), when the living record of CI anomalies moved to issues
(`design/decisions.md`, S25). It stays open until the runs of the next release pull request start
without approval; the archive of that release then records it.

## Symptom

- **Kind**: green pull request blocked (found by reading, before the detector existed)
- **Pull request**: #12 (release 0.1.0), opened and updated by the workflow token
- **Runs**: 47664221617 (CI, `workflow_dispatch`, green); 47664222900 (CI) and 47664222969
  (Circuit), `pull_request`, `action_required`
- **Detail**: #12 showed `BLOCKED` while `Summary` succeeded on its head `3bdccb9` in run
  47664221617, dispatched by the reconciliation; its two `pull_request` runs (CI 47664222900,
  Circuit 47664222969) waited for approval (`action_required`).

## Cause

Confirmed: a required check is satisfied, for a pull request, only by a run of the pull request's own
event; a run dispatched on the same commit does not count. Once the user approved the waiting runs of
the next head `2a55482` (CI 47668705862, Circuit 47668705883), #12 became `CLEAN` and was merged
(0.1.0 published, 2026-12-06 15:58 UTC). A push by the workflow token (the
release branch, or the reconciliation's update of a branch) starts `pull_request` runs that wait for
approval: the reconciliation's dispatch can never unblock such a pull request. This was also the cause
of the block of #41.

## Action

0.1.0 merged after the user approved the waiting runs. Then (decided by the user, #52) the circuit
writes as a GitHub App installed on this repository only: the release and watch workflows push and
open their pull requests with its installation token, the reconciliation updates branches with it, so
`pull_request` runs start without approval. The reconciliation no longer dispatches the CI of a pull
request (a dispatched run cannot satisfy the required check): a head without a run of its pull
request, or with one held for approval, is reported (log and one comment per head). The app's key
never reaches code under review (`ci/engine/secret_scope.py`, in the plan job); auto-merge is for
authors with write access, never a bot (`ci/engine/circuit/README.md`, "The circuit's writer").

To confirm before closing: the `CI` and `Circuit` runs of the next release pull request start without
approval (none `action_required`), opened and pushed by the app's bot. While this issue is open, that
release pull request's `Summary` fails at its release gate, by design: closing this issue, once
confirmed, re-runs it.
