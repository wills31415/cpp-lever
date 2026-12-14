# CI

One file describes the promise; everything else is deduced, checked and automated; the engine is
independent of the project. Design: charter §6 (process, fluidity) and §7 (CI and circuit).

## Layers

| Layer | Where | Knows | Written by |
|---|---|---|---|
| **Project** | `project.yml` | what the library promises: platforms, toolchains and versions, variants | the user, only there |
| **Engine** | `ci/engine/` | generic notions only: platforms, toolchains, variants, property tables, jobs, pools; never a language, a compiler or this project (a test enforces it) | once, extractable into its own repository |
| **Adapter** | `ci/adapters/cpp/` | the C++ language: toolchain capabilities and pinned images, architecture properties, unique jobs, how to set up, build and select tests | once per language |
| **Project checks** | `ci/project/` | checks specific to LEVER (prefixed macros, double rule…) | with the library |
| **Platform** | `ci/platform.yml` | provider facts: runners, pools, retirements; each fact dated and sourced | read-only, updated by the platform watch |

`ci/circuit.yml` holds the repository's circuit values (kinds of change, fragments, release
branch); `.github/workflows/` only wires the layers together.

## Double rule

`ci/project/double_rule.py` checks the double rule of charter §5.1 on the include graph of
`include/lever/`, in the Architecture job, blocking: no include against the order of the strata —
from a higher stratum, or between the substrate and the theories (strata M0 and M1), which both
stand on the core and ignore each other (design/decisions.md S69); every dependency between libraries is
declared in `DEPENDS` and every declaration is used, the core excepted, without cycle
(`double_rule.py --write` writes the declarations from the includes: design/decisions.md S64); a
library marked `GENERIC`
includes no library of the strata that is not, except a named specialization, an include line
ending with `// lever: specialization` (design/decisions.md S66), and has a test with types of a
user, `tests/<library>/foreign.cpp`, which includes `tests/support/foreign.hpp` and no concrete
library — or an entry with its reason in `ci/project/foreign_test_exceptions.txt`
(design/decisions.md S67); every header belongs to a declared library (its public header
`lever/<name>`, without extension, and its notions `lever/notions/<name>/…`); the include graph of the
headers has no cycle. The libraries come from CMake, the single source: `lever_add_library` records
domain, stratum, the `GENERIC` mark and `DEPENDS`, and the configure step writes `lever-libraries.json` in the
build tree.

The same job checks the layout of the headers (design/decisions.md S62), blocking: no include between
quotes (a public header may bear the name of a standard one, `<lever/complex>`; quotes would search
the includer's directory first); one public header per library, which holds only includes of
`<lever/…>` and reaches every notion of its library outside the `detail/` directories; no library
named `notions` or by a file name that Windows reserves; and an example includes public headers only,
as a user does. Indicators (depth of the library graph, strongly connected components of the header graph,
headers per
library, and for each library its declared stratum beside the highest one it includes — the stratum is
that of the library's object, charter §5.2 item 7: a wide gap is a placement to look at, not a fault) are printed and shown in the step summary, non-blocking.

## Domains and the index

Each library names its domain — a field of mathematics or of physics, which classifies and documents,
and on which no rule of inclusion bears (design/decisions.md S61) — where it is built,
`lever_add_library(<name> DOMAIN <identifier> …)`. The domains are listed with their titles in
`ci/project/domains.yml`. `ci/project/documentation.py` (plan job, blocking) refuses a domain that is
not listed, and checks that the index of `docs/README.md` and of `docs/README.fr.md`, between
`<!-- index: begin -->` and `<!-- index: end -->`, is the one written from the declarations and from
the first heading of each page; `python3 ci/project/documentation.py --write-index` writes it.

## Version files

The version header is a file of the repository, not a file the build generates: with a bare include
path, without CMake, every header is there (design/decisions.md S62). The circuit's configuration
names it, `version_templates: {<path>: <template>}` in `ci/circuit.yml`: the release pull request
writes it from its template together with `VERSION`, and `ci/engine/circuit/version_files.py` (plan
job, blocking) fails when the two disagree; `--write` writes it.

## Reach of the libraries

`ci/project/reach.py`, in the Plan job, never blocking (design/decisions.md S70): a library declares
what it includes itself, and what it reaches through its dependencies may grow with no change of its
own declaration. For the declarations of the pull request against those of `origin/main`, the step
summary lists every library that reaches a library it did not reach, and the dependencies that bring
it — "`rational` now reaches `floating_point_arithmetic` (through `integer`)" —, or says that none does.

## Compile budget

`ci/project/compile_budget.py` measures the compile time of each library in instructions (charter
§4.3, §7.3), in the Architecture job, blocking: one probe unit per library (`#include
<lever/<library>>`, libraries from `lever-libraries.json`) is compiled with `-std=c++23
-fsyntax-only` under valgrind callgrind, whose count is exact and identical from run to run (the
driver's and the compiler's processes summed). A probe above the budget of its library, a
library without a budget, a budget of what is no library, or a measuring configuration other than
the declared one fails the job. Each library has its budget in `ci/project/compile_budget.yml`,
twice its probe when it was declared or last raised (design/decisions.md S66): a library grows
freely until it doubles its cost, and `compile_budget.py --write`, run in the measuring
configuration, declares the budget of a new library and raises one that is exceeded — the raise
shows in the diff with its date (a budget never bends an interface). The file is a YAML subset,
read without a YAML library. A baseline
probe that includes nothing from LEVER gives the library's own cost (probe minus baseline), shown
with every count in the step summary, for information. Declared limits: the budget is measured
with GCC on Linux only, the Architecture job's configuration; the macOS runner has no instruction
counter (`ci/platform.yml`, `instruction_counters`), and Clang may be added later as a second
measurement. The median compile time is recorded elsewhere (§7.3).

## References

Each family of reference vectors (charter §2.2) has a generator `tools/references/<family>.py`
(deterministic: counter-based streams of a fixed seed) that writes a committed C++ header the tests
read, for example `tests/big_integers/vectors.hpp` from Python's arbitrary-precision `int`. With `--check`,
a generator regenerates in memory and exits 1 if the committed file differs. The References job runs
`--check` for the generators a PR concerns (`ci/project/references.sh`: those whose script or
generated files it changes, every one for an unknown path, a change under `tools/references/` or a run
without a PR; a generated file names its generator in its header), on the host runner, blocking: a
new family needs no change of the CI. A generator uses the standard library and runs with `python3`, or declares its
requirements with pinned versions as inline script metadata (PEP 723, a `# /// script` block) and
runs with `uv run` (`tools/references/elementary.py`, `special.py` and `real.py`: mpmath). The durable reference store of mpmath
values (charter §7.6) needs a dedicated release, the user's decision; until then the mpmath vectors
are committed (design/decisions.md S13).

## Names

The Names job (design/decisions.md S52; `ci/project/names.py`, on the host runner, blocking) reads the
syntax tree of every public header (`tests/core/headers_together.cpp`, parsed by a pinned libclang
with Clang 18's built-in headers) and reports two kinds of conflict: a variable, parameter or alias of
a function body — templates included — that hides a variable of an enclosing namespace (MSVC's C4459,
which GCC and Clang do not report for template bodies: found here in seconds, on every platform; the
internal name is renamed), and two kinds of declaration under one name in one namespace (a type and a
function…; a hidden friend counts in its class's namespace). When both are public, it is a question
of design for the user, whose decision is declared in `ci/project/names.yml` with its number; an
entry whose conflict no longer exists fails the job.

## Determinism

- **Inventory** = F(Project file, declared tables): `ci/engine/inventory.py show` prints it with the
  demand estimate per pool. The reference `ci/inventory.txt` is checked on every PR: changing the
  promise shows the added or removed jobs in the diff. Reducing the inventory means changing the
  promise, never the CI.
- **Content of a job** = G(Project file, diff): `ci/adapters/cpp/select_tests.py` keeps the tests
  whose include closure meets the change; a job with nothing to test still exists and ends at once.
- Within a job: the tests a PR adds or changes run 5 more times, as many at a time as in the first
  pass (flaky tests show up before the merge); the floating-point option tests (§4.1: the refusals of the detectable options, and the
  floating_point_arithmetic tests built a second time under Clang's undetectable ones) run in the Release jobs of the
  latest versions only (§7.8), and the second build is not made elsewhere.
- No hidden input: explicit versions, declared properties, pinned images (Linux); the provider
  images of macOS and Windows cannot be pinned (declared limit).

## Circuit

One PR at a time towards `main`, labelled `breaking`, `feature`, `fix` or `internal`, with a
changelog fragment `changelog.d/<slug>.<kind>.md`; the plan job checks these rules. Merged
(merge commit) by the circuit's app as soon as `Summary` is green; one workflow, `Converge`, brings
the repository back to the wanted state at the end of each CI run, after each merge, each event of
a PR and each closed anomaly issue (and on a schedule GitHub does not guarantee): it rebuilds the release PR (assembled from the fragments,
merged by the user), keeps the open PR up to date and tested, and starts the background runs.
Details: `ci/engine/circuit/README.md`.

## Platform watch

Once a day (workflow `Daily`, job `watch`), `ci/engine/watch.py` asks the adapter for the latest stable version
of each promised toolchain (`ci/adapters/cpp/watch.py`: GCC release tags and the official image,
LLVM releases and apt.llvm.org). A newer one opens a pull request `watch/<toolchain>-<version>`
that moves the latest promised version only (the oldest is the user's choice), pins its container
and regenerates the inventory. It is labelled `watch`: never auto-merged, merging is the user's
decision; closing it declines that version for good. Without `--apply`, a dry run prints the diff.

## Provider images

The macOS and Windows images of the provider cannot be pinned (declared limit of R1, charter
§7.8): every configuration job outside a container writes its image (`ImageOS`, `ImageVersion`)
to the run summary and to an artifact `image-<job id>`. Each day, after the toolchain watch,
`ci/engine/images.py` compares the newest image of each runner in the latest successful CI run
with the last one logged, and logs a change as a comment of the issue "Platform watch: runner
images" (label `watch`; its first comment lists every runner). An older version is not a change
(gradual rollouts); an API failure is reported, never fatal. `--dry-run` prints the comment.

## Timeouts

Each job's timeout is computed on its history (charter §7.3): `ci/engine/timeouts.py` reads the
jobs of the last successful CI runs and gives `clamp(ceil(factor × longest run time), floor,
ceiling)` minutes, or the default for a job without history (rule in the `timeouts` section of
`ci/circuit.yml`; a job that had nothing to test is not a sample). The plan job passes them to
`inventory.py matrix --timeouts` and prints the table; they are content, not inventory. When the
history cannot be read, every job gets the default and the summary says so.

## Inherited compiler cache

Each configuration job of a PR leaves its ccache directory as an artifact; the next PR starts from
those of the last merged PR (no job runs after a merge), where the toolchain declares the
`compiler-cache` capability. The hit rate is measured in the run summary, for information
(charter §7.6).

## Background runs

When the repository is idle (no CI run for two hours, at most once a day), a pass of `Converge`
dispatches the whole CI on `main`, every test included; a pull request that starts cancels it. A
failure blocks no pull request: it is a CI anomaly (signal `main`), and the release waits until it
is explained (charter §7.4).

Statistical tests (charter §7.3, R5; `tests/support/statistics.hpp`, design/decisions.md S16) use
fixed seeds in pull requests; in a background run the configuration jobs set
`LEVER_STATISTICAL_SEED` to the run's number, so each background run draws new samples, and a
rejected hypothesis is tested again on a disjoint suite before the run fails.

## Translations

A translated file names its source and the fingerprint of the source it was translated from
(`<!-- translation-of: design/charter.md sha256:… -->`). The plan job warns when the source has
changed since; `python3 ci/engine/translations.py stamp <file>` records the new fingerprint once the
translation is up to date.

## Provider announcements

Every day the watch confronts the provider's open announcements with what the repository depends
on, inventoried automatically: runner labels and image names (`ci/platform.yml`), the actions the
workflows use, the tools the adapter takes from the images (`image_tools`). Each announcement whose
title names one of them is reported once in the issue "Platform watch: announcements" (charter
§7.4).

## Matrix report

The workflow `report.yml` counts, over the CI runs since the latest release (at most the 300 most
recent), the failures unique to one job (it was the only one to fail in its run attempt) and keeps
the table in one issue, labelled `report` (a standing measurement, not a task): a configuration that
never fails alone catches nothing the others miss. It leaves "every PR" only on this evidence and by
the user's decision (charter §7.3). Every attempt counts (a re-run does not hide the failure it
followed), a job stopped at its time limit counts as a failure. Kept up to date by events: at the end
of each CI run, that run is added to the counts the issue keeps (a hidden data marker, idempotent);
at each published release, the count starts afresh, the closed cycle's table kept as a comment. The
Daily's job `matrix-report` recounts everything, a fallback for an event missed.

## Summary

`Summary` is the only required check. It reports each job's result and its measured queue and
run times, the critical path and the measured peak of simultaneous jobs.

## Local use

```sh
uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/inventory.py show
python3 -m unittest discover -s ci/adapters/cpp/tests
python3 -m unittest discover -s ci/project/tests
cmake -S . -B build/headers -G Ninja && python3 ci/project/double_rule.py --libraries build/headers/lever-libraries.json
python3 ci/project/compile_budget.py --libraries build/headers/lever-libraries.json   # needs valgrind; Linux
for generator in tools/references/*.py; do
  if grep -q '^# /// script$' "$generator"; then uv run --no-project "$generator" --check; else python3 "$generator" --check; fi
done
uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/watch.py   # dry run
uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/images.py --dry-run
uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/timeouts.py
```
