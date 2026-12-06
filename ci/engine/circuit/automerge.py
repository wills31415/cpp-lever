"""Enable auto-merge (merge commit) on a pull request, unless it is a draft, merged by hand (the
release one, those of the platform watch), or opened by an author without write access.

Only a person with write access (admin, maintain or write) gets auto-merge, never a bot: the
circuit's own pull requests are merged by hand anyway, so a pull request opened with a leaked
writer key is never merged automatically.

Usage: automerge.py --pr N [--config ci/circuit.yml]
"""

import argparse

from common import Log, author_permission, gh, gh_json, has_write, is_bot, labels, load_config, repository


def author_may_merge(author: dict, permission: dict | None) -> tuple[bool, str]:
    """Whether the author's pull requests may merge automatically, and why. `permission` is the
    answer of the collaborator permission endpoint (None when not asked: a bot, or no answer)."""
    login = author.get("login") or "unknown"
    if is_bot(author):
        return False, f"opened by the bot `{login}`, merged by hand"
    if has_write(permission):
        return True, f"`{login}` has write access"
    return False, (f"`{login}` has no write access ({(permission or {}).get('role_name') or 'unknown'}), "
                   "auto-merge not enabled")


def decide(pr: dict, by_hand: set[str], permission: dict | None) -> tuple[bool, str]:
    """Whether to enable auto-merge on `pr` (fields isDraft, labels, autoMergeRequest, author and,
    optionally, state), and why. A pure function of the pull request and its author's permission."""
    if pr.get("state", "OPEN") != "OPEN" or pr["isDraft"]:
        return False, f"{'draft' if pr['isDraft'] else pr['state'].lower()}, auto-merge not enabled"
    if held := sorted(labels(pr) & by_hand):
        return False, f"labelled `{held[0]}`, merged by hand"
    if pr["autoMergeRequest"]:
        return False, "auto-merge already enabled"
    return author_may_merge(pr["author"], permission)


def needs_permission(pr: dict, by_hand: set[str]) -> bool:
    """Whether the decision depends on the author's permission (every other reason is known)."""
    return decide(pr, by_hand, {"role_name": "write"})[0]


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pr", type=int, required=True)
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    cfg, repo, log = load_config(args.config), repository(), Log("Auto-merge")
    pr = gh_json("pr", "view", str(args.pr), "--repo", repo,
                 "--json", "isDraft,labels,autoMergeRequest,state,author")
    permission = author_permission(repo, pr["author"]) if needs_permission(pr, cfg.by_hand) else None
    allowed, reason = decide(pr, cfg.by_hand, permission)
    if not allowed:
        log(f"#{args.pr}: {reason}")
        return
    gh("pr", "merge", str(args.pr), "--repo", repo, "--auto", "--merge")
    log(f"#{args.pr}: {reason}; auto-merge enabled (merge commit once the required checks pass)")


if __name__ == "__main__":
    main()
