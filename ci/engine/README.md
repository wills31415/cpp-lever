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
  placed once on the first configuration whose toolchain has every capability it `requires`. The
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

`circuit/anomalies.py [--report] [--since ISO]` finds the defects of the CI itself (never a run that
fails because of the code) in the provider's history and fails while the incident log does not
cite their run ids; it runs in the plan job, right after the circuit rules, so an entry is written
before the next merge. Signals, each keyed by a run id:

- **timeout**: a job stopped at its time limit (reported `cancelled`, with the provider's
  annotation); a cancellation by a newer run of the branch, by hand or by the background rule is
  not one;
- **unstable**: the same job on the same head commit both succeeded and failed, across runs or
  attempts (failures at the circuit rules or at this check, and a failed required check that only
  aggregates other failures, are not verdicts of the commit); key: each failing run;
- **rerun**: a run attempt > 1 whose previous attempt failed elsewhere than at the circuit rules;
- **duplicate**: a head commit tested again after its `pull_request` run (a second one, or a
  dispatch); dispatches before the pull request and runs held for approval are normal;
- **blocked**: a pull request green on a head up to date with the base (when the rules require
  it), with auto-merge enabled, not merged within `blocked_minutes`; key: the green run.

Configuration in the `anomalies` section of `ci/circuit.yml` (log, `since`, `window_days`,
`blocked_minutes`); the required checks and the up-to-date rule come from the rules of the base.
Only runs created after `since` and within the window are listed; jobs, annotations, pull request
events and comparisons are read only where a signal needs them. The detection is a pure function of
the history, tested in `circuit/tests/test_anomalies.py`. `--report` prints every anomaly, logged or
not, and never fails (before a push, or with an earlier `--since` to audit the history).

## Boundary

The engine is generic, to be extracted into its own repository: nothing under `ci/engine/` names
the project, its language, a toolchain, a specific property or an operating system. Such facts
live in the adapter tables, the platform facts and the Project file. `tests/test_boundary.py`
enforces this.
