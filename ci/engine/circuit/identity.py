"""The identity of the circuit's writer (an app installed on the repository, common.py).

    identity.py env   --slug SLUG   the app's bot as the author and committer of the commits the
                                    circuit builds: GIT_AUTHOR_NAME, GIT_AUTHOR_EMAIL,
                                    GIT_COMMITTER_NAME, GIT_COMMITTER_EMAIL appended to
                                    $GITHUB_ENV (printed otherwise)
    identity.py check --slug SLUG   with the writer's token: the installation reaches this
                                    repository only; prints the app's slug and bot identity;
                                    exits 1 otherwise. Writes nothing.

The bot of an app `<slug>` is the user `<slug>[bot]`; its commits are attributed through the
address `<id>+<slug>[bot]@users.noreply.github.com`, where <id> is that user's id.
"""

import argparse
import json
import os
from urllib.parse import quote

from common import Log, gh_api, gh_write, repository


def bot_login(slug: str) -> str:
    return f"{slug}[bot]"


def bot_identity(slug: str, user_id: int) -> tuple[str, str]:
    """(name, email) of the commits of the app `slug` whose bot user has id `user_id`."""
    return bot_login(slug), f"{user_id}+{bot_login(slug)}@users.noreply.github.com"


def git_env(name: str, email: str) -> dict[str, str]:
    return {"GIT_AUTHOR_NAME": name, "GIT_AUTHOR_EMAIL": email,
            "GIT_COMMITTER_NAME": name, "GIT_COMMITTER_EMAIL": email}


def scope_errors(repositories: list[str], repo: str) -> list[str]:
    """What is wrong with an installation that reaches `repositories` (owner/name) for `repo`."""
    errors = []
    if repo not in repositories:
        errors.append(f"the installation does not reach `{repo}`")
    if others := sorted(set(repositories) - {repo}):
        errors.append(f"the installation reaches other repositories: {', '.join(others)}")
    return errors


def lookup(slug: str) -> tuple[str, str]:
    user = gh_api(f"users/{quote(bot_login(slug))}")
    return bot_identity(slug, user["id"])


def env(slug: str, log: Log) -> None:
    name, email = lookup(slug)
    values = git_env(name, email)
    target = os.environ.get("GITHUB_ENV")
    if target:
        with open(target, "a") as f:
            f.writelines(f"{k}={v}\n" for k, v in values.items())
    else:
        print("\n".join(f"{k}={v}" for k, v in values.items()))
    log(f"commits by `{name}` <{email}>")


def check(slug: str, log: Log) -> int:
    repo = repository()
    # A read, but only the installation's own token may make it: as the writer.
    pages = json.loads(gh_write("api", "--paginate", "--slurp", "installation/repositories"))
    names = [r["full_name"] for page in pages for r in page["repositories"]]
    name, email = lookup(slug)
    log(f"app `{slug}`, bot `{name}` <{email}>")
    log(f"installation reaches: {', '.join(names) or 'nothing'}")
    errors = scope_errors(names, repo)
    for e in errors:
        log(f"ERROR: {e}")
    return 1 if errors else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["env", "check"])
    ap.add_argument("--slug", required=True, help="the app's slug")
    args = ap.parse_args()
    log = Log("Circuit identity")
    if args.command == "env":
        env(args.slug, log)
        return 0
    return check(args.slug, log)


if __name__ == "__main__":
    raise SystemExit(main())
