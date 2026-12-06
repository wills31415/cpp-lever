"""Check the circuit rules on a pull request; exit 1 listing every violation.

1. exactly one kind label (the release pull request, labelled with the release label, is exempt
   from rules 1 to 3);
2. the pull request adds a non-empty changelog fragment `<fragments>/<slug>.<kind>.md` whose kind
   matches the label (optional for the kinds marked `fragment_optional`);
3. one pull request at a time: no older open pull request targets the base, except those merged by
   hand (the release one, those of the platform watch, which may wait for the user's decision);
4. the branch is up to date with the base (the reconciliation workflow updates it).

Usage: pr_checks.py [--pr N] [--config ci/circuit.yml]
Without --pr, the pull request comes from the Actions event (pull_request) or from the branch
(workflow_dispatch); with neither, there is nothing to check.
"""

import argparse
import json
import os
from pathlib import PurePosixPath
from urllib.parse import quote

from common import Log, gh, gh_api, gh_json, labels, load_config, open_prs, repository
from fragments import parse_fragment_name


# Name of the CI step that runs these rules (the reconciliation re-runs a run that failed only there).
RULES_STEP = "Circuit rules"


def find_pr(repo: str) -> int | None:
    event_path = os.environ.get("GITHUB_EVENT_PATH")
    if event_path and os.path.exists(event_path):
        number = json.load(open(event_path)).get("pull_request", {}).get("number")
        if number:
            return number
    if os.environ.get("GITHUB_EVENT_NAME") == "workflow_dispatch":
        prs = gh_json("pr", "list", "--repo", repo, "--head", os.environ["GITHUB_REF_NAME"],
                      "--state", "open", "--json", "number")
        return prs[0]["number"] if prs else None
    return None


def check_fragments(cfg, repo: str, pr: dict, kind: str | None) -> list[str]:
    files = gh_api(f"repos/{repo}/pulls/{pr['number']}/files", paginate=True)
    found, errors = [], []
    for f in files:
        path = PurePosixPath(f["filename"])
        if str(path.parent) != cfg.fragments or f["status"] not in ("added", "renamed", "copied"):
            continue
        if path.name.lower() == "readme.md":
            continue
        parsed = parse_fragment_name(path.name, cfg.kind_names)
        if parsed is None:
            errors.append(f"fragment `{path}`: name must be `<slug>.<kind>.md` with kind in "
                          f"{cfg.kind_names} and slug matching [a-z0-9][a-z0-9-]*")
            continue
        found.append(path)
        if kind and parsed[1] != kind:
            errors.append(f"fragment `{path}`: kind `{parsed[1]}` does not match the label `{kind}`")
        text = gh("api", "-H", "Accept: application/vnd.github.raw+json",
                  f"repos/{repo}/contents/{quote(str(path))}?ref={pr['headRefOid']}")
        if not text.strip():
            errors.append(f"fragment `{path}` is empty")
    if not found and kind and not cfg.kind(kind).fragment_optional:
        errors.append(f"no changelog fragment added: add `{cfg.fragments}/<slug>.{kind}.md` "
                      f"describing the change")
    return errors


def check(cfg, repo: str, number: int) -> list[str]:
    pr = gh_json("pr", "view", str(number), "--repo", repo,
                 "--json", "number,labels,baseRefName,headRefOid,isDraft")
    errors = []
    is_release = cfg.release_label in labels(pr)
    if not is_release:
        kinds = sorted(labels(pr) & set(cfg.kind_names))
        if len(kinds) != 1:
            errors.append(f"exactly one kind label is required among {cfg.kind_names}; found {kinds or 'none'}")
        errors += check_fragments(cfg, repo, pr, kinds[0] if len(kinds) == 1 else None)
        older = [p["number"] for p in open_prs(repo, cfg.base)
                 if p["number"] < number and not labels(p) & cfg.by_hand]
        if older and cfg.watch_label not in labels(pr):
            errors.append(f"one pull request at a time: {', '.join(f'#{n}' for n in older)} "
                          f"already open towards `{cfg.base}`")
    cmp = gh_api(f"repos/{repo}/compare/{quote(pr['baseRefName'])}...{pr['headRefOid']}")
    if cmp["behind_by"]:
        errors.append(f"branch is {cmp['behind_by']} commit(s) behind `{pr['baseRefName']}`: the "
                      f"reconciliation workflow updates it (or merge `{pr['baseRefName']}` into it)")
    return errors


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pr", type=int)
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    cfg, repo = load_config(args.config), repository()
    number = args.pr or find_pr(repo)
    log = Log("Pull request rules")
    if number is None:
        log("no pull request: nothing to check")
        return
    errors = check(cfg, repo, number)
    if not errors:
        log(f"#{number}: all rules satisfied")
        return
    log(f"#{number}: {len(errors)} violation(s)")
    for e in errors:
        log(f"VIOLATION: {e}")
    raise SystemExit(1)


if __name__ == "__main__":
    main()
