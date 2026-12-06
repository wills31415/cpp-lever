# Circuit

The path of a change from its pull request to a published release. Every rule of the circuit is
enforced by a script or a workflow rather than written down; the repository-specific values
(base branch, kinds of change, file names, workflow names) live in `ci/circuit.yml`.

| Rule | Automated by |
|---|---|
| One pull request open towards the base at a time (those merged by hand aside: release, platform watch) | `pr_checks.py`, in the tests of each pull request |
| Exactly one kind label per pull request | `pr_checks.py` |
| A changelog fragment `<fragments>/<slug>.<kind>.md` per change, matching the label | `pr_checks.py` (optional for kinds marked `fragment_optional`) |
| Branch up to date with the base | `pr_checks.py` reports it, `reconcile.py` updates the branch |
| Merge (merge commit) as soon as the required checks are green | `automerge.py` (workflow `Circuit`), re-enabled by `reconcile.py` |
| Every head commit is tested, a stalled pull request is relaunched, never closed and reopened | `reconcile.py` dispatches the CI workflow on heads without a run |
| Merge conflicts are reported | `reconcile.py` comments once per base tip |
| Version and changelog derived from the fragments | `release.py` keeps the release pull request up to date |
| Tag and release once the release pull request is merged (by hand) | `release.py` |
| Every anomaly of the CI itself is logged before the next merge | `anomalies.py`, in the plan job |

## Scripts

All run with Python 3.12 and PyYAML (`ci/engine/requirements.txt`), for example
`uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/circuit/reconcile.py --dry-run`.

- `changes.py --output FILE`: the paths a run must consider, or `ALL`. A pull request is compared
  with its base from their merge base; a dispatched run finds the open pull request of its branch.
- `pr_checks.py [--pr N]`: the pull request rules above; exits 1 listing every violation.
- `automerge.py --pr N`: enables auto-merge unless the pull request is a draft or carries a label
  merged by hand (the release label, the watch label of `ci/engine/watch.py`).
- `reconcile.py [--dry-run]`: for each open pull request, reports conflicts, updates a branch that
  is behind, dispatches the CI workflow when the head has no run (pushes made with the workflow
  token trigger no workflow), re-enables auto-merge; dispatches the release workflow when the
  release pull request is stale or missing. Runs after each push to the base, every 15 minutes and
  on demand, never two at once.
- `release.py [--dry-run]`: stateless. Publishes the version named by the version file if its
  changelog section exists and its tag does not; then builds the release branch from the base
  (version bumped by the highest kind among the fragments, changelog section prepended, fragments
  deleted) and creates or updates the release pull request. Before 1.0.0 a breaking change bumps
  the minor number; fragments whose kinds bump nothing wait for the next release.
- `anomalies.py [--report] [--since ISO]`: the anomalies of the CI itself (timeouts, unstable
  verdicts, manual re-runs, duplicate runs, green pull requests blocked); exits 1 while the
  incident log does not cite one's run id (see `ci/engine/README.md`).
- `fragments.py`: the pure functions (names, versions, sections), tested in `tests/`
  (`python -m unittest discover -s ci/engine/circuit/tests`).
