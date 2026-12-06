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
| Merge (merge commit) as soon as the required checks are green, for an author with write access (never a bot) | `automerge.py` (workflow `Circuit`), re-enabled by `reconcile.py` |
| Every head commit is tested by a run of its pull request, never closed and reopened | the circuit writes as an app (below); `reconcile.py` reports a head without such a run |
| Merge conflicts are reported | `reconcile.py` comments once per base tip |
| Version and changelog derived from the fragments | `release.py` keeps the release pull request up to date |
| Tag and release once the release pull request is merged (by hand) | `release.py` |
| Every anomaly of the CI itself is logged before the next merge | `anomalies.py`, in the plan job |
| Code under review never receives the writer's key | `ci/engine/secret_scope.py`, in the plan job |
| The writer has its permissions and reaches this repository only | `identity.py check` (workflow `Circuit identity`, weekly and on demand) |

## Scripts

All run with Python 3.12 and PyYAML (`ci/engine/requirements.txt`), for example
`uv run --no-project --with-requirements ci/engine/requirements.txt python ci/engine/circuit/reconcile.py --dry-run`.

- `changes.py --output FILE`: the paths a run must consider, or `ALL`. A pull request is compared
  with its base from their merge base; a dispatched run finds the open pull request of its branch.
- `pr_checks.py [--pr N]`: the pull request rules above; exits 1 listing every violation.
- `automerge.py --pr N`: enables auto-merge unless the pull request is a draft, carries a label
  merged by hand (the release label, the watch label of `ci/engine/watch.py`), or was opened by a
  bot or by an author without write access (admin, maintain or write, read from
  `repos/{repo}/collaborators/{login}/permission`). The decision is a pure function, tested.
- `reconcile.py [--dry-run]`: for each open pull request, reports conflicts, updates a branch that
  is behind (as the writer: the update starts the pull request's tests), re-runs a run that failed
  only at the rules once a label fixes them (at most 3 attempts in all), reports a head without a
  run of its pull request (or with one held for approval) in the log and in one comment per head,
  re-enables auto-merge under the rule of `automerge.py`; dispatches the release workflow when the
  release pull request is stale or missing. Runs after each push to the base, every 15 minutes and
  on demand, never two at once.
- `release.py [--dry-run]`: stateless. Publishes the version named by the version file if its
  changelog section exists and its tag does not; then builds the release branch from the base
  (version bumped by the highest kind among the fragments, changelog section prepended, fragments
  deleted) and creates or updates the release pull request. Before 1.0.0 a breaking change bumps
  the minor number; fragments whose kinds bump nothing wait for the next release. The push, the
  pull request and the tag are the writer's: the pull request's tests start by themselves.
- `identity.py env|check --slug SLUG`: the writer's bot as the author and committer of the commits
  the circuit builds; `check` verifies the reach of the installation (see below).
- `anomalies.py [--report] [--since ISO]`: the anomalies of the CI itself (timeouts, unstable
  verdicts, manual re-runs, duplicate runs, green pull requests blocked); exits 1 while the
  incident log does not cite one's run id (see `ci/engine/README.md`).
- `fragments.py`: the pure functions (names, versions, sections), tested in `tests/`
  (`python -m unittest discover -s ci/engine/circuit/tests`).

## The circuit's writer

The circuit writes as an app installed on this repository only (its client id in the repository
variable `CIRCUIT_APP_CLIENT_ID`, its private key in the secret `CIRCUIT_APP_PRIVATE_KEY`): the
pushes of the release and watch branches, the opening of their pull requests, the updates of
branches, tags and releases, re-runs and dispatches. Why: a push or a pull request made with the
workflow token (`GITHUB_TOKEN`) starts no workflow, or `pull_request` runs held for an approval,
and a run dispatched on the same commit never satisfies the pull request's required check
(`design/ci-incidents.md`, release PR #12). The app's writes start the workflows like anyone's.

- Each workflow that writes (`release.yml`, `reconcile.yml`, `watch.yml`) obtains an installation
  token (`actions/create-github-app-token`, pinned by commit) with only the permissions its job
  needs, and passes it to the scripts as `CIRCUIT_WRITER_TOKEN`. `common.py` uses it for the
  writes that must start workflows (`gh_write`, `git_push`: the token is read from the environment
  by a credential helper, never written to the command line or the configuration); reads,
  comments, labels, closing and auto-merge keep the workflow token. In Actions, a write without
  the writer's token is an error, never a silent fallback.
- The commits the circuit builds are authored and committed by the app's bot,
  `<slug>[bot]` <`<id>+<slug>[bot]@users.noreply.github.com`> (`identity.py env`).
- **Secret scope**: a workflow triggered by `pull_request`, `pull_request_target` or `merge_group`
  runs the pull request's code and never references the key (`ci/engine/secret_scope.py`, in the
  plan job; the guarded secrets are listed under `secret_scope` in `ci/circuit.yml`). The
  `Circuit` workflow, triggered by pull requests, writes with the workflow token only.
- A pull request opened with the app (a leaked key) is never merged automatically: auto-merge is
  for authors with write access, never for a bot; the circuit's own pull requests (release,
  watch) are merged by hand anyway.
- The workflow `Circuit identity` (weekly and on demand) asks for the union of these permissions
  (the token is refused if the app lacks one), checks that the installation reaches this
  repository only, and prints the app's slug and bot identity. It writes nothing.

Every chain of workflows that a write of the app starts ends: a branch update or a release push
starts the pull request's CI, whose end starts the reconciliation and the release again; these find
the branch up to date and the release branch unchanged, and write nothing. A re-run is bounded by
its attempts. The app never pushes to the base: merges are made by auto-merge (workflow token) or
by hand.
