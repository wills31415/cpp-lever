#!/usr/bin/env python3
"""Timeouts per job computed on the history (charter §7.3): a job that hangs is stopped after a
bound learnt from its own past runs, not after a constant written by hand.

The rule lives in the `timeouts` section of the circuit configuration:

    timeouts:
      runs: 20               # successful runs of the CI workflow read
      factor: 3              # margin over the longest observed run time
      floor_minutes: 10
      ceiling_minutes: 60
      default_minutes: 60    # a job without history
      idle_step: <name>      # optional: a job where this step ran did nothing; not a sample

For each job name: clamp(ceil(factor x longest observed run time), floor, ceiling), or the default
when the job has no sample. The history is read through `gh api` (read-only); when it cannot be
read, every job gets the default and the reason is reported, never an error: a timeout bound must
not stop the tests.

The output (`--output FILE`) is the JSON `{"default": minutes, "jobs": {name: minutes}}` read by
`inventory.py matrix --timeouts FILE`.

Usage: timeouts.py [--root DIR] [--config ci/circuit.yml] [--repo OWNER/NAME] [--output FILE]
"""

from __future__ import annotations

import argparse
import json
import math
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path

import yaml

CONFIG = "ci/circuit.yml"
SECTION = "timeouts"


class TimeoutsError(Exception):
    """A configuration error, naming the file and the key."""


@dataclass(frozen=True)
class Rule:
    runs: int
    factor: float
    floor: int
    ceiling: int
    default: int
    idle_step: str | None = None

    def minutes(self, longest_seconds: float | None) -> int:
        """The timeout of a job whose longest observed run lasted `longest_seconds` (None: no
        history)."""
        if longest_seconds is None:
            return self.default
        bound = math.ceil(self.factor * longest_seconds / 60)
        return max(self.floor, min(self.ceiling, bound))


def load_rule(root: Path, config: str = CONFIG) -> Rule:
    path = root / config
    if not path.is_file():
        raise TimeoutsError(f"{config}: file not found")
    section = (yaml.safe_load(path.read_text(encoding="utf-8")) or {}).get(SECTION)
    if not isinstance(section, dict):
        raise TimeoutsError(f"{config}: missing section '{SECTION}'")
    values = {}
    for key in ("runs", "factor", "floor_minutes", "ceiling_minutes", "default_minutes"):
        value = section.get(key)
        if isinstance(value, bool) or not isinstance(value, (int, float)) or value <= 0:
            raise TimeoutsError(f"{config}: {SECTION}.{key}: expected a positive number")
        values[key] = value
    for key in ("runs", "floor_minutes", "ceiling_minutes", "default_minutes"):
        if not isinstance(values[key], int):
            raise TimeoutsError(f"{config}: {SECTION}.{key}: expected an integer")
    if values["floor_minutes"] > values["ceiling_minutes"]:
        raise TimeoutsError(f"{config}: {SECTION}: floor_minutes exceeds ceiling_minutes")
    return Rule(values["runs"], float(values["factor"]), values["floor_minutes"],
                values["ceiling_minutes"], values["default_minutes"], section.get("idle_step"))


# --- Pure computation ----------------------------------------------------------------------------

def _time(value: str | None) -> datetime | None:
    return datetime.fromisoformat(value.replace("Z", "+00:00")) if value else None


def run_time(job: dict, idle_step: str | None = None) -> float | None:
    """The run time in seconds of a successful job, or None when it is not a sample (not
    successful, not timed, or idle: its `idle_step` ran)."""
    if job.get("conclusion") != "success":
        return None
    started, completed = _time(job.get("started_at")), _time(job.get("completed_at"))
    if started is None or completed is None:
        return None
    if idle_step and any(s.get("name") == idle_step and s.get("conclusion") == "success"
                         for s in job.get("steps") or []):
        return None
    return max(0.0, (completed - started).total_seconds())


def longest(runs: list[list[dict]], idle_step: str | None = None) -> dict[str, tuple[float, int]]:
    """Job name -> (longest run time in seconds, number of samples), over the jobs of the runs."""
    out: dict[str, tuple[float, int]] = {}
    for jobs in runs:
        for job in jobs:
            seconds = run_time(job, idle_step)
            if seconds is None:
                continue
            best, count = out.get(job["name"], (0.0, 0))
            out[job["name"]] = (max(best, seconds), count + 1)
    return out


def compute(runs: list[list[dict]], rule: Rule) -> dict:
    """The timeouts file: `{"default": minutes, "jobs": {name: minutes}}`, names sorted."""
    observed = longest(runs, rule.idle_step)
    return {"default": rule.default,
            "jobs": {name: rule.minutes(observed[name][0]) for name in sorted(observed)}}


def table(runs: list[list[dict]], rule: Rule, note: str = "") -> str:
    """Markdown view of the timeouts, for the step summary."""
    observed = longest(runs, rule.idle_step)
    lines = ["### Timeouts", "",
             f"Rule: clamp(ceil({rule.factor:g} x longest run time), {rule.floor}, {rule.ceiling}) "
             f"minutes over {len(runs)} successful run(s); any other job: {rule.default} minutes.", ""]
    if note:
        lines += [f"> {note}", ""]
    if observed:
        lines += ["| Job | Samples | Longest run | Timeout |", "|---|---:|---:|---:|"]
        for name in sorted(observed):
            seconds, count = observed[name]
            lines.append(f"| {name} | {count} | {int(seconds // 60)} min {int(seconds % 60):02d} s "
                         f"| {rule.minutes(seconds)} min |")
    return "\n".join(lines) + "\n"


# --- History (read-only API) ---------------------------------------------------------------------

def gh_lines(path: str, jq: str) -> list:
    out = subprocess.run(["gh", "api", "--paginate", path, "--jq", jq],
                         check=True, capture_output=True, text=True).stdout
    return [json.loads(line) for line in out.splitlines() if line.strip()]


def history(repo: str, workflow: str, count: int) -> list[list[dict]]:
    """The jobs of the last `count` successful runs of `workflow`, most recent first."""
    out = subprocess.run(["gh", "api", f"repos/{repo}/actions/workflows/{workflow}/runs"
                          f"?status=success&per_page={count}", "--jq", ".workflow_runs[].id"],
                         check=True, capture_output=True, text=True).stdout
    ids = [line.strip() for line in out.splitlines() if line.strip()][:count]
    # One request per run, in parallel (read one after the other, they took most of the plan job).
    with ThreadPoolExecutor(max_workers=8) as pool:
        return list(pool.map(lambda run: gh_lines(f"repos/{repo}/actions/runs/{run}/jobs?per_page=100", ".jobs[]"), ids))


def repository() -> str:
    return os.environ.get("GITHUB_REPOSITORY") or subprocess.run(
        ["gh", "repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner"],
        check=True, capture_output=True, text=True).stdout.strip()


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2], help="repository root")
    ap.add_argument("--config", default=CONFIG)
    ap.add_argument("--repo", help="owner/name (default: from the environment or gh)")
    ap.add_argument("--output", type=Path, help="write the timeouts file here")
    args = ap.parse_args(argv)
    try:
        rule = load_rule(args.root, args.config)
        workflow = (yaml.safe_load((args.root / args.config).read_text(encoding="utf-8")) or {}).get("ci_workflow")
        if not workflow:
            raise TimeoutsError(f"{args.config}: missing key 'ci_workflow'")
    except TimeoutsError as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    note = ""
    try:
        runs = history(args.repo or repository(), workflow, rule.runs)
    except (subprocess.CalledProcessError, OSError, ValueError, KeyError) as e:
        detail = e.stderr.strip() if isinstance(e, subprocess.CalledProcessError) and e.stderr else str(e)
        note = f"History unavailable ({detail}): every job gets the default timeout."
        print(f"::warning::{note}", file=sys.stderr)
        runs = []
    result = compute(runs, rule)
    text = table(runs, rule, note)
    print(text, end="")
    if args.output:
        args.output.write_text(json.dumps(result, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as f:
            f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
