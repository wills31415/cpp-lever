#!/usr/bin/env python3
"""Provider announcements confronted with what the repository depends on (charter §7.4).

The dependencies are inventoried automatically, never listed by hand:
- the runner labels of the platform facts (`runners[].label` in ci/platform.yml) and the names the
  provider gives their images in its announcements (`runners[].names`);
- the actions the workflows use (`uses: owner/name@…` in .github/workflows/*.yml and in the
  repository's own composite actions, .github/actions/*/action.yml);
- the tools the adapter takes from the provider images (`image_tools` in its adapter.yml).

The provider's open announcements (an issue label of a repository, both from the `announcements`
section of ci/platform.yml) are matched against these words; each announcement that names one of
them IN ITS TITLE is reported once (bodies follow a template that names every tool and the
migration targets: matching them only adds noise), as a comment of ONE issue (title and label from the same section), early
enough to act without urgency. Each comment carries the announcements already reported in a hidden
marker: the issue is the memory of the watch. An API failure is reported without failing.

Usage: announcements.py [--dry-run] [--root DIR] [--repo OWNER/NAME]
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from pathlib import Path

import yaml

ENGINE = Path(__file__).resolve().parent
sys.path.insert(0, str(ENGINE / "circuit"))

MARKER = re.compile(r"<!-- announcements-state: (\[.*?\]) -->")
USES = re.compile(r"^\s*-?\s*uses:\s*([\w.-]+/[\w.-]+)@", re.MULTILINE)


def dependencies(root: Path) -> list[str]:
    """Every word naming something the repository takes from the provider, sorted."""
    platform = yaml.safe_load((root / "ci/platform.yml").read_text(encoding="utf-8")) or {}
    words = {r["label"] for r in platform.get("runners", []) if r.get("label")}
    words |= {name for r in platform.get("runners", []) for name in r.get("names", [])}
    for workflow in sorted([*(root / ".github/workflows").glob("*.yml"), *(root / ".github/actions").glob("*/action.yml")]):
        words |= set(USES.findall(workflow.read_text(encoding="utf-8")))
    project = yaml.safe_load((root / "project.yml").read_text(encoding="utf-8")) or {}
    adapter_file = root / "ci/adapters" / str(project.get("adapter", "")) / "adapter.yml"
    if adapter_file.is_file():
        words |= set((yaml.safe_load(adapter_file.read_text(encoding="utf-8")) or {}).get("image_tools", []))
    return sorted(words)


def matches(text: str, words: list[str]) -> list[str]:
    """The words named in `text` (case-insensitive, whole words: `x-2025` does not match `x-2025-y`)."""
    found = []
    for word in words:
        if re.search(rf"(?<![\w.-]){re.escape(word)}(?![\w-])", text, re.IGNORECASE):
            found.append(word)
    return found


def report(announcements: list[dict], words: list[str], seen: list[int]) -> tuple[str | None, list[int]]:
    """The comment for the announcements not reported yet that name a dependency, and the new state."""
    rows = []
    for a in sorted(announcements, key=lambda a: a["number"]):
        if a["number"] in seen:
            continue
        named = matches(a.get("title", ""), words)
        if named:
            rows.append(f"| [{a['title']}]({a['html_url']}) | {', '.join(f'`{w}`' for w in named)} |")
            seen = seen + [a["number"]]
    if not rows:
        return None, seen
    lines = ["Provider announcements that name a dependency of this repository:", "",
             "| Announcement | Dependencies named |", "|---|---|", *rows, "",
             f"<!-- announcements-state: {json.dumps(sorted(seen))} -->"]
    return "\n".join(lines) + "\n", seen


def last_seen(comments: list[str]) -> list[int]:
    for body in reversed(comments):
        if m := MARKER.search(body or ""):
            return json.loads(m.group(1))
    return []


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--root", type=Path, default=ENGINE.parents[1])
    ap.add_argument("--repo", default=os.environ.get("GITHUB_REPOSITORY"))
    args = ap.parse_args(argv)
    from common import Log, ensure_label, gh, gh_api
    log = Log("Platform watch: announcements" + (" (dry run)" if args.dry_run else ""))
    section = (yaml.safe_load((args.root / "ci/platform.yml").read_text(encoding="utf-8")) or {}).get("announcements")
    if not isinstance(section, dict) or not all(section.get(k) for k in ("repository", "label", "issue", "issue_label")):
        log("ci/platform.yml: section 'announcements' needs 'repository', 'label', 'issue' and 'issue_label'")
        return 2
    repo = args.repo or gh("repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner").strip()
    words = dependencies(args.root)
    log(f"{len(words)} dependencies inventoried: {', '.join(words)}")
    try:
        announcements = gh_api(f"repos/{section['repository']}/issues?state=open&labels="
                               f"{section['label']}&per_page=100", paginate=True)
        issues = gh_api(f"repos/{repo}/issues?state=open&labels={section['issue_label']}&per_page=100", paginate=True)
        issue = next((i for i in issues if i.get("title") == section["issue"] and "pull_request" not in i), None)
        # The issue's own body opens its memory (the first report), then its comments.
        comments = ([issue.get("body") or ""] + [c.get("body", "") for c in gh_api(
            f"repos/{repo}/issues/{issue['number']}/comments?per_page=100", paginate=True)] if issue else [])
    except RuntimeError as error:
        print(f"::warning title=Platform watch::announcements unavailable: {error}")
        log(f"announcements unavailable, retried tomorrow: {error}")
        return 0
    body, _ = report([a for a in announcements if "pull_request" not in a], words, last_seen(comments))
    if body is None:
        log(f"{len(announcements)} open announcements, none new that names a dependency")
        return 0
    if args.dry_run:
        print(body)
        return 0
    if issue is None:
        ensure_label(repo, section["issue_label"], "Platform watch: merged or acted on by the user's decision", "0e8a16")
        gh("issue", "create", "--repo", repo, "--title", section["issue"], "--label", section["issue_label"], "--body", body)
        log(f"issue created: {section['issue']}")
    else:
        gh("issue", "comment", str(issue["number"]), "--repo", repo, "--body", body)
        log(f"reported in issue #{issue['number']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
