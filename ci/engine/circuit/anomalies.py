"""Find the anomalies of the CI itself when they happen; record each one as an issue (incidents.py).

An anomaly is a defect of the CI or of the circuit, never a run that fails because of the code.
Each one is keyed by a run id, its kind and its subject (the job, or the pull request). Signals:

- timeout: a job of a CI run reached its time limit (the provider reports it `cancelled` and says
  so in an annotation; cancellations by a newer run of the branch, by hand or by the background
  rule are not timeouts). Key: the run.
- unstable: the same job on the same head commit both succeeded and failed (across runs or
  attempts). A failure at the circuit-rules step or at the release gate depends on the pull
  request and the issues, not on the commit; a failed required check that only aggregates failed
  or cancelled jobs is not a verdict of its own. Key: each failing run.
- lost: a job of a CI run whose runner was lost (the provider says so in an annotation: the runner
  lost communication with the server, or received a shutdown signal); its failure is not a verdict
  of the code. Key: the run.
- rerun: a run attempt > 1 whose previous attempt failed elsewhere than at the circuit rules or
  the release gate (re-running those is the reconciliation's design). Key: the run.
- duplicate: a head commit tested twice by the events of pull requests: a second `pull_request`
  run, or a dispatched run started after a `pull_request` run of that commit (the circuit never
  dispatches the CI on the head of a pull request). Runs held for approval (`action_required`, or
  ended without a job other than by a cancellation) do not count. Key: every run after the first.
- blocked: a pull request whose head was green, up to date with the base when the rules require
  it, with auto-merge enabled, and not merged within `blocked_minutes` (merged pull requests: until
  the merge; open ones: until now). Key: the green run.
- main: a background run (dispatched on the base) that failed. The base receives only green pull
  requests: a full run that fails there is a test the selection missed, a lost or slow machine, a
  changed environment or an unstable test, a change the CI must record even when the fix is in the
  code. A more precise anomaly of the same run (`timeout`, `lost`, `unstable`) wins. Key: the run;
  subject: the base.

Jobs, annotations and pull request events are fetched only where a signal needs them; runs
created before `since` (logged by hand in the archive) are never read.

    anomalies.py --run ID   at the end of a CI run: that run and its siblings on the same head
                            commit (and the newer runs of its branch, which tell a cancellation
                            from a timeout); every signal but `blocked`
    anomalies.py --sweep    daily, over the last `sweep_days`: every signal, so that an event the
                            detector missed is caught; idempotent (markers)
    anomalies.py --report [--since ISO]   local tool: every anomaly over `window_days`, with the
                            issue that records it; writes nothing
An open pull request blocked is also found by the reconciliation (`blocked_open`), every 15 minutes.
With --run and --sweep, each anomaly not yet recorded becomes an issue or a comment of the open
issue of its kind and subject (incidents.py); --dry-run only prints.
"""

from __future__ import annotations

import argparse
import re
from collections import defaultdict
from collections.abc import Callable, Iterable, Mapping
from dataclasses import dataclass, replace
from datetime import datetime, timedelta, timezone
from pathlib import Path, PurePosixPath
from urllib.parse import quote

import yaml

import incidents
from common import Log, gh_api, gh_json, git, repository, root
from incidents import GATE_STEP
from pr_checks import RULES_STEP

# Name of the former blocking step of the plan job (history read by --report): its failure
# depended on the history, not the commit.
FORMER_STEP = "CI anomalies logged"

# Kind -> the title of its issue.
KINDS = {
    "timeout": "job stopped at its time limit",
    "lost": "runner lost during a job",
    "unstable": "unstable verdict",
    "rerun": "run re-run after a failure",
    "duplicate": "commit tested twice",
    "blocked": "green pull request blocked",
    "main": "background run failed on the base",
}

# The provider's annotation on a job stopped at its time limit (its conclusion is `cancelled`).
TIMEOUT_MARK = "exceeded the maximum execution time"

# The provider's annotations on a job whose runner was lost (its conclusion is `failure` or
# `cancelled`; every remaining step, post steps included, fails).
LOST_MARKS = ("lost communication with the server", "received a shutdown signal")

FAILED = ("failure", "cancelled", "timed_out")


@dataclass(frozen=True)
class Settings:
    base: str
    since: datetime
    window_days: float
    blocked_minutes: float
    required: frozenset[str] = frozenset()   # names of the required checks of the base
    strict: bool = False                     # the rules require branches up to date
    exempt_steps: frozenset[str] = frozenset({RULES_STEP, GATE_STEP, FORMER_STEP})

    def start(self, now: datetime) -> datetime:
        return max(self.since, now - timedelta(days=self.window_days))


@dataclass(frozen=True, order=True)
class Anomaly:
    run: int
    kind: str
    where: str
    job: str
    detail: str

    def line(self) -> str:
        job = f" · {self.job}" if self.job else ""
        return f"run {self.run} [{self.kind}] {self.where}{job}: {self.detail}"


def instant(text: str) -> datetime:
    return datetime.fromisoformat(text.replace("Z", "+00:00"))


def minutes(delta: timedelta) -> str:
    return f"{delta.total_seconds() / 60:.1f} min"


# --- Jobs -----------------------------------------------------------------------------------------

def by_attempt(jobs: Iterable[dict]) -> dict[int, list[dict]]:
    out: dict[int, list[dict]] = defaultdict(list)
    for job in jobs:
        out[job.get("run_attempt", 1)].append(job)
    return dict(out)


def failed_steps(job: dict) -> list[str]:
    return [s["name"] for s in job.get("steps") or [] if s.get("conclusion") in FAILED]


def exempt_failure(job: dict, s: Settings) -> bool:
    """A failure decided by the pull request or the history (rules, this check), not the commit."""
    steps = failed_steps(job)
    return job.get("conclusion") == "failure" and bool(steps) and all(x in s.exempt_steps for x in steps)


def derived_failure(job: dict, attempt: list[dict]) -> bool:
    """A failed required check that aggregates other jobs, of which one failed or was cancelled."""
    return any(o is not job and o.get("conclusion") in FAILED for o in attempt)


def verdicts(attempt: list[dict], s: Settings) -> dict[str, str]:
    """Job name -> `success` or `failure`, for the jobs that gave a verdict of their own."""
    out = {}
    for job in attempt:
        c = job.get("conclusion")
        if c == "success":
            out[job["name"]] = c
        elif c == "failure" and not exempt_failure(job, s) and not (
                job["name"] in s.required and derived_failure(job, attempt)):
            out[job["name"]] = c
    return out


def circuit_only(attempt: list[dict], s: Settings) -> bool:
    """The attempt failed only at the circuit's steps (rules, release gate), the required check
    aggregating it aside: re-running it is the circuit's design."""
    bad = [j for j in attempt if j.get("conclusion") in FAILED]
    own = [j for j in bad if not (j["name"] in s.required and derived_failure(j, attempt))]
    return bool(own) and all(exempt_failure(j, s) for j in own)


# --- Signals ----------------------------------------------------------------------------------------

class History:
    """The inputs of the detection: runs and pull requests, plus mappings read on demand."""

    def __init__(self, runs: list[dict], prs: list[dict], jobs: Mapping[int, list[dict]],
                 annotations: Mapping[int, list[str]], auto_merge: Mapping[int, list[tuple[datetime, bool]]],
                 behind: Mapping[tuple[str, datetime], int | None], now: datetime, s: Settings):
        self.s, self.now = s, now
        start = s.start(now)
        self.all_runs = [r for r in runs if instant(r["created_at"]) >= start]
        self.runs = sorted((r for r in self.all_runs if r["status"] == "completed"
                            and r["conclusion"] not in ("action_required", "skipped")),
                           key=lambda r: (r["created_at"], r["id"]))
        self.prs, self.jobs, self.annotations = prs, jobs, annotations
        self.auto_merge, self.behind = auto_merge, behind

    def jobs_of(self, run: dict) -> list[dict]:
        return self.jobs.get(run["id"]) or []

    def ran(self, run: dict) -> bool:
        """Whether the run started a job; its jobs are read only when the run did not succeed."""
        return run["conclusion"] == "success" or bool(self.jobs_of(run))

    def held(self, run: dict) -> bool:
        """A run held for approval: it never starts a job, and ends with the pull request (a run
        cancelled before its first job is a real run, superseded)."""
        return run["conclusion"] not in ("success", "cancelled") and not self.jobs_of(run)

    def pr_of(self, run: dict) -> dict | None:
        at = instant(run["created_at"])
        for pr in self.prs:
            end = pr.get("closed_at")
            if pr["head"]["ref"] == run["head_branch"] and instant(pr["created_at"]) <= at \
                    and (end is None or at <= instant(end)):
                return pr
        return None

    def where(self, run: dict) -> str:
        pr = self.pr_of(run)
        return f"{run['head_branch']} (#{pr['number']})" if pr else run["head_branch"]

    def anomaly(self, run: dict, kind: str, job: str, detail: str) -> Anomaly:
        return Anomaly(run["id"], kind, self.where(run), job, detail)

    # 1. Timeouts.
    def superseded(self, run: dict, job: dict) -> bool:
        """A newer run of the same branch started before the job ended (cancelled by concurrency)."""
        if not job.get("completed_at"):
            return False
        start, end = instant(run["created_at"]), instant(job["completed_at"])
        return any(o["head_branch"] == run["head_branch"] and o["id"] != run["id"]
                   and start < instant(o["created_at"]) <= end for o in self.all_runs)

    def timeouts(self) -> list[Anomaly]:
        out = []
        for run in self.runs:
            if run["conclusion"] not in ("cancelled", "timed_out"):
                continue
            for job in self.jobs_of(run):
                c = job.get("conclusion")
                note = None
                if c == "cancelled" and not self.superseded(run, job):
                    note = next((m for m in self.annotations.get(job["id"]) or [] if TIMEOUT_MARK in m), None)
                if c == "timed_out" or note:
                    took = instant(job["completed_at"]) - instant(job["started_at"])
                    out.append(self.anomaly(run, "timeout", job["name"],
                                            f"reached its time limit after {minutes(took)} "
                                            f"(attempt {job.get('run_attempt', 1)})"
                                            + (f"; annotation: \"{note.strip()}\"" if note else "")))
        return out

    # 2. Lost runners.
    def lost(self) -> list[Anomaly]:
        out = []
        for run in self.runs:
            if run["conclusion"] == "success":
                continue
            for attempt in by_attempt(self.jobs_of(run)).values():
                for job in attempt:
                    c = job.get("conclusion")
                    if not (c == "failure" and not exempt_failure(job, self.s) and not (
                                job["name"] in self.s.required and derived_failure(job, attempt))
                            or c == "cancelled" and not self.superseded(run, job)):
                        continue   # only a job that ended of its own is read
                    notes = self.annotations.get(job["id"]) or []
                    note = next((m for m in notes if any(k in m for k in LOST_MARKS)), None)
                    if note:
                        took = instant(job["completed_at"]) - instant(job["started_at"])
                        out.append(self.anomaly(run, "lost", job["name"],
                                                f"runner lost after {minutes(took)} (attempt {job.get('run_attempt', 1)}); "
                                                f"annotation: \"{note.strip()}\""))
        return out

    # 3. Unstable verdicts.
    def unstable(self) -> list[Anomaly]:
        heads: dict[str, list[dict]] = defaultdict(list)
        for run in self.runs:
            heads[run["head_sha"]].append(run)
        out = []
        for sha, runs in heads.items():
            if all(r.get("run_attempt", 1) == 1 for r in runs) and (
                    len(runs) < 2 or all(r["conclusion"] == "success" for r in runs)):
                continue   # one verdict per job, read without fetching any job
            seen: dict[str, dict[str, list[tuple[int, int]]]] = defaultdict(lambda: defaultdict(list))
            for run in runs:
                for attempt, jobs in by_attempt(self.jobs_of(run)).items():
                    for name, v in verdicts(jobs, self.s).items():
                        seen[name][v].append((run["id"], attempt))
            failing: dict[int, list[tuple[str, str]]] = defaultdict(list)
            for name, v in seen.items():
                if v["success"] and v["failure"]:
                    ok = ", ".join(f"run {r} attempt {a}" for r, a in v["success"])
                    for run_id, attempt in v["failure"]:
                        failing[run_id].append((name, f"commit {sha[:12]}: failed in attempt {attempt}, "
                                                      f"succeeded in {ok}"))
            for run in runs:
                for name, detail in sorted(set(failing.get(run["id"], []))):
                    out.append(self.anomaly(run, "unstable", name, detail))
        return out

    # 4. Manual re-runs.
    def reruns(self) -> list[Anomaly]:
        out = []
        for run in self.runs:
            if run.get("run_attempt", 1) < 2:
                continue
            attempts = by_attempt(self.jobs_of(run))
            for n in sorted(attempts):
                previous = attempts.get(n - 1)
                if n < 2 or not previous:
                    continue
                bad = [j for j in previous if j.get("conclusion") in FAILED]
                if not bad or circuit_only(previous, self.s):
                    continue
                where = ", ".join(sorted(f"{j['name']} ({', '.join(failed_steps(j)) or j['conclusion']})" for j in bad))
                out.append(self.anomaly(run, "rerun", "", f"attempt {n} re-ran attempt {n - 1}, which failed at {where}"))
        return out

    # 5. Duplicate runs.
    def duplicates(self) -> list[Anomaly]:
        heads: dict[str, list[dict]] = defaultdict(list)
        for run in self.runs:
            if run["event"] in ("pull_request", "workflow_dispatch"):
                heads[run["head_sha"]].append(run)
        out = []
        for sha, runs in heads.items():
            prs = [r for r in runs if r["event"] == "pull_request"]
            if not prs or len(runs) < 2:
                continue
            first_pr = min(prs, key=lambda r: (r["created_at"], r["id"]))
            # Dispatches before the first pull request run are pre-PR verifications: normal.
            tested = sorted((r for r in runs if r["event"] == "pull_request" or
                             (r["created_at"], r["id"]) > (first_pr["created_at"], first_pr["id"])),
                            key=lambda r: (r["created_at"], r["id"]))
            if len(tested) < 2:
                continue
            tested = [r for r in tested if not self.held(r)]
            for run in tested[1:]:
                out.append(self.anomaly(run, "duplicate", "",
                                        f"commit {sha[:12]} tested again ({run['event']}) after run {tested[0]['id']} "
                                        f"({tested[0]['event']})"))
        return out

    # 6. Green pull requests blocked.
    def green(self, sha: str) -> dict | None:
        """The run that made `sha` green: its latest run that ran, if it succeeded."""
        runs = [r for r in self.runs if r["head_sha"] == sha]
        for run in reversed(runs):
            if self.ran(run):
                return run if run["conclusion"] == "success" else None
        return None

    def enabled(self, n: int, start: datetime, end: datetime) -> timedelta:
        """How long auto-merge was enabled on #n within [start, end]."""
        state, since, total = False, start, timedelta()
        for at, on in sorted(self.auto_merge.get(n) or []) + [(end, None)]:
            at = min(max(at, start), end)
            if state:
                total += at - since
            since = at
            if on is not None:
                state = on
        return total

    def blocked(self) -> list[Anomaly]:
        limit = timedelta(minutes=self.s.blocked_minutes)
        out = []
        for pr in self.prs:
            opened = instant(pr["created_at"])
            end = instant(pr["merged_at"] or pr["closed_at"]) if pr.get("closed_at") else self.now
            # Heads pushed while the pull request was open; a bot's push has a run held for approval.
            heads = {r["head_sha"] for r in self.all_runs if r["event"] == "pull_request"
                     and r["head_branch"] == pr["head"]["ref"] and opened <= instant(r["created_at"]) <= end}
            for sha in sorted(heads):
                run = self.green(sha)
                if run is None:
                    continue
                start = max(instant(run["updated_at"]), opened)
                if end - start <= limit:
                    continue   # the cheap test first: events and history are read for candidates only
                held = self.enabled(pr["number"], start, end)
                if held <= limit:
                    continue
                if self.s.strict and self.behind.get((sha, start)):
                    continue   # behind the base: the rules block it until the branch is updated
                state = f"merged {minutes(end - start)} later" if pr.get("merged_at") else \
                    ("closed" if pr.get("closed_at") else "still open") + f" after {minutes(end - start)}"
                out.append(Anomaly(run["id"], "blocked", f"{pr['head']['ref']} (#{pr['number']})", "",
                                   f"head {sha[:12]} green at {start:%Y-%m-%d %H:%M:%S} UTC with auto-merge "
                                   f"enabled ({minutes(held)}), {state}"))
        return out


    # 7. A failed background run.
    def main(self) -> list[Anomaly]:
        out = []
        for run in self.runs:
            if run["event"] != "workflow_dispatch" or run["head_branch"] != self.s.base \
                    or run["conclusion"] != "failure":
                continue
            attempts = by_attempt(self.jobs_of(run))
            last = attempts[max(attempts)] if attempts else []
            bad = [j for j in last if j.get("conclusion") in FAILED
                   and not (j["name"] in self.s.required and derived_failure(j, last))]
            where = "; ".join(sorted(f"{j['name']} ({', '.join(failed_steps(j)) or j['conclusion']})" for j in bad))
            out.append(self.anomaly(run, "main", "", f"the whole CI failed on `{self.s.base}`"
                                    + (f" at {where}" if where else "")))
        return out


SIGNALS = ("timeouts", "lost", "unstable", "reruns", "duplicates", "blocked", "main")

# Signals more precise than `main` about the same run.
PRECISE = frozenset({"timeout", "lost", "unstable"})


def detect(runs: list[dict], prs: list[dict], jobs: Mapping[int, list[dict]],
           annotations: Mapping[int, list[str]], auto_merge: Mapping[int, list[tuple[datetime, bool]]],
           behind: Mapping[tuple[str, datetime], int | None], now: datetime, s: Settings,
           signals: Iterable[str] = SIGNALS) -> list[Anomaly]:
    """Every anomaly of the history, sorted; the mappings are read only where a signal needs them."""
    h = History(runs, prs, jobs, annotations, auto_merge, behind, now, s)
    found = {a for name in signals for a in getattr(h, name)()}
    precise = {a.run for a in found if a.kind in PRECISE}
    return sorted(a for a in found if not (a.kind == "main" and a.run in precise))


def blocked_open(pr: dict, runs: list[dict], jobs: Mapping[int, list[dict]], enabled_at: datetime,
                 now: datetime, s: Settings) -> list[Anomaly]:
    """The `blocked` signal for one open pull request (fields of `gh pr list`: number, headRefName,
    createdAt), whose auto-merge was enabled at `enabled_at` and whose branch is up to date with the
    base now, hence also when its head turned green (the base only moves forward)."""
    p = {"number": pr["number"], "head": {"ref": pr["headRefName"]}, "created_at": pr["createdAt"],
         "merged_at": None, "closed_at": None}
    return detect(runs, [p], jobs, {}, {pr["number"]: [(enabled_at, True)]}, Lazy(lambda key: 0), now, s,
                  ("blocked",))


def cited(log_text: str) -> set[int]:
    """The run ids the archive cites (any number of 8 digits or more)."""
    return {int(m) for m in re.findall(r"(?<!\d)(\d{8,})(?!\d)", log_text)}


# --- Occurrences: what an issue records -----------------------------------------------------------

PR_IN_WHERE = re.compile(r"\(#(\d+)\)$")


def subject(a: Anomaly) -> str:
    """What an anomaly is about: its job, else its pull request, else its branch."""
    if a.job:
        return a.job
    m = PR_IN_WHERE.search(a.where)
    return f"#{m.group(1)}" if m else a.where


def occurrences(found: Iterable[Anomaly], runs: Mapping[int, dict]) -> list[incidents.Occurrence]:
    """One occurrence per run, kind and subject, with the facts of its issue's Symptom."""
    groups: dict[tuple[int, str, str], list[Anomaly]] = defaultdict(list)
    for a in found:
        groups[(a.run, a.kind, subject(a))].append(a)
    out = []
    for (run_id, kind, subj), group in sorted(groups.items()):
        run = runs.get(run_id) or {}
        first = group[0]
        link = f"[{run_id}]({run['html_url']})" if run.get("html_url") else str(run_id)
        facts = [("Kind", f"`{kind}`: {KINDS[kind]}"),
                 ("Run", f"{link}, attempt {run.get('run_attempt', 1)}, event `{run.get('event', '?')}`, "
                         f"{run.get('conclusion') or run.get('status') or '?'}")]
        if run.get("head_sha"):
            facts.append(("Head commit", f"`{run['head_sha'][:12]}` on `{run.get('head_branch')}`"))
        if m := PR_IN_WHERE.search(first.where):
            facts.append(("Pull request", f"#{m.group(1)}"))
        if first.job:
            facts.append(("Job", f"`{first.job}`"))
        facts.append(("Detail", "; ".join(sorted({a.detail for a in group}))))
        shown = f"`{subj}`" if first.job else subj
        out.append(incidents.Occurrence(run_id, kind, subj, f"{incidents.TITLE_PREFIX}{KINDS[kind]}, {shown}",
                                        tuple(facts)))
    return out


# --- Fetch layer ----------------------------------------------------------------------------------

class Lazy(Mapping):
    """A mapping whose values are fetched on first access, then kept."""

    def __init__(self, fetch: Callable):
        self.fetch, self.cache = fetch, {}

    def __getitem__(self, key):
        if key not in self.cache:
            self.cache[key] = self.fetch(key)
        return self.cache[key]

    def __iter__(self):
        return iter(self.cache)

    def __len__(self) -> int:
        return len(self.cache)


def pages(path: str) -> list[dict]:
    return gh_json("api", "--paginate", "--slurp", path) or []


def fetch_runs(repo: str, workflow: str, start: datetime) -> list[dict]:
    created = quote(f">={start:%Y-%m-%dT%H:%M:%SZ}")
    return [r for page in pages(f"repos/{repo}/actions/workflows/{quote(workflow)}/runs?created={created}&per_page=100")
            for r in page["workflow_runs"]]


def fetch_prs(repo: str, base: str, start: datetime) -> list[dict]:
    """Pull requests towards the base updated since `start`, newest first."""
    out, page = [], 1
    while True:
        batch = gh_api(f"repos/{repo}/pulls?state=all&base={quote(base)}&sort=updated&direction=desc"
                       f"&per_page=100&page={page}")
        out += [p for p in batch if instant(p["updated_at"]) >= start]
        if len(batch) < 100 or instant(batch[-1]["updated_at"]) < start:
            return out
        page += 1


def fetch_jobs(repo: str, run_id: int) -> list[dict]:
    return [j for page in pages(f"repos/{repo}/actions/runs/{run_id}/jobs?filter=all&per_page=100")
            for j in page["jobs"]]


def fetch_annotations(repo: str, job_id: int) -> list[str]:
    return [a.get("message") or "" for a in gh_api(f"repos/{repo}/check-runs/{job_id}/annotations", paginate=True)]


def fetch_auto_merge(repo: str, number: int) -> list[tuple[datetime, bool]]:
    return [(instant(e["created_at"]), e["event"] == "auto_merge_enabled")
            for e in gh_api(f"repos/{repo}/issues/{number}/events?per_page=100", paginate=True)
            if e["event"] in ("auto_merge_enabled", "auto_merge_disabled")]


def fetch_behind(repo: str, base: str, key: tuple[str, datetime]) -> int | None:
    """Commits of the base (as it was at the instant) missing from the commit; None if unknown."""
    sha, at = key
    try:
        tip = git("rev-list", "--first-parent", "-1", f"--before={at:%Y-%m-%dT%H:%M:%SZ}", f"origin/{base}")
        return gh_api(f"repos/{repo}/compare/{tip}...{sha}")["behind_by"] if tip else None
    except RuntimeError:
        return None


def protection(repo: str, base: str) -> tuple[frozenset[str], bool]:
    """The required checks of the base and whether branches must be up to date (its rules)."""
    names, strict = set(), False
    for rule in gh_api(f"repos/{repo}/rules/branches/{quote(base)}", paginate=True):
        if rule.get("type") == "required_status_checks":
            p = rule.get("parameters") or {}
            names |= {c["context"] for c in p.get("required_status_checks") or []}
            strict = strict or bool(p.get("strict_required_status_checks_policy"))
    return frozenset(names), strict


def fetch_head(repo: str, workflow: str, run: dict) -> list[dict]:
    """The runs of the head commit of `run`, and the runs of its branch created since it (a newer
    one tells a cancellation by concurrency from a timeout)."""
    base = f"repos/{repo}/actions/workflows/{quote(workflow)}/runs?per_page=100"
    created = quote(f">={run['created_at']}")
    found = pages(f"{base}&head_sha={run['head_sha']}")
    found += pages(f"{base}&branch={quote(run['head_branch'])}&created={created}")
    return list({r["id"]: r for page in found for r in page["workflow_runs"]}.values())


def fetch_branch_prs(repo: str, base: str, branch: str) -> list[dict]:
    owner = repo.split("/")[0]
    return gh_api(f"repos/{repo}/pulls?state=all&base={quote(base)}&head={quote(f'{owner}:{branch}')}&per_page=100")


def load_settings(path: str, since: str | None = None) -> tuple[Settings, str, dict]:
    """The detection settings, the CI workflow and the raw `anomalies` section."""
    p = Path(path)
    data = yaml.safe_load((p if p.is_absolute() else root() / p).read_text())
    a = data["anomalies"]
    start = since or a["since"]
    start = start if isinstance(start, datetime) else instant(str(start))
    start = start if start.tzinfo else start.replace(tzinfo=timezone.utc)
    return Settings(data["base"], start, a["window_days"], a["blocked_minutes"]), data["ci_workflow"], a


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--run", type=int, help="analyse this CI run and its siblings on the same head")
    mode.add_argument("--sweep", action="store_true", help="every signal over the last `sweep_days`")
    mode.add_argument("--report", action="store_true", help="every anomaly over `window_days`; writes nothing")
    ap.add_argument("--since", help="override `anomalies.since` (ISO instant), for a local report")
    ap.add_argument("--dry-run", action="store_true", help="only print what would be recorded")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    s, workflow, section = load_settings(args.config, args.since)
    inc = incidents.load(args.config)
    repo, now = repository(), datetime.now(timezone.utc)
    required, strict = protection(repo, s.base)
    s = replace(s, required=required, strict=strict)
    jobs = Lazy(lambda run_id: fetch_jobs(repo, run_id))
    notes = Lazy(lambda job_id: fetch_annotations(repo, job_id))
    merges = Lazy(lambda n: fetch_auto_merge(repo, n))
    behind = Lazy(lambda key: fetch_behind(repo, s.base, key))
    log = Log("CI anomalies" + (f" of run {args.run}" if args.run else " (sweep)" if args.sweep else " (report)"))

    if args.run:
        run = gh_api(f"repos/{repo}/actions/runs/{args.run}")
        if PurePosixPath(run.get("path") or "").name != workflow:
            log(f"run {args.run} is not a run of `{workflow}`: nothing to analyse")
            return
        runs = fetch_head(repo, workflow, run)
        prs = fetch_branch_prs(repo, s.base, run["head_branch"])
        signals = tuple(x for x in SIGNALS if x != "blocked")   # an open pull request: the reconciliation
        by_id = {r["id"]: r for r in runs}
        found = [a for a in detect(runs, prs, jobs, notes, merges, behind, now, s, signals)
                 if by_id[a.run]["head_sha"] == run["head_sha"]]
        log(f"head {run['head_sha'][:12]} of `{run['head_branch']}`: {len(runs)} run(s)")
    else:
        if args.sweep:
            s = replace(s, window_days=section["sweep_days"])
        runs = fetch_runs(repo, workflow, s.start(now))
        prs = fetch_prs(repo, s.base, s.start(now))
        by_id = {r["id"]: r for r in runs}
        found = detect(runs, prs, jobs, notes, merges, behind, now, s)
        log(f"{len(runs)} run(s) since {s.start(now):%Y-%m-%d %H:%M} UTC, {len(prs)} pull request(s)")
    log(f"read on demand: jobs of {len(jobs)} run(s), annotations of {len(notes)} job(s), events of "
        f"{len(merges)} pull request(s), {len(behind)} comparison(s) with `{s.base}`")

    archive = root() / inc.archive
    archived = cited(archive.read_text()) if archive.exists() else set()
    found_occurrences = occurrences(found, by_id)
    if not args.report:
        incidents.file(repo, inc, found_occurrences, log, args.dry_run, archived)
        log(f"{len(found_occurrences)} occurrence(s) of an anomaly")
        return
    recs, trust = incidents.records(repo, inc.label), incidents.Trust(repo, inc.bots)
    for o in found_occurrences:
        action, n = incidents.decide(o, recs, trust, archived)
        state = {"reported": f"recorded in #{n}" if n else "archived",
                 "comment": f"NOT RECORDED (would be a comment on #{n})", "issue": "NOT RECORDED"}[action]
        log(f"{state}: run {o.run} [{o.kind}] {o.subject}: {dict(o.facts)['Detail']}")
    log(f"{len(found_occurrences)} occurrence(s) of an anomaly")


if __name__ == "__main__":
    main()
