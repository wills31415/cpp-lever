# CI engine: job inventory

The job inventory is a deterministic function of the Project file and the declared tables: same
inputs, same jobs, in the same order. No hidden input (no timestamp, no environment, nothing
detected on a runner).

## Inputs (under `--root`)

- `project.yml`: the Project file, the promise. Platforms (`os`, `arch`, toolchains with explicit
  versions; the first is the oldest, the last the latest), variants with applicability rules
  (`when: always | latest | oldest`, optional `if:` / `unless: <table>.<property>`), and the
  adapter to use.
- `ci/adapters/<adapter>/adapter.yml`: the property tables to load (a table is keyed by a
  configuration attribute: `toolchain`, `arch`, `os` or `platform`) and the unique jobs, each
  placed once on the first configuration whose toolchain has every capability it `requires`. Each
  unique job names the script it `run`s (from the repository root; a missing one is an error), and
  may be `host` (on the runner itself: no container, no toolchain, uv available) or `selective`
  (nothing to do when the change concerns no test). The workflow runs them as one matrix job, so
  it names none of them, and each script runs locally the same way; `ci/engine/steps.sh` gives each
  check of a script its log group and, on failure, an annotation named after it. The
  `toolchain` table gives each toolchain a `display` name, `capabilities` and optional pinned
  `containers` per version.
- `ci/platform.yml`: provider facts, dated and sourced. Runners keyed by `os` and `arch`, with a
  pool and whether they accept containers; pools with a capacity and an optional parent pool.

Any unknown table, property, toolchain, architecture, runner or pool is an error naming the file
and the key; nothing defaults silently.

## Outputs

Configuration jobs (platform × toolchain × version × applicable variant), unique jobs, and the
engine's own `Summary` job.

```sh
uv run --no-project --with-requirements ci/engine/requirements.txt \
  python ci/engine/inventory.py <command> [--root DIR]
```

- `show [--markdown]`: the inventory, the job order (plan, one wave, Summary) and the peak
  demand per pool against its capacity, with a `WARNING` line when a pool is exceeded.
- `write`: writes the reference inventory `ci/inventory.txt`.
- `check`: recomputes it and compares; on a difference, prints a unified diff and exits 1.
- `matrix [--timeouts FILE]`: JSON matrices `config` and `unique` for the workflow, each job with
  its `timeout` in minutes (from the file of `timeouts.py`, else the declared default); also
  written to `$GITHUB_OUTPUT` when it is set.

Tests: `python -m unittest discover -s ci/engine/tests`.

## Platform watch

`watch.py [--apply]` (charter §7.4): for each toolchain of the Project file not promised as
`image`, the adapter's watch module (`watch: <file>` in `adapter.yml`) gives the latest stable
version (`latest(toolchain)`). A newer one than the latest promised version moves that latest
version only, edited in the Project file text (comments and layout kept); the adapter pins what it
needs (`pin(toolchain, version, root, promised)`) and the reference inventory is regenerated.
Without `--apply`, a dry run prints the diff; with it, one pull request per update through the
circuit helpers, configured by `watch` in `ci/circuit.yml`, never auto-merged.

## Timeouts

`timeouts.py [--output FILE]` (charter §7.3): over the jobs of the last `runs` successful runs of
the CI workflow (read-only API), each job name gets `clamp(ceil(factor × longest run time),
floor_minutes, ceiling_minutes)`, or `default_minutes` without a sample; a job where `idle_step`
ran is not a sample. Rule in the `timeouts` section of `ci/circuit.yml`. An unreadable history
gives the default to every job, with a warning, never an error.

## Provider images

`images.py [--dry-run]` (charter §7.8): reads the image records (`images.artifact` prefix) of the
latest successful CI run, keeps the newest image per runner label, and logs each change (other
image name, or newer version) as a comment of one issue (`images.issue`, label `images.label`),
created when missing. Each comment carries the state in a hidden marker; an API failure is
reported, never fatal.

## Conflict markers

`conflict_markers.sh` fails, listing them, when a committed file keeps the markers of an unresolved
merge conflict (a line beginning with seven `<` or seven `>` and a space). It is the first step of the
plan job: a merge committed with its conflicts unresolved stops every run before any build.

## Secret scope

`secret_scope.py [--workflows DIR] [--config ci/circuit.yml]` fails, listing them, when a workflow
triggered by an event that runs the code of a pull request (`pull_request`, `pull_request_target`,
`merge_group`) references a guarded secret: by name (`secrets.NAME`, `secrets['NAME']`, in an
expression or a condition) or through the whole context (`toJSON(secrets)`, `secrets: inherit`).
The workflows are parsed, so a comment never counts. The guarded secrets are named in the
`secret_scope` section of `ci/circuit.yml`, never in the engine. It runs in the plan job; tests on
fixture workflows in `tests/test_secret_scope.py`. Why: `circuit/README.md`, the circuit's writer.

## CI anomalies

`circuit/anomalies.py` finds the defects of the CI itself (never a run that fails because of the
code) when they happen, and records each one as an issue (`circuit/incidents.py`; the rules of
those issues: `circuit/README.md`, "Anomaly issues"). No pull request's verdict depends on it.

- `--run ID`, at the end of each CI run (workflow `Converge`, on `workflow_run`): that run, its
  siblings on the same head commit, and the newer runs of its branch (which tell a cancellation
  from a timeout); every signal but `blocked`.
- The reconciliation, every 15 minutes: an open pull request left blocked (`blocked_open`).
- `--sweep`, daily: every signal over the last `sweep_days`, for an event that was missed or a
  detector that failed. Idempotent: an occurrence whose marker an issue or a comment holds (closed
  issues included) is never reported again.
- `--report [--since ISO]`, a local tool: every anomaly over `window_days`, each with the issue that
  records it (or `NOT RECORDED`); writes nothing.

Each occurrence (run, kind, subject: the job, else the pull request) becomes a new issue, or a
comment of the open issue of the same kind and subject (no flood). `--dry-run` only prints.
Signals, each keyed by a run id:

- **timeout**: a job stopped at its time limit (reported `cancelled`, with the provider's
  annotation, quoted in the issue); a cancellation by a newer run of the branch, by hand or by the
  background rule is not one;
- **lost**: a job whose runner was lost (reported `failure` or `cancelled`, with the provider's
  annotation: lost communication with the server, or a shutdown signal); only the jobs that ended
  of their own are read (not a failure at the circuit rules, nor a required check that aggregates
  others, nor a cancellation by a newer run);
- **unstable**: the same job on the same head commit both succeeded and failed, across runs or
  attempts (failures at the circuit rules or at the release gate, and a failed required check that
  only aggregates other failures, are not verdicts of the commit); key: each failing run;
- **rerun**: a run attempt > 1 whose previous attempt failed elsewhere than at the circuit rules or
  the release gate (those are re-run by the reconciliation);
- **duplicate**: a head commit tested again after its `pull_request` run (a second one, or a
  dispatch); dispatches before the pull request and runs held for approval are normal;
- **blocked**: a pull request green on a head up to date with the base (when the rules require
  it), eligible for the automatic merge (`circuit/automerge.py`), not merged within
  `blocked_minutes`; key: the green run;
- **main**: a background run (dispatched on the base) that failed: the base receives only green
  pull requests, so a full run failing there is a test the selection missed, a machine, a changed
  environment or an unstable test, recorded even when the fix is in the code; a `timeout`, `lost`
  or `unstable` anomaly of the same run wins; subject: the base (one issue, later runs comment it).

Configuration in the `anomalies` section of `ci/circuit.yml` (`label`, `archive`, `bots`, `since`,
`window_days`, `sweep_days`, `blocked_minutes`); the required checks and the up-to-date rule come
from the rules of the base. Runs created before `since` are never
read; jobs, annotations, pull request events and comparisons are read only where a signal needs
them. The detection is a pure function of the history, tested in `circuit/tests/test_anomalies.py`;
the issues (body, markers, new issue or comment, closing check, who counts, gate, archive) in
`circuit/tests/test_incidents.py`.

## Boundary

The engine is generic, to be extracted into its own repository: nothing under `ci/engine/` names
the project, its language, a toolchain, a specific property or an operating system. Such facts
live in the adapter tables, the platform facts and the Project file. `tests/test_boundary.py`
enforces this.
