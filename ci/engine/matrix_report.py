#!/usr/bin/env python3
"""Unique failures per configuration: the evidence for keeping a configuration in every PR.

A failure is *unique* to a job when, in a run, that job is the only one that failed (besides the
jobs that only report, like the plan and the summary). A configuration that never fails alone
catches nothing the others do not; one that does is irreplaceable. Leaving "every PR" remains the
user's decision, on this evidence.

    matrix_report.py [--runs N] [--run ID] [--issue] [--dry-run]

Reads the completed runs of the CI workflow since the latest published release (read-only; at most
N, the most recent; the last N when nothing is released yet), prints a table (job, runs, failures,
unique failures) and writes it to the step summary. With --issue, keeps it as the body of one issue
titled "Matrix: unique failures by configuration" (created if missing), labelled `report`: a
standing measurement, not a task. The table starts afresh at each release: when the latest release
differs from the one the body counts from, the closed cycle's table is kept as a comment first.

Every attempt of a run counts (a re-run does not hide the failure it followed), and a job stopped at
its time limit counts as a failure (the provider reports it `cancelled`, with an annotation; a job
cancelled by a newer run does not count). With --run ID (the end of one CI run), only that run is
added to the counts the issue keeps (a hidden data marker: the attempts already counted, so that an
update is idempotent); a new release, or no data, recounts everything.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent / "circuit"))

from anomalies import TIMEOUT_MARK  # noqa: E402  the provider's annotation of a time limit

TITLE = "Matrix: unique failures by configuration"
LABEL = "report"
LABEL_DESCRIPTION = "A standing measurement, kept up to date by the CI: evidence for the user's decisions"
MARKER = "<!-- matrix-report-since: {} -->"
DATA = "<!-- matrix-report-data: {} -->"
FOOTER = "Updated by the matrix report workflow"
REPORTING = {"Plan", "Summary"}       # jobs that report, never test
FAILED = {"failure", "timed_out"}


def resolve_timeouts(jobs: list[dict], annotations) -> list[dict]:
    """A cancelled job whose annotations say it reached its time limit is a failure (`timed_out`)."""
    out = []
    for job in jobs:
        if job.get("conclusion") == "cancelled" and any(TIMEOUT_MARK in m for m in annotations(job["id"])):
            job = {**job, "conclusion": "timed_out"}
        out.append(job)
    return out


def attempts(run_id: int, jobs: list[dict]) -> dict[str, list[dict]]:
    """The jobs of a run grouped by attempt, keyed "run/attempt". A re-run of the failed jobs copies the
    others into the new attempt with their times unchanged: those copies did not run again, and are left
    out (a job counts once per execution)."""
    out: dict[str, list[dict]] = {}
    seen: set[tuple] = set()
    for job in sorted(jobs, key=lambda j: j.get("run_attempt", 1)):
        execution = (job["name"], job.get("started_at"), job.get("completed_at"))
        if job.get("run_attempt", 1) > 1 and execution in seen:
            continue
        seen.add(execution)
        out.setdefault(f"{run_id}/{job.get('run_attempt', 1)}", []).append(job)
    return out


def tally(runs: list[list[dict]]) -> tuple[Counter, Counter, Counter]:
    """Per job name, over attempts (lists of jobs): where it ran, its failures, its unique failures."""
    ran, failures, unique = Counter(), Counter(), Counter()
    for jobs in runs:
        tested = [j for j in jobs if j["name"] not in REPORTING and j.get("conclusion") not in (None, "skipped", "cancelled")]
        failed = [j["name"] for j in tested if j["conclusion"] in FAILED]
        ran.update(j["name"] for j in tested)
        failures.update(failed)
        if len(failed) == 1:
            unique[failed[0]] += 1
    return ran, failures, unique


def table(ran: Counter, failures: Counter, unique: Counter, heading: str) -> str:
    lines = [heading, "", "| Job | Ran | Failures | Unique failures |", "|---|---|---|---|"]
    for name in sorted(ran, key=lambda n: (-unique[n], -failures[n], n)):
        lines.append(f"| {name} | {ran[name]} | {failures[name]} | {unique[name]} |")
    return "\n".join(lines) + "\n"


def heading(count: int, release: dict | None, cap: int, attempts_count: int | None = None) -> str:
    """The first line of the report: which runs it counts (and their attempts when re-runs added some)."""
    extra = f" ({attempts_count} attempts)" if attempts_count and attempts_count != count else ""
    if release is None:
        return f"Last {count} completed CI runs{extra} (no release yet)."
    since = f"since release {release['tag_name']} ({release['published_at'][:10]})"
    capped = f", the most recent {cap}" if count >= cap else ""
    return f"Completed CI runs {since}: {count}{extra}{capped}."


def data_of(body: str) -> dict | None:
    """The counts a report body keeps (None for a body without them)."""
    prefix, suffix = DATA.split("{}")
    start = body.find(prefix)
    if start < 0:
        return None
    end = body.find(suffix, start + len(prefix))
    try:
        return json.loads(body[start + len(prefix):end]) if end >= 0 else None
    except json.JSONDecodeError:
        return None


def merge(data: dict | None, new: dict[str, list[dict]]) -> dict:
    """The counts with the attempts not counted yet added: idempotent."""
    out = {"counted": [], "ran": {}, "failures": {}, "unique": {}} if data is None else \
        {k: (list(v) if k == "counted" else dict(v)) for k, v in data.items()}
    fresh = [key for key in sorted(new) if key not in set(out["counted"])]
    ran, failures, unique = tally([new[key] for key in fresh])
    for name, counter in (("ran", ran), ("failures", failures), ("unique", unique)):
        total = Counter(out[name])
        total.update(counter)
        out[name] = dict(total)
    out["counted"] += fresh
    return out


def runs_counted(data: dict) -> int:
    return len({key.split("/")[0] for key in data["counted"]})


def since_of(body: str) -> str | None:
    """The release a report body counts from, from its marker (None for a body without one)."""
    prefix, suffix = MARKER.split("{}")
    start = body.find(prefix)
    if start < 0:
        return None
    end = body.find(suffix, start + len(prefix))
    return body[start + len(prefix):end].strip() if end >= 0 else None


def closed_cycle(old_body: str, release: dict) -> str | None:
    """The comment that keeps the previous cycle's table, when the latest release starts a new one."""
    previous = since_of(old_body)
    if previous == release["tag_name"] or not old_body.strip():
        return None
    span = f"from {previous} to {release['tag_name']}" if previous else f"before {release['tag_name']}"
    table_part = old_body.split(MARKER.split("{}")[0])[0].split(FOOTER)[0].rstrip()
    return f"Closed cycle, runs {span}:\n\n{table_part}\n"


def gh(*args: str) -> str:
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout


def latest_release(repo: str) -> dict | None:
    try:
        return json.loads(gh("api", f"repos/{repo}/releases/latest"))
    except subprocess.CalledProcessError:  # 404: nothing released yet
        return None


def fetch_run(repo: str, run_id: int) -> dict[str, list[dict]]:
    """The jobs of every attempt of a run, the time limits resolved."""
    jobs = gh("api", "--paginate", f"repos/{repo}/actions/runs/{run_id}/jobs?filter=all&per_page=100", "--jq", ".jobs[]")
    parsed = [json.loads(line) for line in jobs.splitlines() if line.strip()]

    def annotations(job_id: int) -> list[str]:
        out = gh("api", "--paginate", f"repos/{repo}/check-runs/{job_id}/annotations", "--jq", ".[].message")
        return out.splitlines()
    return attempts(run_id, resolve_timeouts(parsed, annotations))


def fetch(repo: str, workflow: str, cap: int, release: dict | None) -> dict[str, list[dict]]:
    """The attempts of the completed runs since the release (all pages), or of the last ones; at most cap runs."""
    # The status is filtered here, not by the API: its `status=completed` lags behind (a run completed
    # minutes ago is left out, #143).
    query = f"repos/{repo}/actions/workflows/{workflow}/runs?"
    completed = '.workflow_runs[] | select(.status == "completed") | .id'
    if release is None:
        out = gh("api", f"{query}per_page=100", "--jq", completed)
    else:  # created >= the publication, ">=" percent-encoded
        out = gh("api", "--paginate", f"{query}per_page=100&created=%3E%3D{release['published_at']}", "--jq", completed)
    result: dict[str, list[dict]] = {}
    for run_id in out.split()[:cap]:
        result.update(fetch_run(repo, int(run_id)))
    return result


def current_issue(repo: str) -> tuple[str | None, str]:
    """The report's open issue and its body (None and "" when there is none)."""
    found = gh("issue", "list", "--repo", repo, "--state", "open", "--search", f'"{TITLE}" in:title',
               "--json", "number", "-q", ".[].number").split()
    return (found[0], gh("issue", "view", found[0], "--repo", repo, "--json", "body", "-q", ".body")) if found else (None, "")


def keep_in_issue(repo: str, body: str, release: dict | None, dry: bool) -> None:
    number, old_body = current_issue(repo)
    found = [number] if number else []
    comment = closed_cycle(old_body, release) if found and release else None
    if dry:
        print(f"would {'update issue #' + found[0] if found else 'create the issue'}"
              f"{', keeping the closed cycle as a comment' if comment else ''}")
        return
    from common import ensure_label
    ensure_label(repo, LABEL, LABEL_DESCRIPTION)
    if comment:
        gh("issue", "comment", found[0], "--repo", repo, "--body", comment)
    if found:
        gh("issue", "edit", found[0], "--repo", repo, "--body", body, "--add-label", LABEL)
    else:
        gh("issue", "create", "--repo", repo, "--title", TITLE, "--body", body, "--label", LABEL)



def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=300, help="at most this many runs, the most recent")
    ap.add_argument("--run", type=int, help="add this completed run to the counts the issue keeps")
    ap.add_argument("--workflow", default="ci.yml")
    ap.add_argument("--issue", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    repo = os.environ.get("GITHUB_REPOSITORY") or gh("repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner").strip()
    release = latest_release(repo)
    data = None
    if args.run is not None and args.issue:
        _, old_body = current_issue(repo)
        kept = data_of(old_body)
        same_cycle = kept is not None and since_of(old_body) == (release["tag_name"] if release else None)
        run = json.loads(gh("api", f"repos/{repo}/actions/runs/{args.run}"))
        before = release is not None and run["created_at"] < release["published_at"]
        if same_cycle:
            data = kept if before else merge(kept, fetch_run(repo, args.run))
    if data is None:  # a full count: by default, at a new release, or without kept counts
        data = merge(None, fetch(repo, args.workflow, args.runs, release))
    ran, failures, unique = Counter(data["ran"]), Counter(data["failures"]), Counter(data["unique"])
    report = table(ran, failures, unique, heading(runs_counted(data), release, args.runs, len(data["counted"])))
    print(report)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write(f"## {TITLE}\n\n{report}")
    if args.issue:
        marker = MARKER.format(release["tag_name"]) if release else ""
        kept = DATA.format(json.dumps(data, separators=(",", ":"), sort_keys=True))
        keep_in_issue(repo, report + f"\n{FOOTER} after each CI run and each release; the count starts afresh at each "
                      "release, the closed cycles are kept as comments. A configuration leaves \"every PR\" only "
                      f"on this evidence and by the user's decision.\n{marker}\n{kept}\n", release, args.dry_run)
    return 0


if __name__ == "__main__":
    sys.exit(main())
