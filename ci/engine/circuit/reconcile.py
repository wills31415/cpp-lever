"""Reconcile the open pull requests with the base branch.

For each open pull request targeting the base:
1. merge conflicts -> one comment per base tip (marker in the comment), nothing else;
2. behind the base -> update the branch as the circuit's writer, whose push starts the pull
   request's workflows (the release pull request is rebuilt by the release workflow instead);
3. the head commit's run of the pull request event (the only kind that satisfies the required
   checks) failed only on the pull request rules, which a label change now satisfies -> re-run that
   same run, at most `MAX_ATTEMPTS` attempts in all (a second run on the same commit would leave
   the failed check in place); the head has no such run after a wait, or only one held for
   approval -> report it once per head (log and comment): a dispatched run would not count;
4. auto-merge dropped -> re-enable it under the rule of `automerge.py` (no draft, no pull request
   merged by hand, an author with write access, never a bot).
Also dispatches the release workflow when releasable fragments wait without a release pull request.

Usage: reconcile.py [--dry-run] [--config ci/circuit.yml]
"""

import argparse
import time
from urllib.parse import quote

from common import Log, gh, gh_api, gh_write, git, labels, load_config, open_prs, repository
from anomalies import derived_failure, protection
from automerge import author_permission, decide, needs_permission
from pr_checks import RULES_STEP, check
from release import pending_level, release_pr

# The event whose runs satisfy the required checks of a pull request.
PR_EVENT = "pull_request"
# A run re-run this many times is left alone: a push or a person takes over (no endless loop).
MAX_ATTEMPTS = 3


def held(run: dict) -> bool:
    """A run waiting for an approval (it starts only once someone approves it)."""
    return "action_required" in (run.get("status"), run.get("conclusion"))


def run_state(runs: list[dict]) -> str:
    """`run` when the head has a run of the pull request event that is not held for approval,
    `held` when it has only held ones, `none` when it has none."""
    own = [r for r in runs if r.get("event") == PR_EVENT]
    if any(not held(r) for r in own):
        return "run"
    return "held" if own else "none"


def failed_only_at_rules(jobs: list[dict], required: frozenset[str]) -> bool:
    """The run failed only at the pull request rules: every failed step is the rules step, the
    required check that aggregates the other jobs (and fails with them) aside."""
    own = [j for j in jobs if j.get("conclusion") == "failure"
           and not (j["name"] in required and derived_failure(j, jobs))]
    steps = {s["name"] for j in own for s in j.get("steps") or [] if s.get("conclusion") == "failure"}
    return bool(steps) and steps <= {RULES_STEP}

class Reconciler:
    def __init__(self, cfg, repo: str, log: Log, dry: bool):
        self.cfg, self.repo, self.log, self.dry = cfg, repo, log, dry

    def act(self, what: str, fn) -> bool:
        """Perform (or, in a dry run, describe) one action; failures are logged, not raised."""
        if self.dry:
            self.log(f"would {what}")
            return True
        try:
            fn()
            self.log(what)
            return True
        except RuntimeError as e:
            self.log(f"FAILED to {what}: {e}")
            return False

    def dispatch(self, workflow: str, ref: str) -> bool:
        return self.act(f"dispatch `{workflow}` on `{ref}`",
                        lambda: gh_write("workflow", "run", workflow, "--repo", self.repo, "--ref", ref))

    def pr_runs(self, sha: str) -> list[dict] | None:
        """The runs of the CI workflow for `sha` from the pull request event, newest first (None
        if the workflow does not exist). A dispatched run does not count: it never satisfies the
        required checks of a pull request."""
        try:
            data = gh_api(f"repos/{self.repo}/actions/workflows/{quote(self.cfg.ci_workflow)}/runs"
                          f"?head_sha={sha}&event={PR_EVENT}&per_page=20")
        except RuntimeError as e:
            if "404" in str(e):
                return None
            raise
        return data["workflow_runs"]

    def state(self, sha: str) -> str | None:
        runs = self.pr_runs(sha)
        return None if runs is None else run_state(runs)

    def run_appears(self, sha: str, wait: float = 60, step: float = 10) -> str:
        """The state of `sha` once a run shows up, or after `wait` seconds (a push registers its
        run a few seconds after the push)."""
        deadline, state = time.monotonic() + wait, "none"
        while time.monotonic() < deadline and state == "none":
            time.sleep(step)
            state = self.state(sha)
        return state

    def rerun_if_rules_fixed(self, n: int, head: str) -> None:
        """Re-run the latest run of `head` if it failed only on the pull request rules, now met."""
        run = self.pr_runs(head)[0]
        if run["status"] != "completed" or run["conclusion"] != "failure":
            return
        jobs = gh_api(f"repos/{self.repo}/actions/runs/{run['id']}/jobs?per_page=100")["jobs"]
        required, _ = protection(self.repo, self.cfg.base)
        if not failed_only_at_rules(jobs, required):
            return
        if run.get("run_attempt", 1) >= MAX_ATTEMPTS:
            self.log(f"#{n}: {run['html_url']} already ran {run['run_attempt']} times, not re-run")
            return
        if check(self.cfg, self.repo, n):
            self.log(f"#{n}: the pull request rules still fail")
            return
        self.act(f"#{n}: rules now met, re-run {run['html_url']}",
                 lambda: gh_write("run", "rerun", str(run["id"]), "--repo", self.repo))

    def comment_once(self, n: int, marker: str, text: str, what: str) -> None:
        """Comment `text` on #n unless a comment already carries `marker`."""
        comments = gh_api(f"repos/{self.repo}/issues/{n}/comments", paginate=True)
        if any(marker in c["body"] for c in comments):
            self.log(f"#{n}: {what}, already reported")
            return
        self.act(f"#{n}: comment: {what}",
                 lambda: gh("pr", "comment", str(n), "--repo", self.repo, "--body", f"{marker}\n{text}"))

    def report_no_run(self, n: int, head: str, state: str) -> None:
        wf = self.cfg.ci_workflow
        if state == "held":
            what = f"the `{wf}` run of {head[:12]} waits for approval"
            text = (f"The `{wf}` run of the head {head[:12]} waits for an approval: until someone "
                    f"approves it (Actions tab), the required checks cannot pass. A dispatched run "
                    f"would not count for this pull request.")
        else:
            what = f"{head[:12]} has no `{wf}` run of its pull request"
            text = (f"The head {head[:12]} has no `{wf}` run of the `{PR_EVENT}` event: it was "
                    f"probably pushed with a token whose pushes start no workflow. A dispatched run "
                    f"would not count for this pull request: push a commit to the branch.")
        self.log(f"#{n}: {what}")
        print(f"::warning title=Pull request without a run::#{n}: {what}")
        self.comment_once(n, f"<!-- circuit:no-run {head} -->", text, what)

    def report_conflict(self, n: int, base_sha: str) -> None:
        text = (f"This branch conflicts with `{self.cfg.base}` ({base_sha[:12]}): merge "
                f"`{self.cfg.base}` into it and resolve the conflicts; the circuit resumes on the next push.")
        self.comment_once(n, f"<!-- circuit:conflict {base_sha} -->", text, f"conflicts with `{self.cfg.base}`")

    def wait_new_head(self, n: int, old: str, timeout: float = 60) -> str | None:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            time.sleep(3)
            head = gh("pr", "view", str(n), "--repo", self.repo, "--json", "headRefOid", "-q", ".headRefOid")
            if head != old:
                return head
        return None

    def pr(self, pr: dict, base_sha: str) -> None:
        n, branch, head = pr["number"], pr["headRefName"], pr["headRefOid"]
        is_release = self.cfg.release_label in labels(pr)
        if pr["isCrossRepository"]:
            self.log(f"#{n}: branch from another repository, skipped")
            return
        if pr["mergeable"] == "CONFLICTING":
            self.report_conflict(n, base_sha)
            return

        behind = gh_api(f"repos/{self.repo}/compare/{base_sha}...{head}")["behind_by"]
        if behind and is_release:
            self.log(f"#{n}: release pull request {behind} commit(s) behind, rebuilt by the release workflow")
            self.dispatch(self.cfg.release_workflow, self.cfg.base)
            return
        if behind:
            self.log(f"#{n}: {behind} commit(s) behind `{self.cfg.base}`")
            update = ["api", "-X", "PUT", f"repos/{self.repo}/pulls/{n}/update-branch", "-f", f"expected_head_sha={head}"]
            if not self.act(f"#{n}: update `{branch}` with `{self.cfg.base}`", lambda: gh_write(*update)):
                return
            if self.dry:
                return
            head = self.wait_new_head(n, head)
            if head is None:
                self.log(f"#{n}: new head not visible yet, left to the next reconciliation")
                return

        state = self.state(head)
        if state is None:
            self.log(f"`{self.cfg.ci_workflow}` not found: no run to check")
        elif state == "run":
            self.log(f"#{n}: {head[:12]} has a `{self.cfg.ci_workflow}` run")
            self.rerun_if_rules_fixed(n, head)
        elif state == "none" and not self.dry and (state := self.run_appears(head)) == "run":
            self.log(f"#{n}: {head[:12]} got its `{self.cfg.ci_workflow}` run while we waited")
        else:
            self.report_no_run(n, head, state)

        if needs_permission(pr, self.cfg.by_hand):
            allowed, reason = decide(pr, self.cfg.by_hand, author_permission(self.repo, pr["author"]))
            if not allowed:
                self.log(f"#{n}: {reason}")
                return
            self.act(f"#{n}: enable auto-merge ({reason})",
                     lambda: gh("pr", "merge", str(n), "--repo", self.repo, "--auto", "--merge"))

    def run(self) -> None:
        cfg = self.cfg
        git("fetch", "--no-tags", "origin", f"+refs/heads/{cfg.base}:refs/remotes/origin/{cfg.base}")
        base_sha = git("rev-parse", f"origin/{cfg.base}")
        prs = open_prs(self.repo, cfg.base)
        self.log(f"`{cfg.base}` at {base_sha[:12]}; {len(prs)} open pull request(s)")
        for pr in prs:
            self.pr(pr, base_sha)
        if release_pr(cfg, self.repo) is None and pending_level(cfg, base_sha, self.log) != "none":
            self.log("releasable fragments without a release pull request")
            self.dispatch(cfg.release_workflow, cfg.base)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    log = Log("Reconciliation" + (" (dry run)" if args.dry_run else ""))
    Reconciler(load_config(args.config), repository(), log, args.dry_run).run()


if __name__ == "__main__":
    main()
