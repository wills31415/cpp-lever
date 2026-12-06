#!/usr/bin/env python3
"""Provider image log (charter §7.8): the images of the provider's runners that cannot be pinned
are not a hidden input as long as every change of them is logged.

Each job that runs outside a container uploads an artifact `<artifact><job id>` (prefix from the
`images` section of the circuit configuration) holding one JSON object:
`{"job": name, "runner": label, "image": image name, "version": image version}`.

This script reads those artifacts from the latest successful run of the CI workflow (read-only
API), keeps per runner label the newest image version observed, compares it with the last one
logged, and logs each change as a comment of ONE issue (title and label from the configuration;
created when missing, its first comment lists every runner). Each comment carries the full state
in a hidden marker, so the issue itself is the memory of the watch. A version older than the one
logged is not a change: a provider rolls its images out gradually, and a run may still land on the
previous one.

An API failure is reported (and annotated as a warning) without failing: the next day retries.
With --dry-run, nothing is written: the comment that would be posted is printed.

Usage: images.py [--dry-run] [--root DIR] [--config ci/circuit.yml] [--repo OWNER/NAME]
"""

from __future__ import annotations

import argparse
import io
import json
import re
import subprocess
import sys
import zipfile
from pathlib import Path

import yaml

ENGINE = Path(__file__).resolve().parent
sys.path.insert(0, str(ENGINE / "circuit"))

CONFIG = "ci/circuit.yml"
MARKER = re.compile(r"<!-- images-state: (\{.*?\}) -->", re.DOTALL)


class ImagesError(Exception):
    """A configuration error."""


# --- Pure comparison -----------------------------------------------------------------------------

def version_key(version: str) -> tuple:
    """Numeric parts compare as numbers; a version that is not numeric compares as text, after."""
    try:
        return (0, tuple(int(x) for x in str(version).split(".")))
    except ValueError:
        return (1, str(version))


def observe(records: list[dict]) -> dict[str, dict]:
    """Runner label -> {"image", "version", "jobs"}: the newest version seen on that runner, with
    the jobs that saw it."""
    out: dict[str, dict] = {}
    for r in records:
        runner, image, version = str(r.get("runner") or "?"), str(r.get("image") or "?"), str(r.get("version") or "?")
        seen = out.get(runner)
        if seen is None or (image, version_key(version)) > (seen["image"], version_key(seen["version"])):
            out[runner] = {"image": image, "version": version, "jobs": [str(r.get("job", "?"))]}
        elif (seen["image"], seen["version"]) == (image, version):
            seen["jobs"].append(str(r.get("job", "?")))
    for seen in out.values():
        seen["jobs"].sort()
    return dict(sorted(out.items()))


def compare(previous: dict | None, observed: dict[str, dict]) -> tuple[list[tuple], dict]:
    """The changes to log and the new state (runner -> {"image", "version"}).

    A change is (runner, before or None, after); before/after are {"image", "version"}. An image
    name that differs, or a newer version, is a change; an older version is not (gradual rollout).
    Runners not observed keep their last logged entry."""
    state = {k: dict(v) for k, v in (previous or {}).items()}
    changes = []
    for runner, seen in observed.items():
        now = {"image": seen["image"], "version": seen["version"]}
        before = state.get(runner)
        if before is None or before["image"] != now["image"] or \
                version_key(now["version"]) > version_key(before["version"]):
            changes.append((runner, before, now))
            state[runner] = now
    return changes, dict(sorted(state.items()))


def last_state(comments: list[str]) -> dict | None:
    """The state carried by the last comment that has one (None: nothing logged yet)."""
    for body in reversed(comments):
        if m := MARKER.search(body or ""):
            try:
                return json.loads(m.group(1))
            except ValueError:
                continue
    return None


def comment(previous: dict | None, observed: dict[str, dict], changes: list[tuple], state: dict,
            run_url: str) -> str | None:
    """The comment to post, or None when nothing changed."""
    if not changes:
        return None
    if previous is None:
        lines = [f"First observation of the runner images (run {run_url}):", "",
                 "| Runner | Image | Version | Jobs |", "|---|---|---|---|"]
        lines += [f"| `{r}` | {s['image']} | {s['version']} | {', '.join(s['jobs'])} |"
                  for r, s in observed.items()]
    else:
        lines = [f"Runner image change (run {run_url}):", "",
                 "| Runner | Before | After |", "|---|---|---|"]
        for runner, before, after in changes:
            was = f"{before['image']} {before['version']}" if before else "(not observed before)"
            lines.append(f"| `{runner}` | {was} | {after['image']} {after['version']} |")
    lines += ["", f"<!-- images-state: {json.dumps(state, sort_keys=True)} -->"]
    return "\n".join(lines) + "\n"


# --- I/O (read-only API, except the comment) -----------------------------------------------------

def load_config(root: Path, config: str) -> tuple[str, dict]:
    data = yaml.safe_load((root / config).read_text(encoding="utf-8")) or {}
    section, workflow = data.get("images"), data.get("ci_workflow")
    if not workflow:
        raise ImagesError(f"{config}: missing key 'ci_workflow'")
    if not isinstance(section, dict) or not all(section.get(k) for k in ("artifact", "issue", "label")):
        raise ImagesError(f"{config}: section 'images' needs 'artifact', 'issue' and 'label'")
    return workflow, section


def recent_runs(repo: str, workflow: str, count: int = 20) -> list[dict]:
    """The latest successful runs, newest first."""
    from common import gh_api
    return gh_api(f"repos/{repo}/actions/workflows/{workflow}/runs?status=success&per_page={count}").get("workflow_runs") or []


def records(repo: str, run: int, prefix: str) -> list[dict]:
    """The JSON records of the run's artifacts whose name starts with `prefix`."""
    from common import gh_json
    out = []
    pages = gh_json("api", "--paginate", "--slurp", f"repos/{repo}/actions/runs/{run}/artifacts?per_page=100")
    for a in (a for page in pages for a in page.get("artifacts", [])):
        if not a["name"].startswith(prefix) or a.get("expired"):
            continue
        p = subprocess.run(["gh", "api", f"repos/{repo}/actions/artifacts/{a['id']}/zip"], capture_output=True)
        if p.returncode != 0:
            raise RuntimeError(f"artifact {a['name']}: {p.stderr.decode(errors='replace').strip()}")
        with zipfile.ZipFile(io.BytesIO(p.stdout)) as z:
            out += [json.loads(z.read(name)) for name in z.namelist() if name.endswith(".json")]
    return out


def find_issue(repo: str, title: str, label: str) -> dict | None:
    from common import gh_api
    issues = gh_api(f"repos/{repo}/issues?state=open&labels={label}&per_page=100", paginate=True)
    return next((i for i in issues if i.get("title") == title and "pull_request" not in i), None)


def issue_comments(repo: str, number: int) -> list[str]:
    from common import gh_api
    return [c.get("body", "") for c in gh_api(f"repos/{repo}/issues/{number}/comments?per_page=100", paginate=True)]


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dry-run", action="store_true", help="print the comment instead of posting it")
    ap.add_argument("--root", type=Path, default=ENGINE.parents[1], help="repository root")
    ap.add_argument("--config", default=CONFIG)
    ap.add_argument("--repo", help="owner/name (default: from the environment or gh)")
    args = ap.parse_args(argv)
    from common import Log, ensure_label, gh, repository
    log = Log("Provider images" + (" (dry run)" if args.dry_run else ""))
    try:
        workflow, cfg = load_config(args.root, args.config)
    except ImagesError as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    try:
        repo = args.repo or repository()
        # The newest successful run that recorded images: a run of an older branch (the release
        # branch, built before the records existed) or one with nothing to test has none.
        run, found = None, []
        for candidate in recent_runs(repo, workflow):
            found = records(repo, candidate["id"], cfg["artifact"])
            if found:
                run = candidate
                break
        if run is None:
            log(f"no recent successful run of {workflow} recorded `{cfg['artifact']}*` artifacts "
                f"(no job outside a container, or expired): nothing to compare")
            return 0
        observed = observe(found)
        issue = find_issue(repo, cfg["issue"], cfg["label"])
        previous = last_state(issue_comments(repo, issue["number"])) if issue else None
        changes, state = compare(previous, observed)
        body = comment(previous, observed, changes, state, run["html_url"])
        for runner, s in observed.items():
            log(f"`{runner}`: {s['image']} {s['version']} ({len(s['jobs'])} job(s))")
        if body is None:
            log("no image change since the last logged one")
            return 0
        where = f"issue #{issue['number']}" if issue else f"a new issue \"{cfg['issue']}\""
        if args.dry_run:
            log(f"would comment on {where}:")
            print(body, end="")
            return 0
        if issue is None:
            ensure_label(repo, cfg["label"], "Platform watch: merged by the user's decision", "0e8a16")
            url = gh("issue", "create", "--repo", repo, "--title", cfg["issue"], "--label", cfg["label"],
                     "--body", "Every change of the provider's runner images, logged by the platform "
                               "watch (one comment per change).")
            number = url.rstrip("/").rsplit("/", 1)[-1]
        else:
            number = str(issue["number"])
        gh("issue", "comment", number, "--repo", repo, "--body", body)
        log(f"{len(changes)} change(s) logged on {where if issue else 'issue #' + number}")
    except (RuntimeError, subprocess.CalledProcessError, OSError, ValueError, KeyError, zipfile.BadZipFile) as e:
        detail = e.stderr.strip() if isinstance(e, subprocess.CalledProcessError) and e.stderr else str(e)
        print(f"::warning::provider images: not checked today: {detail}", file=sys.stderr)
        log(f"FAILED to read or log the images (retried tomorrow): {detail}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
