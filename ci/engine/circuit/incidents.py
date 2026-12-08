"""The anomaly issues: the living record of each defect of the CI itself, archived at each release.

One issue per anomaly (label `anomalies.label` of ci/circuit.yml), with three sections: `## Symptom`
(the facts, prefilled by the detector), `## Cause` and `## Action` (to fill). A hidden marker
`<!-- ci-anomaly: run ID, KIND, SUBJECT -->` records each occurrence: in the issue's body for the
first one, in a comment for each later one (a new occurrence of an open issue's kind and subject,
the job or the pull request, is a comment, not a new issue). An occurrence whose marker exists is
never reported again.

Only the issues opened by the circuit (`anomalies.bots`, the workflow token's bot) or by a person
with write access count: the repository is public, and an issue template applies the label for
anyone. Another's issue is commented once and ignored by the gate and the archive.

    incidents.py issue --issue N --action ACTION   an event of an issue (opened, labeled, closed):
        an anomaly issue opened by an outsider is commented once; one closed with an empty Cause or
        Action is reopened with a comment saying what is missing; once the last counted issue is
        closed, it writes `converge=true` to the step's outputs: the pass of `Converge` that follows
        in the same run re-runs the failed jobs of the release pull request's latest run (its
        `Summary` alone), as the circuit's writer.
    incidents.py gate [--pr N]   in the `Summary` job: the release pull request, and it only, fails
        while a counted anomaly issue is open, listing them.

The archive (`anomalies.archive`) is assembled by release.py: one entry per counted issue closed
and not yet archived, in the release pull request.
"""

from __future__ import annotations

import argparse
import os
import re
from dataclasses import dataclass, field
from pathlib import Path

import yaml

from common import Log, author_permission, ensure_label, gh, gh_json, has_write, is_bot, labels, repository, root
from pr_checks import find_pr

# Name of the step of the `Summary` job that runs the gate: a failure there depends on the issues,
# not on the commit, and is lifted by re-running the failed jobs.
GATE_STEP = "Release gate"

SECTIONS = ("Symptom", "Cause", "Action")
REQUIRED = ("Cause", "Action")
TITLE_PREFIX = "CI anomaly: "

# Author of the records written during one pass of the detector (before the provider lists them).
SELF = "<this pass>"

MARKER = re.compile(r"<!-- ci-anomaly: run (\d+), ([a-z]+), (.*?) -->")
OUTSIDER = "<!-- ci-anomaly: not counted -->"
COMMENT = re.compile(r"<!--.*?-->", re.DOTALL)
HEADING = re.compile(r"^##\s+(.+?)\s*#*\s*$")


@dataclass(frozen=True)
class Settings:
    label: str
    archive: str
    bots: frozenset[str]
    release_label: str
    base: str


def load(path: str) -> Settings:
    p = Path(path)
    data = yaml.safe_load((p if p.is_absolute() else root() / p).read_text())
    a = data["anomalies"]
    return Settings(a["label"], a["archive"], frozenset(a.get("bots") or ()),
                    data["release"]["label"], data["base"])


# --- Occurrences and their markers -----------------------------------------------------------------

@dataclass(frozen=True)
class Occurrence:
    """One anomaly to record: a run, a kind and its subject (the job, or the pull request)."""
    run: int
    kind: str
    subject: str
    title: str
    facts: tuple[tuple[str, str], ...]   # (name, Markdown value), in order

    @property
    def key(self) -> tuple[int, str, str]:
        return self.run, self.kind, self.subject


def clean(subject: str) -> str:
    """A subject that cannot end the marker's comment early."""
    return re.sub(r"-{2,}", "-", subject).replace(">", "").strip() or "-"


def marker(run: int, kind: str, subject: str) -> str:
    return f"<!-- ci-anomaly: run {run}, {kind}, {clean(subject)} -->"


def markers(text: str) -> list[tuple[int, str, str]]:
    return [(int(r), k, s) for r, k, s in MARKER.findall(text or "")]


def fact_lines(facts) -> str:
    return "\n".join(f"- **{name}**: {value}" for name, value in facts)


def issue_body(o: Occurrence) -> str:
    return (f"{marker(*o.key)}\n"
            "Found by the CI anomaly detector. Fill **Cause** and **Action**, then close the issue: "
            "closing means explained (an empty section reopens it). A later occurrence of the same "
            "kind and subject is added as a comment while the issue is open.\n\n"
            f"## Symptom\n\n{fact_lines(o.facts)}\n\n"
            "## Cause\n\n<!-- Why it happened: the defect of the CI or of the circuit. -->\n\n"
            "## Action\n\n<!-- What was changed (pull request, setting) and how it is confirmed. -->\n")


def occurrence_comment(o: Occurrence) -> str:
    return f"{marker(*o.key)}\nAnother occurrence:\n\n{fact_lines(o.facts)}\n"


# --- Issues as records ----------------------------------------------------------------------------

@dataclass
class Record:
    """An anomaly issue, as read from the provider."""
    number: int
    title: str
    state: str                     # "open" or "closed"
    author: str
    body: str
    url: str = ""
    created: str = ""              # ISO instants
    closed: str = ""
    closer: str = ""               # Markdown reference of what closed it, if any
    comments: list[tuple[str, str]] = field(default_factory=list)   # (author, body)

    def keys(self, trusted) -> set[tuple[int, str, str]]:
        """The occurrences this issue records, from what trusted authors wrote."""
        texts = ([self.body] if trusted(self.author) else []) + [b for a, b in self.comments if trusted(a)]
        return {k for t in texts for k in markers(t)}

    def subject(self) -> tuple[str, str] | None:
        """(kind, subject) of the issue: those of the first marker of its body."""
        found = markers(self.body)
        return (found[0][1], clean(found[0][2])) if found else None


def decide(o: Occurrence, records: list[Record], trusted, archived: set[int] = frozenset()) -> tuple[str, int | None]:
    """What to do with an occurrence: ("reported", n) when an issue or comment already records it
    (or the archive cites its run), ("comment", n) when a counted issue of the same kind and
    subject is open, ("issue", None) otherwise."""
    if o.run in archived:
        return "reported", None
    key = (o.run, o.kind, clean(o.subject))
    for r in records:
        if key in {(run, kind, clean(s)) for run, kind, s in r.keys(trusted)}:
            return "reported", r.number
    same = [r for r in records if r.state == "open" and trusted(r.author) and r.subject() == key[1:]]
    if same:
        return "comment", min(r.number for r in same)
    return "issue", None


def sections(body: str) -> dict[str, str]:
    """Level-two sections of a body (HTML comments removed), by heading."""
    out, current = {}, None
    for line in COMMENT.sub("", body or "").splitlines():
        m = HEADING.match(line)
        if m:
            current = m.group(1).strip()
            out[current] = ""
        elif current is not None:
            out[current] += line + "\n"
    return {k: v.strip() for k, v in out.items()}


def missing(body: str) -> list[str]:
    """The required sections that are absent or empty."""
    found = {k.lower(): v for k, v in sections(body).items()}
    return [name for name in REQUIRED if not found.get(name.lower())]


def missing_comment(label: str, gaps: list[str]) -> str:
    names = " and ".join(f"**{g}**" for g in gaps)
    return (f"Reopened: closing a `{label}` issue means it is explained, and its {names} "
            f"section{'s are' if len(gaps) > 1 else ' is'} empty. Fill "
            f"{'them' if len(gaps) > 1 else 'it'}, then close the issue again.")


def outsider_comment(label: str) -> str:
    return (f"{OUTSIDER}\nThis issue carries the `{label}` label but was opened by an account without "
            "write access to the repository: it does not count for the release gate, nor for the "
            "archive of CI incidents. A maintainer who confirms it opens it again as their own.")


# --- Trust ------------------------------------------------------------------------------------------

def trusted_author(login: str, bots: frozenset[str], permission: dict | None) -> bool:
    """An author whose anomaly issues count: one of the circuit's bots, or a person with write
    access (never another bot)."""
    if login in bots:
        return True
    return not is_bot({"login": login}) and has_write(permission)


class Trust:
    """trusted_author with the permissions read once per login. An unreadable permission is None
    (unknown): the gate counts such an issue, the detector does not rely on its markers."""

    def __init__(self, repo: str, bots: frozenset[str], read=None):
        self.repo, self.bots, self.cache = repo, bots, {}
        self.read = read or (lambda login: author_permission(repo, {"login": login}))

    def known(self, login: str) -> bool | None:
        if login not in self.cache:
            if login in self.bots or is_bot({"login": login}):
                self.cache[login] = login in self.bots
            else:
                p = self.read(login)
                self.cache[login] = None if p is None else trusted_author(login, self.bots, p)
        return self.cache[login]

    def __call__(self, login: str) -> bool:
        return bool(self.known(login))


# --- The release gate -----------------------------------------------------------------------------

def gate(pr_labels: set[str], release_label: str, records: list[Record], trust) -> tuple[list[Record], list[Record]]:
    """(counted, ignored) open anomaly issues for a pull request: none unless it is the release
    pull request. `trust(login)` is True, False or None (unknown, counted)."""
    if release_label not in pr_labels:
        return [], []
    open_ = [r for r in records if r.state == "open"]
    return [r for r in open_ if trust(r.author) is not False], [r for r in open_ if trust(r.author) is False]


# --- The archive ------------------------------------------------------------------------------------

def field_lines(name: str, text: str) -> str:
    """A bullet of an archive entry; a multi-line or list value is indented under it."""
    lines = text.strip().splitlines() or ["(none)"]
    if re.match(r"^\s*([-*+]|\d+\.)\s", lines[0]):
        return f"- **{name}**:\n" + "\n".join(f"  {line}" if line.strip() else "" for line in lines)
    return f"- **{name}**: {lines[0]}" + "".join(f"\n  {line}" if line.strip() else "\n" for line in lines[1:])


def run_url(issue_url: str, run: int) -> str:
    return f"{issue_url.split('/issues/')[0]}/actions/runs/{run}"


def archive_entry(r: Record, trusted) -> str:
    s = {k.lower(): v for k, v in sections(r.body).items()}
    title = r.title[len(TITLE_PREFIX):] if r.title.startswith(TITLE_PREFIX) else r.title
    first = {k[0] for k in markers(r.body)}
    later = sorted({k[0] for a, b in r.comments if trusted(a) for k in markers(b)} - first)
    lines = [f"## {r.created[:10]} — {title}", "", f"- **Issue**: [#{r.number}]({r.url})",
             field_lines("Symptom", s.get("symptom", ""))]
    if later:
        lines.append("- **Later occurrences**: " + ", ".join(f"run [{n}]({run_url(r.url, n)})" for n in later))
    lines += [field_lines("Cause", s.get("cause", "")), field_lines("Action", s.get("action", "")),
              f"- **Status**: closed ({r.closed[:10]}, {r.closer or f'[#{r.number}]({r.url})'})."]
    return "\n".join(lines) + "\n"


def archived_in(text: str, r: Record) -> bool:
    return re.search(re.escape(r.url) + r"(?!\d)", text) is not None


def assemble(text: str, records: list[Record], trusted) -> tuple[str, list[Record], list[Record]]:
    """(new archive, archived issues, incomplete issues): every counted issue closed and not yet in
    the archive is appended (by closing instant), unless its Cause or Action is empty (those are to
    be reopened, never archived)."""
    todo = sorted((r for r in records if r.state == "closed" and trusted(r.author) and not archived_in(text, r)),
                  key=lambda r: (r.closed, r.number))
    done = [r for r in todo if not missing(r.body)]
    incomplete = [r for r in todo if missing(r.body)]
    out = text.rstrip("\n") + "\n"
    for r in done:
        out += "\n" + archive_entry(r, trusted)
    return out, done, incomplete


# --- Provider I/O -------------------------------------------------------------------------------------

QUERY = """
query($owner: String!, $name: String!, $label: String!, $after: String) {
  repository(owner: $owner, name: $name) {
    issues(labels: [$label], first: 50, after: $after, orderBy: {field: CREATED_AT, direction: ASC}) {
      pageInfo { hasNextPage endCursor }
      nodes {
        number title url body state createdAt closedAt
        author { __typename login }
        comments(first: 100) { nodes { body author { __typename login } } }
        timelineItems(itemTypes: [CLOSED_EVENT], last: 1) {
          nodes { ... on ClosedEvent { closer { __typename
            ... on PullRequest { number url }
            ... on Commit { oid url } } } }
        }
      }
    }
  }
}
"""


def login(author: dict | None) -> str:
    """The REST login of a GraphQL author (a bot's has the `[bot]` suffix there)."""
    if not author:
        return "ghost"
    return author["login"] + ("[bot]" if author.get("__typename") == "Bot" else "")


def closer(node: dict) -> str:
    items = (node.get("timelineItems") or {}).get("nodes") or []
    c = (items[-1].get("closer") if items else None) or {}
    if c.get("__typename") == "PullRequest":
        return f"[#{c['number']}]({c['url']})"
    if c.get("__typename") == "Commit":
        return f"[{c['oid'][:12]}]({c['url']})"
    return ""


def records(repo: str, label: str) -> list[Record]:
    """Every issue with the label, open or closed, with its comments and what closed it."""
    owner, name = repo.split("/")
    out, after = [], None
    while True:
        args = ["-f", f"query={QUERY}", "-f", f"owner={owner}", "-f", f"name={name}",
                "-f", f"label={label}"] + (["-f", f"after={after}"] if after else [])
        page = gh_json("api", "graphql", *args)["data"]["repository"]["issues"]
        for n in page["nodes"]:
            out.append(Record(n["number"], n["title"], n["state"].lower(), login(n["author"]), n["body"] or "",
                              n["url"], n["createdAt"] or "", n["closedAt"] or "", closer(n),
                              [(login(c["author"]), c["body"] or "") for c in n["comments"]["nodes"]]))
        if not page["pageInfo"]["hasNextPage"]:
            return out
        after = page["pageInfo"]["endCursor"]


def file(repo: str, s: Settings, found: list[Occurrence], log, dry: bool, archived: set[int] = frozenset()) -> None:
    """Record each occurrence: a new issue, a comment on the open issue of its kind and subject, or
    nothing when already recorded. Issues and comments are written with the workflow token."""
    if not found:
        return
    recs, known = records(repo, s.label), Trust(repo, s.bots)
    trust = lambda author: author == SELF or known(author)   # noqa: E731 (what this pass wrote)
    if not dry:
        ensure_label(repo, s.label, "Anomaly of the CI itself: Symptom, Cause, Action; closed once explained",
                     "b60205")
    for o in found:
        action, n = decide(o, recs, trust, archived)
        what = f"run {o.run} [{o.kind}] {o.subject}"
        if action == "reported":
            log(f"{what}: already recorded" + (f" (#{n})" if n else " (archive)"))
        elif action == "comment":
            log(f"{what}: {'would comment' if dry else 'comment'} on #{n}")
            if not dry:
                gh("issue", "comment", str(n), "--repo", repo, "--body", occurrence_comment(o))
            next(r for r in recs if r.number == n).comments.append((SELF, marker(*o.key)))
        else:
            log(f"{what}: {'would open' if dry else 'open'} an issue: {o.title}")
            number = 0
            if not dry:
                url = gh("issue", "create", "--repo", repo, "--title", o.title, "--body", issue_body(o),
                         "--label", s.label)
                log(f"opened {url}")
                number = int(url.rstrip("/").rsplit("/", 1)[-1])
            recs.append(Record(number, o.title, "open", SELF, issue_body(o)))


def reopen(repo: str, s: Settings, r: Record, log, dry: bool) -> None:
    gaps = missing(r.body)
    log(f"#{r.number}: closed with {' and '.join(gaps)} empty: {'would reopen' if dry else 'reopened'}")
    if not dry:
        gh("issue", "comment", str(r.number), "--repo", repo, "--body", missing_comment(s.label, gaps))
        gh("issue", "reopen", str(r.number), "--repo", repo)


# --- Commands ---------------------------------------------------------------------------------------

def on_issue(repo: str, s: Settings, number: int, action: str, log, dry: bool) -> bool:
    """Check an event of an issue; True when the last counted anomaly issue was just closed (the
    release pull request's gate may pass: a pass of `Converge` follows)."""
    issue = gh_json("api", f"repos/{repo}/issues/{number}")
    if s.label not in labels(issue):
        log(f"#{number}: not a `{s.label}` issue")
        return False
    trust = Trust(repo, s.bots)
    author = issue["user"]["login"]
    if trust.known(author) is False:
        comments = gh_json("api", "--paginate", "--slurp", f"repos/{repo}/issues/{number}/comments") or []
        if action != "closed" and not any(OUTSIDER in (c["body"] or "") for page in comments for c in page):
            log(f"#{number}: opened by `{author}`, without write access: {'would comment' if dry else 'commented'}")
            if not dry:
                gh("issue", "comment", str(number), "--repo", repo, "--body", outsider_comment(s.label))
        else:
            log(f"#{number}: opened by `{author}`, not counted")
        return False
    if action != "closed":
        log(f"#{number}: counted (`{author}`)")
        return False
    if issue["state"] != "closed":
        log(f"#{number}: open again")
        return False
    r = Record(number, issue["title"], "closed", author, issue["body"] or "")
    if missing(r.body):
        reopen(repo, s, r, log, dry)
        return False
    left, _ = gate({s.release_label}, s.release_label, records(repo, s.label), trust.known)
    if left:
        log(f"#{number}: explained; still open: {', '.join(f'#{x.number}' for x in left)}")
        return False
    log(f"#{number}: explained, no anomaly issue left open: a pass of `Converge` follows "
        "(it re-runs the release pull request's gate)")
    return True


def open_counted(repo: str, s: Settings, trust=None) -> list[Record]:
    """The open anomaly issues that hold the release (unknown authors included)."""
    trust = trust or Trust(repo, s.bots)
    return gate({s.release_label}, s.release_label, records(repo, s.label), trust.known)[0]


def run_gate(repo: str, s: Settings, number: int | None, log) -> int:
    if number is None:
        log("no pull request: nothing to check")
        return 0
    pr = gh_json("pr", "view", str(number), "--repo", repo, "--json", "labels")
    if s.release_label not in labels(pr):
        log(f"#{number}: not the release pull request, no gate")
        return 0
    trust = Trust(repo, s.bots)
    counted, ignored = gate(labels(pr), s.release_label, records(repo, s.label), trust.known)
    for r in ignored:
        log(f"#{r.number} ignored: opened by `{r.author}`, without write access")
    if not counted:
        log(f"#{number}: no `{s.label}` issue open, the release may proceed")
        return 0
    log(f"#{number}: {len(counted)} `{s.label}` issue(s) open; the release waits until each is explained and "
        f"closed (closing the last one re-runs this job):")
    for r in counted:
        unknown = " (author's permission unreadable: counted)" if trust.known(r.author) is None else ""
        log(f"OPEN: #{r.number} {r.title} {r.url}{unknown}")
        print(f"::error title=Release gate::#{r.number} {r.title} is open: explain it (Cause, Action) and close it")
    return 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["issue", "gate"])
    ap.add_argument("--issue", type=int)
    ap.add_argument("--action", default="closed")
    ap.add_argument("--pr", type=int)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    s, repo = load(args.config), repository()
    if args.command == "gate":
        return run_gate(repo, s, args.pr or find_pr(repo), Log("Release gate"))
    if args.issue is None:
        ap.error("issue needs --issue")
    lifted = on_issue(repo, s, args.issue, args.action, Log(f"Anomaly issue #{args.issue} ({args.action})"),
                      args.dry_run)
    if out := os.environ.get("GITHUB_OUTPUT"):
        with open(out, "a") as f:
            f.write(f"converge={'true' if lifted else 'false'}\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
