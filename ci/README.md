# CI

One file describes the promise; everything else is deduced, checked and automated; the engine is
independent of the project. Design: charter §6 (process, fluidity) and §7 (CI and circuit).

## Layers

| Layer | Where | Knows | Written by |
|---|---|---|---|
| **Project** | `project.yml` | what the library promises: platforms, toolchains and versions, variants | the user, only there |
| **Engine** | `ci/engine/` | generic notions only: platforms, toolchains, variants, property tables, jobs, pools; never a language, a compiler or this project (a test enforces it) | once, extractable into its own repository |
| **Adapter** | `ci/adapters/cpp/` | the C++ language: toolchain capabilities and pinned images, architecture properties, unique jobs, how to set up, build and select tests | once per language |
| **Project checks** | `ci/project/` | checks specific to LEVER (prefixed macros…) | with the library |
| **Platform** | `ci/platform.yml` | provider facts: runners, pools, retirements; each fact dated and sourced | read-only, updated by the platform watch |

`ci/circuit.yml` holds the repository's circuit values (kinds of change, fragments, release
branch); `.github/workflows/` only wires the layers together.

## Determinism

- **Inventory** = F(Project file, declared tables): `ci/engine/inventory.py show` prints it with the
  demand estimate per pool. The reference `ci/inventory.txt` is checked on every PR: changing the
  promise shows the added or removed jobs in the diff. Reducing the inventory means changing the
  promise, never the CI.
- **Content of a job** = G(Project file, diff): `ci/adapters/cpp/select_tests.py` keeps the tests
  whose include closure meets the change; a job with nothing to test still exists and ends at once.
- Within a job: the tests a PR adds or changes run 5 more times (flaky tests show up before the
  merge); the floating-point option tests (§4.1) run in the Release jobs of the latest versions
  only (§7.8).
- No hidden input: explicit versions, declared properties, pinned images (Linux); the provider
  images of macOS and Windows cannot be pinned (declared limit).

## Circuit

One PR at a time towards `main`, labelled `breaking`, `feature`, `fix` or `internal`, with a
changelog fragment `changelog.d/<slug>.<kind>.md`; the plan job checks these rules. Auto-merge
(merge commit) once `Summary` is green; the reconciliation keeps the open PR up to date and
tested; the release PR is assembled from the fragments and merged by the user. Details:
`ci/engine/circuit/README.md`.

## Platform watch

Once a day (workflow `Watch`), `ci/engine/watch.py` asks the adapter for the latest stable version
of each promised toolchain (`ci/adapters/cpp/watch.py`: GCC release tags and the official image,
LLVM releases and apt.llvm.org). A newer one opens a pull request `watch/<toolchain>-<version>`
that moves the latest promised version only (the oldest is the user's choice), pins its container
and regenerates the inventory. It is labelled `watch`: never auto-merged, merging is the user's
decision; closing it declines that version for good. Without `--apply`, a dry run prints the diff.

## Inherited compiler cache

Each configuration job of a PR leaves its ccache directory as an artifact; the next PR starts from
those of the last merged PR (no job runs after a merge), where the toolchain declares the
`compiler-cache` capability. The hit rate is measured in the run summary, for information
(charter §7.6).

## Background runs

When the repository is idle (no CI run for two hours, at most once a day), `background.yml`
dispatches the whole CI on `main`, every test included; a pull request that starts cancels it, and
a failure opens an issue instead of blocking anything (charter §7.4).

## Translations

A translated file names its source and the fingerprint of the source it was translated from
(`<!-- translation-of: design/charter.md sha256:… -->`). The plan job warns when the source has
changed since; `python3 ci/engine/translations.py stamp <file>` records the new fingerprint once the
translation is up to date.

## Summary

`Summary` is the only required check. It reports each job's result and its measured queue and
run times, the critical path and the measured peak of simultaneous jobs.

## Local use

```sh
uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/inventory.py show
python3 -m unittest discover -s ci/adapters/cpp/tests
uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/watch.py   # dry run
```
