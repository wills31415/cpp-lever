"""The rule of the automatic merge (merge commit): a pull request is merged as soon as its head is
green and up to date, unless it is a draft, merged by hand (the release one, those of the platform
watch), or opened by an author without write access.

Only a person with write access (admin, maintain or write) gets the automatic merge, never a bot:
the circuit's own pull requests are merged by hand anyway, so a pull request opened with a leaked
writer key is never merged automatically. The reconciliation (reconcile.py, in each pass of
`Converge`) applies it and merges as the circuit's writer; the detector (anomalies.py, `blocked`)
applies it to find a pull request left unmerged.
"""

from common import has_write, is_bot, labels


def author_may_merge(author: dict, permission: dict | None) -> tuple[bool, str]:
    """Whether the author's pull requests may merge automatically, and why. `permission` is the
    answer of the collaborator permission endpoint (None when not asked: a bot, or no answer)."""
    login = author.get("login") or "unknown"
    if is_bot(author):
        return False, f"opened by the bot `{login}`, merged by hand"
    if has_write(permission):
        return True, f"`{login}` has write access"
    return False, (f"`{login}` has no write access ({(permission or {}).get('role_name') or 'unknown'}), "
                   "not merged automatically")


def decide(pr: dict, by_hand: set[str], permission: dict | None) -> tuple[bool, str]:
    """Whether `pr` (fields isDraft, labels, author and, optionally, state) merges automatically once
    green, and why. A pure function of the pull request and its author's permission."""
    if pr.get("state", "OPEN") != "OPEN" or pr["isDraft"]:
        return False, f"{'draft' if pr['isDraft'] else pr['state'].lower()}, not merged automatically"
    if held := sorted(labels(pr) & by_hand):
        return False, f"labelled `{held[0]}`, merged by hand"
    return author_may_merge(pr["author"], permission)


def from_rest(pr: dict) -> dict:
    """The fields `decide` reads, from a pull request of the REST API."""
    user = pr.get("user") or {}
    return {"isDraft": bool(pr.get("draft")), "labels": pr.get("labels") or [], "state": "OPEN",
            "author": {"login": user.get("login") or "", "is_bot": user.get("type") == "Bot"}}


def needs_permission(pr: dict, by_hand: set[str]) -> bool:
    """Whether the decision depends on the author's permission (every other reason is known)."""
    return decide(pr, by_hand, {"role_name": "write"})[0]

