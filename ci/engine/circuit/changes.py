"""Write the paths a run must consider, one per line, or the single line `ALL`.

pull_request:      diff between merge-base(origin/<base>, HEAD) and HEAD.
workflow_dispatch: the same against the base of the open pull request of the branch; no PR -> ALL.
anything else:     ALL.

Usage: changes.py --output FILE   (reads the GitHub Actions environment)
"""

import argparse
import os
from pathlib import Path

from common import gh_json, git, repository


def ensure_history(base: str) -> None:
    """Fetch the base branch, and the full history if the clone is shallow."""
    if git("rev-parse", "--is-shallow-repository") == "true":
        git("fetch", "--no-tags", "--unshallow", "origin")
    git("fetch", "--no-tags", "origin", f"+refs/heads/{base}:refs/remotes/origin/{base}")


def diff_against(base: str) -> list[str] | None:
    ensure_history(base)
    mb = git("merge-base", f"origin/{base}", "HEAD", check=False)
    if not mb:
        return None
    # --no-renames: a rename lists both the removed and the added path.
    out = git("-c", "core.quotePath=false", "diff", "--name-only", "--no-renames", mb, "HEAD")
    print(f"diff {mb[:12]}..HEAD against origin/{base}")
    return out.splitlines() if out else []


def changed_paths() -> list[str] | None:
    """The changed paths, or None for ALL (the reason is printed)."""
    event = os.environ.get("GITHUB_EVENT_NAME", "")
    if event in ("pull_request", "pull_request_target"):
        base = os.environ["GITHUB_BASE_REF"]
        print(f"{event}: base {base}")
    elif event == "workflow_dispatch":
        branch = os.environ["GITHUB_REF_NAME"]
        prs = gh_json("pr", "list", "--repo", repository(), "--head", branch, "--state", "open",
                      "--json", "number,baseRefName")
        if not prs:
            print(f"workflow_dispatch on {branch}: no open pull request -> ALL")
            return None
        base = prs[0]["baseRefName"]
        print(f"workflow_dispatch on {branch}: pull request #{prs[0]['number']}, base {base}")
    else:
        print(f"event {event or '(none)'}: no reference to diff against -> ALL")
        return None
    paths = diff_against(base)
    if paths is None:
        print(f"no merge base with origin/{base} -> ALL")
    return paths


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--output", required=True)
    args = ap.parse_args()
    paths = changed_paths()
    lines = ["ALL"] if paths is None else paths
    Path(args.output).write_text("".join(f"{p}\n" for p in lines))
    print("ALL" if paths is None else f"{len(paths)} changed path(s)")
    for p in paths or []:
        print(f"  {p}")


if __name__ == "__main__":
    main()
