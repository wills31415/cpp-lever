"""Reconcile the open pull requests with the base branch.

For each open pull request targeting the base:
1. merge conflicts -> one comment per base tip (marker in the comment), nothing else;
2. behind the base -> update the branch (the release pull request is rebuilt by the release
   workflow instead);
3. the head commit has no run of the CI workflow -> dispatch it on the branch (pushes made with
   the workflow token trigger no workflow; never close and reopen); its run failed only on the
   pull request rules, which a label change now satisfies -> re-run that same run (a second run on
   the same commit would leave the failed check in place);
4. auto-merge dropped -> re-enable it (not for drafts nor the pull requests merged by hand: the
   release one and those of the platform watch).
Also dispatches the release workflow when releasable fragments wait without a release pull request.

Usage: reconcile.py [--dry-run] [--config ci/circuit.yml]
"""

import argparse
import time
from urllib.parse import quote

from common import Log, gh, gh_api, git, labels, load_config, open_prs, repository
from anomalies import derived_failure, protection
from pr_checks import RULES_STEP, check
from release import pending_level, release_pr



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
                        lambda: gh("workflow", "run", workflow, "--repo", self.repo, "--ref", ref))

    def has_run(self, sha: str) -> bool | None:
        """Whether the CI workflow has a run for `sha` (None if the workflow does not exist).

        A run waiting for approval (`action_required`: pull requests opened by the workflow token)
        does not count: it never starts by itself, the dispatched run does.
        """
        try:
            data = gh_api(f"repos/{self.repo}/actions/workflows/{quote(self.cfg.ci_workflow)}/runs"
                          f"?head_sha={sha}&per_page=20")
        except RuntimeError as e:
            if "404" in str(e):
                return None
            raise
        return any(run["conclusion"] != "action_required" for run in data["workflow_runs"])

    def run_appears(self, sha: str, wait: float = 60, step: float = 10) -> bool:
        """Whether a run of `sha` shows up within `wait` seconds."""
        deadline = time.monotonic() + wait
        while time.monotonic() < deadline:
            time.sleep(step)
            if self.has_run(sha):
                return True
        return False

    def rerun_if_rules_fixed(self, n: int, head: str) -> None:
        """Re-run the latest run of `head` if it failed only on the pull request rules, now met."""
        run = gh_api(f"repos/{self.repo}/actions/workflows/{quote(self.cfg.ci_workflow)}/runs"
                     f"?head_sha={head}&per_page=1")["workflow_runs"][0]
        if run["status"] != "completed" or run["conclusion"] != "failure":
            return
        jobs = gh_api(f"repos/{self.repo}/actions/runs/{run['id']}/jobs?per_page=100")["jobs"]
        required, _ = protection(self.repo, self.cfg.base)
        if not failed_only_at_rules(jobs, required):
            return
        if check(self.cfg, self.repo, n):
            self.log(f"#{n}: the pull request rules still fail")
            return
        self.act(f"#{n}: rules now met, re-run {run['html_url']}",
                 lambda: gh("run", "rerun", str(run["id"]), "--repo", self.repo))

    def report_conflict(self, n: int, base_sha: str) -> None:
        marker = f"<!-- circuit:conflict {base_sha} -->"
        comments = gh_api(f"repos/{self.repo}/issues/{n}/comments", paginate=True)
        if any(marker in c["body"] for c in comments):
            self.log(f"#{n}: conflicts with `{self.cfg.base}`, already reported")
            return
        body = (f"{marker}\nThis branch conflicts with `{self.cfg.base}` ({base_sha[:12]}): merge "
                f"`{self.cfg.base}` into it and resolve the conflicts; the circuit resumes on the next push.")
        self.act(f"#{n}: comment on the conflicts with `{self.cfg.base}`",
                 lambda: gh("pr", "comment", str(n), "--repo", self.repo, "--body", body))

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
            if not self.act(f"#{n}: update `{branch}` with `{self.cfg.base}`", lambda: gh(*update)):
                return
            if self.dry:
                return
            head = self.wait_new_head(n, head)
            if head is None:
                self.log(f"#{n}: new head not visible yet, left to the next reconciliation")
                return

        runs = self.has_run(head)
        if runs is None:
            self.log(f"`{self.cfg.ci_workflow}` not found: no run to check")
        elif runs:
            self.log(f"#{n}: {head[:12]} has a `{self.cfg.ci_workflow}` run")
            self.rerun_if_rules_fixed(n, head)
        elif not self.dry and self.run_appears(head):
            # A push registers its own run a few seconds later: dispatching before it would start a
            # second run on the same commit, and the cancelled one could block the merge.
            self.log(f"#{n}: {head[:12]} got its `{self.cfg.ci_workflow}` run while we waited")
        else:
            self.log(f"#{n}: {head[:12]} has no `{self.cfg.ci_workflow}` run")
            self.dispatch(self.cfg.ci_workflow, branch)

        if not labels(pr) & self.cfg.by_hand and not pr["isDraft"] and not pr["autoMergeRequest"]:
            self.act(f"#{n}: enable auto-merge",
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
