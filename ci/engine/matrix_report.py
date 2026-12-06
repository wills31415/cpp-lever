#!/usr/bin/env python3
"""Unique failures per configuration: the evidence for keeping a configuration in every PR.

A failure is *unique* to a job when, in a run, that job is the only one that failed (besides the
jobs that only report, like the plan and the summary). A configuration that never fails alone
catches nothing the others do not; one that does is irreplaceable. Leaving "every PR" remains the
user's decision, on this evidence.

    matrix_report.py [--runs N] [--issue] [--dry-run]

Reads the last N completed runs of the CI workflow (read-only), prints a table (job, runs, failures,
unique failures) and writes it to the step summary; with --issue, keeps it as the body of one issue
titled "Matrix: unique failures by configuration" (created if missing).
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from collections import Counter

TITLE = "Matrix: unique failures by configuration"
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


def table(ran: Counter, failures: Counter, unique: Counter, count: int) -> str:
    lines = [f"Last {count} completed CI runs.", "", "| Job | Ran | Failures | Unique failures |", "|---|---|---|---|"]
    for name in sorted(ran, key=lambda n: (-unique[n], -failures[n], n)):
        lines.append(f"| {name} | {ran[name]} | {failures[name]} | {unique[name]} |")
    return "\n".join(lines) + "\n"


def gh(*args: str) -> str:
    return subprocess.run(["gh", *args], check=True, capture_output=True, text=True).stdout


def fetch(repo: str, workflow: str, count: int) -> list[list[dict]]:
    runs = json.loads(gh("api", f"repos/{repo}/actions/workflows/{workflow}/runs?status=completed&per_page={count}"))["workflow_runs"]
    result = []
    for run in runs:
        out = gh("api", "--paginate", f"repos/{repo}/actions/runs/{run['id']}/jobs?per_page=100", "--jq", ".jobs[]")
        result.append([json.loads(line) for line in out.splitlines() if line.strip()])
    return result


def keep_in_issue(repo: str, body: str, dry: bool) -> None:
    found = gh("issue", "list", "--repo", repo, "--state", "open", "--search", f'"{TITLE}" in:title',
               "--json", "number", "-q", ".[].number").split()
    if dry:
        print(f"would {'update issue #' + found[0] if found else 'create the issue'}")
    elif found:
        gh("issue", "edit", found[0], "--repo", repo, "--body", body)
    else:
        gh("issue", "create", "--repo", repo, "--title", TITLE, "--body", body)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runs", type=int, default=100)
    ap.add_argument("--workflow", default="ci.yml")
    ap.add_argument("--issue", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    repo = os.environ.get("GITHUB_REPOSITORY") or gh("repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner").strip()
    runs = fetch(repo, args.workflow, args.runs)
    report = table(*tally(runs), len(runs))
    print(report)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write(f"## {TITLE}\n\n{report}")
    if args.issue:
        keep_in_issue(repo, report + "\nUpdated by the matrix report workflow; a configuration leaves "
                      "\"every PR\" only on this evidence and by the user's decision.\n", args.dry_run)
    return 0


if __name__ == "__main__":
    sys.exit(main())
