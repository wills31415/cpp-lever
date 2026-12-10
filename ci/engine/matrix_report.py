#!/usr/bin/env python3
"""Unique failures per configuration: the evidence for keeping a configuration in every PR.

A failure is *unique* to a job when, in a run, that job is the only one that failed (besides the
jobs that only report, like the plan and the summary). A configuration that never fails alone
catches nothing the others do not; one that does is irreplaceable. Leaving "every PR" remains the
user's decision, on this evidence.

    matrix_report.py [--runs N] [--issue] [--dry-run]

Reads the completed runs of the CI workflow since the latest published release (read-only; at most
N, the most recent; the last N when nothing is released yet), prints a table (job, runs, failures,
unique failures) and writes it to the step summary. With --issue, keeps it as the body of one issue
titled "Matrix: unique failures by configuration" (created if missing), labelled `report`: a
standing measurement, not a task. The table starts afresh at each release: when the latest release
differs from the one the body counts from, the closed cycle's table is kept as a comment first.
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

TITLE = "Matrix: unique failures by configuration"
LABEL = "report"
LABEL_DESCRIPTION = "A standing measurement, kept up to date by the CI: evidence for the user's decisions"
MARKER = "<!-- matrix-report-since: {} -->"
FOOTER = "Updated by the matrix report workflow"
REPORTING = {"Plan", "Summary"}       # jobs that report, never test
FAILED = {"failure", "timed_out"}


def tally(runs: list[list[dict]]) -> tuple[Counter, Counter, Counter]:
    """Per job name: runs where it ran, its failures, its unique failures."""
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


def heading(count: int, release: dict | None, cap: int) -> str:
    """The first line of the report: which runs it counts."""
    if release is None:
        return f"Last {count} completed CI runs (no release yet)."
    since = f"since release {release['tag_name']} ({release['published_at'][:10]})"
    capped = f", the most recent {cap}" if count >= cap else ""
    return f"Completed CI runs {since}: {count}{capped}."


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


def fetch(repo: str, workflow: str, cap: int, release: dict | None) -> list[list[dict]]:
    """The jobs of the completed runs since the release (all pages), or of the last ones; at most cap."""
    query = f"repos/{repo}/actions/workflows/{workflow}/runs?status=completed"
    if release is None:
        out = gh("api", f"{query}&per_page={min(cap, 100)}", "--jq", ".workflow_runs[] | .id")
    else:  # created >= the publication, ">=" percent-encoded
        out = gh("api", "--paginate", f"{query}&per_page=100&created=%3E%3D{release['published_at']}",
                 "--jq", ".workflow_runs[] | .id")
    result = []
    for run_id in out.split()[:cap]:
        jobs = gh("api", "--paginate", f"repos/{repo}/actions/runs/{run_id}/jobs?per_page=100", "--jq", ".jobs[]")
        result.append([json.loads(line) for line in jobs.splitlines() if line.strip()])
    return result


def keep_in_issue(repo: str, body: str, release: dict | None, dry: bool) -> None:
    found = gh("issue", "list", "--repo", repo, "--state", "open", "--search", f'"{TITLE}" in:title',
               "--json", "number", "-q", ".[].number").split()
    old_body = gh("issue", "view", found[0], "--repo", repo, "--json", "body", "-q", ".body") if found else ""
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
    ap.add_argument("--workflow", default="ci.yml")
    ap.add_argument("--issue", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    repo = os.environ.get("GITHUB_REPOSITORY") or gh("repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner").strip()
    release = latest_release(repo)
    runs = fetch(repo, args.workflow, args.runs, release)
    report = table(*tally(runs), heading(len(runs), release, args.runs))
    print(report)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write(f"## {TITLE}\n\n{report}")
    if args.issue:
        marker = MARKER.format(release["tag_name"]) if release else ""
        keep_in_issue(repo, report + f"\n{FOOTER}; the count starts afresh at each "
                      "release, the closed cycles are kept as comments. A configuration leaves \"every PR\" only "
                      f"on this evidence and by the user's decision.\n{marker}\n", release, args.dry_run)
    return 0


if __name__ == "__main__":
    sys.exit(main())
