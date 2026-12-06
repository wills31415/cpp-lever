#!/usr/bin/env python3
"""Summary of a run: the verdict of the required check, with measured durations.

    summary.py --needs <json> [--repo OWNER/NAME --run ID]

--needs is the `needs` context of the Summary job (job group -> result). The run is green when
every group succeeded. With --repo and --run (and GH_TOKEN), the jobs of the run are read from the
API to report, measured and never written by hand: each job's queue and run time, the critical
path (the run lasts as long as its slowest chain of jobs) and the measured peak of simultaneous
jobs. Writes Markdown to $GITHUB_STEP_SUMMARY when set; exits 1 when the run is not green.
"""

from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
from datetime import datetime


def parse_time(value: str | None) -> datetime | None:
    return datetime.fromisoformat(value.replace("Z", "+00:00")) if value else None


def run_jobs(repo: str, run: str) -> list[dict]:
    out = subprocess.run(["gh", "api", "--paginate", f"repos/{repo}/actions/runs/{run}/jobs?per_page=100",
                          "--jq", ".jobs[]"], check=True, capture_output=True, text=True).stdout
    return [json.loads(line) for line in out.splitlines() if line.strip()]


def minutes(seconds: float) -> str:
    return f"{int(seconds // 60)} min {int(seconds % 60):02d} s"


def measures(jobs: list[dict]) -> list[str]:
    """Durations, critical path and measured peak of the finished jobs of the run."""
    done = [j for j in jobs if parse_time(j.get("started_at")) and parse_time(j.get("completed_at"))]
    if not done:
        return []
    lines = ["", "| Job | Result | Queued | Ran |", "|---|---|---|---|"]
    events = []
    for j in sorted(done, key=lambda j: j["started_at"]):
        created, started, completed = (parse_time(j.get(k)) for k in ("created_at", "started_at", "completed_at"))
        queued = (started - created).total_seconds() if created else 0.0
        ran = (completed - started).total_seconds()
        lines.append(f"| {j['name']} | {j.get('conclusion') or j.get('status')} | {minutes(queued)} | {minutes(ran)} |")
        if ran > 0:
            events += [(started, 1), (completed, -1)]
    peak = current = 0
    for _, delta in sorted(events, key=lambda e: (e[0], e[1])):
        current += delta
        peak = max(peak, current)
    first = min(parse_time(j.get("created_at")) or parse_time(j["started_at"]) for j in done)
    last = max(done, key=lambda j: j["completed_at"])
    lines += ["", f"Critical path: {minutes((parse_time(last['completed_at']) - first).total_seconds())} "
                  f"until the end of the slowest job, `{last['name']}`.",
              f"Measured peak: {peak} simultaneous jobs."]
    return lines


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--needs", required=True)
    ap.add_argument("--repo")
    ap.add_argument("--run")
    args = ap.parse_args()
    needs = json.loads(args.needs)
    bad = sorted(group for group, value in needs.items() if value.get("result") != "success")
    lines = ["## Summary", "",
             "Green: every job succeeded." if not bad else f"Not green: {', '.join(bad)}.",
             "", "| Job group | Result |", "|---|---|"]
    lines += [f"| {group} | {value.get('result')} |" for group, value in needs.items()]
    if args.repo and args.run:
        try:
            lines += measures([j for j in run_jobs(args.repo, args.run) if j["name"] != "Summary"])
        except (subprocess.CalledProcessError, KeyError, ValueError) as error:
            lines += ["", f"Measures unavailable: {error}"]
    text = "\n".join(lines) + "\n"
    print(text)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write(text)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
