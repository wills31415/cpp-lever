"""Shared I/O helpers of the circuit: configuration, git, gh, step summary."""

import json
import os
import subprocess
from dataclasses import dataclass
from pathlib import Path
from urllib.parse import quote

import yaml


@dataclass(frozen=True)
class Kind:
    name: str
    title: str
    bump: str
    fragment_optional: bool


@dataclass(frozen=True)
class Config:
    base: str
    kinds: tuple[Kind, ...]
    fragments: str
    changelog: str
    version_file: str
    release_branch: str
    release_label: str
    ci_workflow: str
    watch_branch: str
    watch_label: str
    watch_kind: str
    version_templates: tuple[tuple[str, str], ...] = ()   # (path, template): files written from the version

    def kind(self, name: str) -> Kind:
        return next(k for k in self.kinds if k.name == name)

    @property
    def kind_names(self) -> list[str]:
        return [k.name for k in self.kinds]

    @property
    def by_hand(self) -> set[str]:
        """Labels of the pull requests merged by the user only: never auto-merged."""
        return {self.release_label, self.watch_label}


def root() -> Path:
    return Path(git("rev-parse", "--show-toplevel"))


def load_config(path: str) -> Config:
    p = Path(path)
    data = yaml.safe_load((p if p.is_absolute() else root() / p).read_text())
    kinds = tuple(
        Kind(name, v["title"], v["bump"], bool(v.get("fragment_optional", False)))
        for name, v in data["kinds"].items()
    )
    rel, watch = data["release"], data["watch"]
    return Config(data["base"], kinds, data["fragments"], data["changelog"], data["version_file"],
                  rel["branch"], rel["label"], data["ci_workflow"],
                  watch["branch"], watch["label"], watch["kind"],
                  tuple((data.get("version_templates") or {}).items()))


def run(*args: str, check: bool = True, input: str | None = None, env: dict | None = None) -> str:
    """Run a command and return its stripped stdout; raise with stderr on failure."""
    p = subprocess.run(args, capture_output=True, text=True, input=input, env=env)
    if check and p.returncode != 0:
        raise RuntimeError(f"{' '.join(args)} failed ({p.returncode}): {p.stderr.strip()}")
    return p.stdout.strip()


def git(*args: str, **kw) -> str:
    return run("git", *args, **kw)


def gh(*args: str, **kw) -> str:
    return run("gh", *args, **kw)


# The circuit's writer: the token of an identity whose pushes, pull requests and dispatches start
# workflows like anyone's (the workflow token's writes start none, or runs held for approval). The
# workflows that write set it; everything else (reads, comments, labels) uses the default GH_TOKEN.
WRITER_TOKEN = "CIRCUIT_WRITER_TOKEN"


def writer_token() -> str | None:
    """The writer's token; None outside Actions (local runs write with the user's credentials).
    In Actions, a missing token is an error: a write made silently with the workflow token would
    leave the pull request without the runs it needs."""
    token = os.environ.get(WRITER_TOKEN)
    if not token and os.environ.get("GITHUB_ACTIONS"):
        raise RuntimeError(f"{WRITER_TOKEN} is not set: this write must be made as the circuit's writer")
    return token or None


def gh_write(*args: str, **kw) -> str:
    """gh as the circuit's writer (a write that must start workflows)."""
    token = writer_token()
    return gh(*args, env={**os.environ, "GH_TOKEN": token} if token else None, **kw)


# Options of a git command that authenticates as the writer over HTTPS: the token is read from the
# environment by a credential helper, never on the command line nor stored in the configuration.
WRITER_GIT = ("-c", "credential.helper=",
              "-c", f'credential.helper=!f() {{ echo username=x-access-token; echo "password=${WRITER_TOKEN}"; }}; f')


def git_push(*args: str) -> str:
    """git push as the circuit's writer."""
    return git(*(WRITER_GIT if writer_token() else ()), "push", *args)


def gh_json(*args: str):
    out = gh(*args)
    return json.loads(out) if out else None


def gh_api(path: str, *args: str, paginate: bool = False):
    """REST call through gh; with `paginate`, the pages of a list are concatenated."""
    if paginate:
        return [item for page in gh_json("api", "--paginate", "--slurp", path, *args) for item in page]
    return gh_json("api", path, *args)


def repository() -> str:
    """owner/name, from the Actions environment or from gh."""
    return os.environ.get("GITHUB_REPOSITORY") or gh("repo", "view", "--json", "nameWithOwner", "-q", ".nameWithOwner")


def open_prs(repo: str, base: str) -> list[dict]:
    fields = ("number,title,author,headRefName,headRefOid,isDraft,labels,mergeable,"
              "isCrossRepository,createdAt")
    return gh_json("pr", "list", "--repo", repo, "--base", base, "--state", "open", "--limit", "100", "--json", fields)


def labels(pr: dict) -> set[str]:
    return {label["name"] for label in pr["labels"]}


# Roles of the repository that may write (the `role_name`, or the legacy `permission`, of
# GET repos/{repo}/collaborators/{login}/permission).
WRITERS = frozenset({"admin", "maintain", "write"})


def is_bot(author: dict) -> bool:
    login = author.get("login") or ""
    return bool(author.get("is_bot")) or author.get("type") == "Bot" \
        or login.startswith("app/") or login.endswith("[bot]")


def has_write(permission: dict | None) -> bool:
    """Whether an answer of the collaborator permission endpoint grants write access."""
    return bool({(permission or {}).get("role_name"), (permission or {}).get("permission")} & WRITERS)


def author_permission(repo: str, author: dict) -> dict | None:
    """The author's permission on the repository; None for a bot (never asked) or no answer."""
    if is_bot(author):
        return None
    try:
        return gh_api(f"repos/{repo}/collaborators/{quote(author['login'])}/permission")
    except RuntimeError as e:
        print(f"permission of `{author['login']}` not readable: {e}")
        return None


def ensure_label(repo: str, label: str, description: str, color: str = "5319e7") -> None:
    if label not in gh("label", "list", "--repo", repo, "--limit", "200", "--json", "name", "-q", ".[].name").split("\n"):
        gh("label", "create", label, "--repo", repo, "--color", color, "--description", description)


class Log:
    """Prints each line and mirrors it in the Actions step summary when there is one."""

    def __init__(self, title: str):
        self.summary = os.environ.get("GITHUB_STEP_SUMMARY")
        self._write(f"### {title}\n")

    def _write(self, text: str) -> None:
        if self.summary:
            with open(self.summary, "a") as f:
                f.write(text + "\n")

    def __call__(self, msg: str) -> None:
        print(msg, flush=True)
        self._write(f"- {msg}")
