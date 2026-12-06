#!/usr/bin/env python3
"""Platform watch (charter §7.4): a new stable version of a promised toolchain opens a pull request
that updates the Project file; merging it remains the user's decision.

For each toolchain of the Project file (those promised as `image` aside), the adapter's watch
module gives the latest stable version. When it is newer than the latest promised version, the
update moves that latest version only (the oldest is the user's choice): the Project file is edited
in place (comments and layout kept), the adapter pins what the new version needs in its tables,
and the reference inventory is regenerated.

Without --apply: a dry run printing what would change. With --apply: one pull request per update
on `<watch branch><toolchain>-<version>`, labelled with the watch label (never auto-merged) and the
watch kind, with its changelog fragment. Nothing is done when that pull request is open, or was
closed without merging (the user declined that version).

The adapter declares `watch: <file>` in its `adapter.yml`; the file defines
`latest(toolchain) -> str | None` and `pin(toolchain, version, root, promised) -> list[str]`.

Usage: watch.py [--apply] [--root DIR] [--config ci/circuit.yml]
"""

from __future__ import annotations

import argparse
import difflib
import importlib.util
import io
import shutil
import subprocess
import sys
import tarfile
import tempfile
from dataclasses import dataclass
from pathlib import Path

import yaml

ENGINE = Path(__file__).resolve().parent
sys.path[:0] = [str(ENGINE), str(ENGINE / "circuit")]

import inventory  # noqa: E402

PROJECT = "project.yml"
SNAPSHOT = (PROJECT, "ci")          # what an update reads and writes


class WatchError(Exception):
    """A configuration or edit error."""


@dataclass(frozen=True)
class Update:
    toolchain: str
    display: str
    current: str                    # latest promised version
    version: str                    # latest stable version

    @property
    def slug(self) -> str:
        return f"{self.toolchain}-{self.version}"


# --- Adapter -------------------------------------------------------------------------------------

def load_adapter(root: Path):
    """The watch module declared by the adapter of the Project file, or None if it has none."""
    project = yaml.safe_load((root / PROJECT).read_text(encoding="utf-8"))
    adapter_dir = root / "ci" / "adapters" / project["adapter"]
    declared = yaml.safe_load((adapter_dir / "adapter.yml").read_text(encoding="utf-8")).get("watch")
    if declared is None:
        return None
    path = adapter_dir / declared
    spec = importlib.util.spec_from_file_location(f"adapter_watch_{project['adapter']}", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    for fn in ("latest", "pin"):
        if not callable(getattr(module, fn, None)):
            raise WatchError(f"{path.relative_to(root)}: missing function '{fn}'")
    return module


# --- Plan ----------------------------------------------------------------------------------------

def version_key(version: str) -> tuple[int, ...] | None:
    try:
        return tuple(int(x) for x in str(version).split("."))
    except ValueError:
        return None


def tracked(project: dict) -> dict[str, list[list[str]]]:
    """Toolchain -> the version lists of its Project entries, `image` entries left out."""
    out: dict[str, list[list[str]]] = {}
    for platform in project["platforms"]:
        for t in platform["toolchains"]:
            versions = [str(v) for v in t["versions"]]
            if inventory.IMAGE not in versions:
                out.setdefault(t["name"], []).append(versions)
    return out


def plan(root: Path, adapter, log=print) -> tuple[list[Update], int]:
    """The updates to propose, in Project order, and the number of sources that failed (each is
    logged and skipped)."""
    model = inventory.load(root)
    updates, failed = [], 0
    for name, lists in tracked(model.project).items():
        lasts = [vs[-1] for vs in lists]
        if any(version_key(v) is None for v in lasts):
            log(f"{name}: versions {lasts} are not numeric, skipped")
            continue
        current = max(lasts, key=version_key)
        try:
            latest = adapter.latest(name)
        except Exception as e:  # noqa: BLE001 (any source failure: report and go on)
            log(f"{name}: FAILED to read the latest version: {e}")
            failed += 1
            continue
        display = model.tables["toolchain"][name]["display"]
        if latest is None or version_key(latest) is None:
            log(f"{display}: no installable stable version known (latest promised: {current})")
        elif version_key(latest) <= version_key(current):
            log(f"{display}: {current} is the latest stable version, nothing to update")
        else:
            log(f"{display}: {latest} available, latest promised {current}")
            updates.append(Update(name, display, current, str(latest)))
    return updates, failed


# --- Edits ---------------------------------------------------------------------------------------

def _scalar(node: yaml.ScalarNode, value: str) -> str:
    quote = node.style if node.style in ("'", '"') else ""
    return f"{quote}{value}{quote}"


def _get(node: yaml.MappingNode, key: str):
    return next((v for k, v in node.value if k.value == key), None)


def edit_project(text: str, toolchain: str, current: str, version: str) -> tuple[str, list[str]]:
    """Move the latest version of `toolchain` from `current` to `version`, text edited in place.

    Only the entries whose latest version is `current` move (an entry kept behind on purpose stays).
    An entry with a single version (both oldest and latest) gets `version` appended, so that its
    oldest is kept. Returns the new text and the names of the platforms changed."""
    root = yaml.compose(text)
    edits, platforms = [], []
    for platform in _get(root, "platforms").value:
        for t in _get(platform, "toolchains").value:
            if _get(t, "name").value != toolchain:
                continue
            seq = _get(t, "versions")
            items = seq.value
            if not items or items[-1].value != current or any(i.value == inventory.IMAGE for i in items):
                continue
            last = items[-1]
            new = _scalar(last, version)
            if len(items) > 1:
                edits.append((last.start_mark.index, last.end_mark.index, new))
            elif seq.flow_style:
                edits.append((last.end_mark.index, last.end_mark.index, f", {new}"))
            else:
                line_start = text.rfind("\n", 0, last.start_mark.index) + 1
                prefix = text[line_start:last.start_mark.index]
                if prefix.strip() != "-":
                    raise WatchError(f"{PROJECT}: cannot append to the versions of {toolchain} at line "
                                     f"{last.start_mark.line + 1}")
                edits.append((last.end_mark.index, last.end_mark.index, f"\n{prefix}{new}"))
            platforms.append(_get(platform, "name").value)
    for start, end, new in sorted(edits, reverse=True):
        text = text[:start] + new + text[end:]
    return text, platforms


def apply_update(root: Path, adapter, update: Update) -> list[str]:
    """Edit the files under `root` for one update; returns the changes, one line each."""
    path = root / PROJECT
    text, platforms = edit_project(path.read_text(encoding="utf-8"), update.toolchain,
                                   update.current, update.version)
    if not platforms:
        raise WatchError(f"{PROJECT}: no entry of {update.toolchain} with latest version {update.current}")
    path.write_text(text, encoding="utf-8")
    changes = [f"{PROJECT}: {update.display} latest version {update.current} -> {update.version} "
               f"on {', '.join(platforms)}"]
    promised = sorted({v for vs in tracked(yaml.safe_load(text)).get(update.toolchain, []) for v in vs},
                      key=version_key)
    changes += adapter.pin(update.toolchain, update.version, root, promised)
    reference = root / inventory.REFERENCE
    before = reference.read_text(encoding="utf-8").splitlines() if reference.is_file() else []
    inv = inventory.compute(inventory.load(root))
    after = inventory.reference_text(inv)
    reference.write_text(after, encoding="utf-8")
    jobs = lambda lines: {line for line in lines if line and not line.startswith("#")}  # noqa: E731
    added, removed = jobs(after.splitlines()) - jobs(before), jobs(before) - jobs(after.splitlines())
    changes.append(f"{inventory.REFERENCE}: regenerated ({inv.total} jobs; {len(added)} line(s) added, "
                   f"{len(removed)} removed)")
    return changes


# --- Snapshots -----------------------------------------------------------------------------------

def copy_tree(src: Path, dest: Path) -> None:
    """Copy what an update reads (the Project file and the CI directory) from a work tree."""
    for rel in SNAPSHOT:
        s = src / rel
        if s.is_dir():
            shutil.copytree(s, dest / rel, ignore=shutil.ignore_patterns("__pycache__"))
        else:
            shutil.copy2(s, dest / rel)


def read_files(root: Path) -> dict[str, str]:
    return {p.relative_to(root).as_posix(): p.read_text(encoding="utf-8")
            for p in sorted(root.rglob("*")) if p.is_file() and "__pycache__" not in p.parts}


def changed_files(before: dict[str, str], after: dict[str, str]) -> dict[str, str]:
    return {path: text for path, text in after.items() if before.get(path) != text}


def unified(before: dict[str, str], writes: dict[str, str]) -> str:
    return "".join("".join(difflib.unified_diff(before.get(p, "").splitlines(True), t.splitlines(True),
                                                f"a/{p}", f"b/{p}")) for p, t in writes.items())


# --- Pull requests -------------------------------------------------------------------------------

class Forge:
    """The repository host and the remote, through git and gh (the circuit helpers)."""

    def __init__(self, cfg):
        from common import git, repository
        self.cfg, self.repo = cfg, repository()
        git("fetch", "--no-tags", "origin", f"+refs/heads/{cfg.base}:refs/remotes/origin/{cfg.base}")
        self.base = git("rev-parse", f"origin/{cfg.base}")

    def prs(self, branch: str) -> list[dict]:
        """Pull requests of a branch, any state (OPEN, CLOSED, MERGED)."""
        from common import gh_json
        return gh_json("pr", "list", "--repo", self.repo, "--head", branch, "--base", self.cfg.base,
                       "--state", "all", "--json", "number,state,headRefName")

    def open_watch_prs(self) -> list[dict]:
        from common import open_prs
        return [p for p in open_prs(self.repo, self.cfg.base)
                if p["headRefName"].startswith(self.cfg.watch_branch)]

    def snapshot(self, dest: Path) -> None:
        """The files of an update, as on the tip of the base."""
        out = subprocess.run(["git", "archive", "--format=tar", self.base, *SNAPSHOT],
                             capture_output=True, check=True).stdout
        with tarfile.open(fileobj=io.BytesIO(out)) as tar:
            tar.extractall(dest, filter="data")

    def propose(self, branch: str, title: str, body: str, message: str, writes: dict[str, str]) -> str:
        # Pushed and opened as the circuit's writer: the pull request's tests start by themselves.
        from common import ensure_label, git_push, gh_write
        from release import build_commit
        commit = build_commit(self.base, message, writes, [])
        git_push("--force", "origin", f"{commit}:refs/heads/{branch}")
        ensure_label(self.repo, self.cfg.watch_label, "Platform watch: merged by the user's decision", "0e8a16")
        return gh_write("pr", "create", "--repo", self.repo, "--base", self.cfg.base, "--head", branch,
                  "--title", title, "--body", body,
                  "--label", self.cfg.watch_kind, "--label", self.cfg.watch_label)

    def close(self, number: int, comment: str) -> None:
        from common import gh
        gh("pr", "close", str(number), "--repo", self.repo, "--delete-branch", "--comment", comment)


def fragment(update: Update) -> str:
    return (f"{update.display} {update.version} is the latest promised {update.display} version "
            f"(was {update.current}).\n")


def pr_text(cfg, update: Update, changes: list[str]) -> tuple[str, str]:
    title = f"Promise {update.display} {update.version}"
    body = "\n".join([
        f"The platform watch found a new stable version: **{update.display} {update.version}** "
        f"(latest promised: {update.current}).",
        "",
        "Changes:",
        *(f"- {c}" for c in changes),
        "",
        "Only the latest promised version moves; the oldest stays the user's choice.",
        "",
        f"**Merging is the user's decision**: this pull request is never auto-merged (label "
        f"`{cfg.watch_label}`). Closing it declines the version: the watch does not propose it again.",
    ])
    return title, body + "\n"


def propose_all(cfg, forge, adapter, updates: list[Update], log) -> int:
    """Open one pull request per update; returns the number of updates that failed."""
    failed = 0
    for u in updates:
        branch = f"{cfg.watch_branch}{u.slug}"
        prs = forge.prs(branch)
        if same := [p for p in prs if p["state"] == "OPEN"]:
            log(f"{u.display} {u.version}: pull request #{same[0]['number']} already open, nothing to do")
            continue
        if closed := [p for p in prs if p["state"] == "CLOSED"]:
            log(f"{u.display} {u.version}: declined in #{closed[-1]['number']}, not proposed again")
            continue
        try:
            with tempfile.TemporaryDirectory() as tmp:
                work = Path(tmp)
                forge.snapshot(work)
                before = read_files(work)
                changes = apply_update(work, adapter, u)
                writes = changed_files(before, read_files(work))
            writes[f"{cfg.fragments}/watch-{u.slug}.{cfg.watch_kind}.md"] = fragment(u)
            title, body = pr_text(cfg, u, changes)
            url = forge.propose(branch, title, body, f"{title}\n\n{fragment(u)}", writes)
        except Exception as e:  # noqa: BLE001 (report, go on with the other updates)
            log(f"{u.display} {u.version}: FAILED to open the pull request: {e}")
            failed += 1
            continue
        log(f"{u.display} {u.version}: pull request opened: {url}")
        # An open pull request for an older version of the same toolchain is superseded.
        prefix = f"{cfg.watch_branch}{u.toolchain}-"
        for old in forge.open_watch_prs():
            head = old["headRefName"]
            if head != branch and head.startswith(prefix) and version_key(head[len(prefix):]):
                forge.close(old["number"], f"Superseded by {url}.")
                log(f"#{old['number']} (`{head}`): closed, superseded")
    return failed


def dry_run(cfg, root: Path, adapter, updates: list[Update], log) -> None:
    for u in updates:
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            copy_tree(root, work)
            before = read_files(work)
            changes = apply_update(work, adapter, u)
            writes = changed_files(before, read_files(work))
        log(f"{u.display} {u.version}: would open a pull request on `{cfg.watch_branch}{u.slug}`")
        for c in changes:
            log(f"  {c}")
        print(unified(before, writes), end="")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--apply", action="store_true", help="open the pull requests (default: dry run)")
    ap.add_argument("--root", type=Path, default=ENGINE.parents[1], help="repository root")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args(argv)
    from common import Log, load_config
    log = Log("Platform watch" + ("" if args.apply else " (dry run)"))
    adapter = load_adapter(args.root)
    if adapter is None:
        log("the adapter declares no watch: nothing to do")
        return 0
    updates, failed = plan(args.root, adapter, log)
    if not updates:
        log("nothing to update")
    else:
        cfg = load_config(str((args.root / args.config).resolve()))
        if args.apply:
            failed += propose_all(cfg, Forge(cfg), adapter, updates, log)
        else:
            dry_run(cfg, args.root, adapter, updates, log)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
