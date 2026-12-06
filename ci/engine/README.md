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
- `matrix`: JSON matrices `config` and `unique` for the workflow; also written to
  `$GITHUB_OUTPUT` when it is set.

Tests: `python -m unittest discover -s ci/engine/tests`.

## Platform watch

`watch.py [--apply]` (charter §7.4): for each toolchain of the Project file not promised as
`image`, the adapter's watch module (`watch: <file>` in `adapter.yml`) gives the latest stable
version (`latest(toolchain)`). A newer one than the latest promised version moves that latest
version only, edited in the Project file text (comments and layout kept); the adapter pins what it
needs (`pin(toolchain, version, root, promised)`) and the reference inventory is regenerated.
Without `--apply`, a dry run prints the diff; with it, one pull request per update through the
circuit helpers, configured by `watch` in `ci/circuit.yml`, never auto-merged.

## Boundary

The engine is generic, to be extracted into its own repository: nothing under `ci/engine/` names
the project, its language, a toolchain, a specific property or an operating system. Such facts
live in the adapter tables, the platform facts and the Project file. `tests/test_boundary.py`
enforces this.
