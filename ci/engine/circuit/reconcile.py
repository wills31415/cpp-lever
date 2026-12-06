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
4. the release pull request's run failed only at the release gate (in `Summary`, incidents.py) and
   no counted anomaly issue is open any more -> re-run its failed jobs (`Summary` alone), within
   the same bound; closing the last anomaly issue dispatches this workflow;
5. green, up to date, auto-merge enabled, yet not merged within `blocked_minutes` -> record the
   anomaly (anomalies.py, signal `blocked`; an issue, or a comment on the open one of that pull
   request);
6. auto-merge dropped -> re-enable it under the rule of `automerge.py` (no draft, no pull request
   merged by hand, an author with write access, never a bot).
Also dispatches the release workflow when releasable fragments wait without a release pull request.
Also deletes the branch of every merged pull request of this repository that still exists at the
merged head: the repository's deletion on merge is not applied to a merge made with the workflow token
(the circuit's auto-merge), and a branch recreated since under the same name is never touched.

Usage: reconcile.py [--dry-run] [--config ci/circuit.yml]
"""

import argparse
import time
from dataclasses import replace
from datetime import datetime, timedelta, timezone
from urllib.parse import quote

import incidents
from common import Log, gh, gh_api, gh_json, gh_write, git, labels, load_config, open_prs, repository
from anomalies import (Lazy, blocked_open, derived_failure, fetch_jobs, instant, load_settings, occurrences,
                       protection)
from incidents import GATE_STEP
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


def failed_only_at(jobs: list[dict], required: frozenset[str], steps: set[str]) -> bool:
    """The run failed only at `steps`: every failed step is one of them, the required check that
    aggregates the other jobs (and fails with them) aside."""
    own = [j for j in jobs if j.get("conclusion") == "failure"
           and not (j["name"] in required and derived_failure(j, jobs))]
    failed = {s["name"] for j in own for s in j.get("steps") or [] if s.get("conclusion") == "failure"}
    return bool(failed) and failed <= steps


def merged_branches_to_delete(merged: list[dict], heads: dict[str, str], keep: set[str]) -> list[str]:
    """The branches to delete: the head branch of a merged pull request of this repository (not a
    fork's) that still points at the head the pull request merged, unless kept (the base, the release
    branch). `heads` maps every branch name to its commit."""
    out = []
    for pr in merged:
        name = pr["headRefName"]
        if pr.get("isCrossRepository") or name in keep or name in out:
            continue
        if heads.get(name) == pr["headRefOid"]:
            out.append(name)
    return sorted(out)


def failed_only_at_rules(jobs: list[dict], required: frozenset[str]) -> bool:
    return failed_only_at(jobs, required, {RULES_STEP})


class Reconciler:
    def __init__(self, cfg, repo: str, log: Log, dry: bool, config: str = "ci/circuit.yml"):
        self.cfg, self.repo, self.log, self.dry = cfg, repo, log, dry
        self.inc = incidents.load(config)
        self.anomalies = load_settings(config)[0]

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

    def rerunnable(self, n: int, head: str, step: str) -> dict | None:
        """The latest run of `head` if it failed only at `step` and may be re-run once more."""
        run = self.pr_runs(head)[0]
        if run["status"] != "completed" or run["conclusion"] != "failure":
            return None
        jobs = gh_api(f"repos/{self.repo}/actions/runs/{run['id']}/jobs?per_page=100")["jobs"]
        required, _ = protection(self.repo, self.cfg.base)
        if not failed_only_at(jobs, required, {step}):
            return None
        if run.get("run_attempt", 1) >= MAX_ATTEMPTS:
            self.log(f"#{n}: {run['html_url']} already ran {run['run_attempt']} times, not re-run")
            return None
        return run

    def rerun_if_gate_lifted(self, n: int, head: str) -> None:
        """Re-run the failed jobs (`Summary`) of the release pull request's latest run if it failed
        only at the release gate and no counted anomaly issue is open any more."""
        run = self.rerunnable(n, head, GATE_STEP)
        if run is None:
            return
        if left := incidents.open_counted(self.repo, self.inc):
            self.log(f"#{n}: release gate: {', '.join(f'#{r.number}' for r in left)} still open")
            return
        self.act(f"#{n}: no anomaly issue open, re-run the failed jobs of {run['html_url']}",
                 lambda: gh_write("run", "rerun", str(run["id"]), "--failed", "--repo", self.repo))

    def report_blocked(self, pr: dict, head: str) -> None:
        """Record an open pull request green, up to date and with auto-merge enabled, yet not merged
        within `blocked_minutes` (anomalies.py, signal `blocked`)."""
        runs = self.pr_runs(head) or []
        latest = runs[0] if runs else None
        if not latest or latest["status"] != "completed" or latest["conclusion"] != "success":
            return
        now, enabled = datetime.now(timezone.utc), instant(pr["autoMergeRequest"]["enabledAt"])
        limit = timedelta(minutes=self.anomalies.blocked_minutes)
        if now - instant(latest["updated_at"]) <= limit or now - enabled <= limit:
            return   # the cheap test first
        required, strict = protection(self.repo, self.cfg.base)
        s = replace(self.anomalies, required=required, strict=strict)
        found = blocked_open(pr, runs, Lazy(lambda run_id: fetch_jobs(self.repo, run_id)), enabled, now, s)
        try:
            incidents.file(self.repo, self.inc, occurrences(found, {r["id"]: r for r in runs}), self.log, self.dry)
        except RuntimeError as e:
            self.log(f"#{pr['number']}: FAILED to record a blocked pull request: {e}")

    def rerun_if_rules_fixed(self, n: int, head: str) -> None:
        """Re-run the latest run of `head` if it failed only on the pull request rules, now met."""
        run = self.rerunnable(n, head, RULES_STEP)
        if run is None:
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
            if is_release:
                self.rerun_if_gate_lifted(n, head)
            elif pr.get("autoMergeRequest"):
                self.report_blocked(pr, head)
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

    def delete_merged_branches(self) -> None:
        cfg = self.cfg
        merged = gh_json("pr", "list", "--repo", self.repo, "--base", cfg.base, "--state", "merged", "--limit",
                         "100", "--json", "number,headRefName,headRefOid,isCrossRepository")
        heads = {b["name"]: b["commit"]["sha"]
                 for b in gh_api(f"repos/{self.repo}/branches?per_page=100", paginate=True)}
        for name in merged_branches_to_delete(merged, heads, {cfg.base, cfg.release_branch}):
            self.act(f"delete `{name}`, the branch of a merged pull request",
                     lambda name=name: gh("api", "-X", "DELETE", f"repos/{self.repo}/git/refs/heads/{quote(name)}"))

    def run(self) -> None:
        cfg = self.cfg
        git("fetch", "--no-tags", "origin", f"+refs/heads/{cfg.base}:refs/remotes/origin/{cfg.base}")
        base_sha = git("rev-parse", f"origin/{cfg.base}")
        prs = open_prs(self.repo, cfg.base)
        self.log(f"`{cfg.base}` at {base_sha[:12]}; {len(prs)} open pull request(s)")
        for pr in prs:
            self.pr(pr, base_sha)
        self.delete_merged_branches()
        if release_pr(cfg, self.repo) is None and pending_level(cfg, base_sha, self.log) != "none":
            self.log("releasable fragments without a release pull request")
            self.dispatch(cfg.release_workflow, cfg.base)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    log = Log("Reconciliation" + (" (dry run)" if args.dry_run else ""))
    Reconciler(load_config(args.config), repository(), log, args.dry_run, args.config).run()


if __name__ == "__main__":
    main()
