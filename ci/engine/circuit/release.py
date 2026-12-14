"""Keep the release pull request up to date, and publish a merged release.

Stateless and idempotent: everything is derived from the tip of the base branch.
1. Publish: if the version file names a version whose changelog section exists and whose tag
   `vX.Y.Z` does not, tag the commit that set the version and create the GitHub release.
2. Release pull request: from the fragments on the base, compute the next version (highest bump
   among their kinds). None releasable -> close the release pull request if open. Otherwise build
   one commit on the base (version file, changelog section prepended, fragments deleted),
   force-push it to the release branch if it changed, and create or update the pull request. It is
   never auto-merged. The same commit appends to the index of CI incidents one line per counted
   anomaly issue closed and not yet archived (incidents.py).
The push, the pull request's creation and the tag are made as the circuit's writer (common.py):
its push and its pull request start the pull request's workflows by themselves, nothing is
dispatched. The commit's author and committer come from the environment (GIT_AUTHOR_NAME, ...,
set by `identity.py env` to the writer's identity).

Usage: release.py [--dry-run] [--config ci/circuit.yml]   (needs the full history of the base)
"""

import argparse
import datetime
import os
import tempfile
from pathlib import PurePosixPath

import incidents
from common import Log, ensure_label, gh, gh_json, gh_write, git, git_push, load_config, repository
from fragments import (Fragment, assemble_section, bump, extract_section, format_version,
                       insert_section, parse_fragment_name, parse_version, release_level, render_version)

# The identity of a commit, read by git from the environment.
IDENTITY = ("GIT_AUTHOR_NAME", "GIT_AUTHOR_EMAIL", "GIT_COMMITTER_NAME", "GIT_COMMITTER_EMAIL")


def show(ref: str, path: str) -> str | None:
    """Content of `path` at `ref`, or None if absent."""
    try:
        return git("show", f"{ref}:{path}") + "\n"
    except RuntimeError:
        return None


def pending_fragments(cfg, ref: str, log=print) -> list[Fragment]:
    """The fragments present at `ref`; badly named files are reported and ignored."""
    names = git("ls-tree", "--name-only", ref, f"{cfg.fragments}/").splitlines()
    out = []
    for path in map(PurePosixPath, names):
        if path.name.lower() == "readme.md":
            continue
        parsed = parse_fragment_name(path.name, cfg.kind_names)
        if parsed is None:
            log(f"ignored `{path}`: not a fragment name")
            continue
        out.append(Fragment(parsed[0], parsed[1], show(ref, str(path))))
    return out


def pending_level(cfg, ref: str, log=print) -> str:
    return release_level(cfg.kind(f.kind).bump for f in pending_fragments(cfg, ref, log))


def release_pr(cfg, repo: str) -> dict | None:
    prs = gh_json("pr", "list", "--repo", repo, "--head", cfg.release_branch, "--base", cfg.base,
                  "--state", "open", "--json", "number,headRefOid,labels,title,body")
    return prs[0] if prs else None


def publish(cfg, repo: str, base: str, log, dry: bool) -> None:
    raw = show(base, cfg.version_file)
    if raw is None:
        log(f"no `{cfg.version_file}`: nothing to publish")
        return
    version = format_version(parse_version(raw))
    section = extract_section(show(base, cfg.changelog) or "", version)
    tag = f"v{version}"
    if section is None:
        log(f"{version}: no changelog section, nothing to publish")
        return
    if git("ls-remote", "--tags", "origin", f"refs/tags/{tag}"):
        log(f"{tag}: already published")
        return
    # The commit that set the version: the merge of the release pull request.
    target = git("log", "--first-parent", "-1", "--format=%H", base, "--", cfg.version_file)
    notes = section.split("\n", 1)[1].strip() + "\n"
    log(f"{tag}: {'would create' if dry else 'creating'} tag and release on {target[:12]}")
    if not dry:
        with tempfile.NamedTemporaryFile("w", suffix=".md") as f:
            f.write(notes)
            f.flush()
            gh_write("release", "create", tag, "--repo", repo, "--target", target, "--title", tag, "--notes-file", f.name)


def build_commit(base: str, message: str, writes: dict[str, str], removals: list[str]) -> str:
    """One commit on `base` with files written and removed, built without touching the work tree."""
    with tempfile.TemporaryDirectory() as tmp:
        env = {**os.environ, "GIT_INDEX_FILE": os.path.join(tmp, "index")}
        if os.environ.get("GITHUB_ACTIONS") and (missing := [v for v in IDENTITY if not os.environ.get(v)]):
            raise RuntimeError(f"{', '.join(missing)} not set: the commit's identity is the circuit's "
                               f"writer (identity.py env)")
        git("read-tree", base, env=env)
        for path, content in writes.items():
            blob = git("hash-object", "-w", "--stdin", input=content)
            git("update-index", "--add", "--cacheinfo", f"100644,{blob},{path}", env=env)
        for path in removals:
            git("update-index", "--force-remove", path, env=env)
        tree = git("write-tree", env=env)
        return git("commit-tree", tree, "-p", base, "-m", message, env=env)


def archive(inc, repo: str, base: str, log, dry: bool) -> dict[str, str]:
    """The archive of CI incidents with one entry per counted anomaly issue closed and not yet
    archived; an issue closed with an empty Cause or Action (closed silently, by a token whose
    events start no workflow) is reopened instead."""
    current = show(base, inc.archive) or ""
    text, done, incomplete = incidents.assemble(current, incidents.records(repo, inc.label),
                                                incidents.Trust(repo, inc.bots))
    for r in incomplete:
        incidents.reopen(repo, inc, r, log, dry)
    if not done:
        return {}
    log(f"`{inc.archive}`: {len(done)} closed anomaly issue(s) archived ({', '.join(f'#{r.number}' for r in done)})")
    return {inc.archive: text}


def update_release_pr(cfg, repo: str, base: str, log, dry: bool, inc=None) -> None:
    fragments = pending_fragments(cfg, base, log)
    level = release_level(cfg.kind(f.kind).bump for f in fragments)
    pr = release_pr(cfg, repo)
    if level == "none":
        log(f"{len(fragments)} fragment(s), none releasable: no release pull request")
        if pr:
            log(f"#{pr['number']}: {'would close' if dry else 'closing'} the release pull request")
            if not dry:
                gh("pr", "close", str(pr["number"]), "--repo", repo, "--delete-branch",
                   "--comment", "No releasable change left on the base branch.")
        return

    current = parse_version(show(base, cfg.version_file) or "0.0.0")
    version = format_version(bump(current, level))
    date = datetime.datetime.now(datetime.timezone.utc).date().isoformat()
    section = assemble_section(version, date, fragments, [(k.name, k.title) for k in cfg.kinds])
    header = f"# Changelog\n\nAssembled at each release from the fragments in `{cfg.fragments}/`.\n"
    changelog = insert_section(show(base, cfg.changelog) or "", section, header)
    writes = {cfg.version_file: version + "\n", cfg.changelog: changelog}
    for path, template in cfg.version_templates:      # the files written from the version, with it
        text = show(base, template)
        if text is None:
            log(f"`{template}` is missing: `{path}` is not written")
            continue
        writes[path] = render_version(text, bump(current, level))
    if inc is not None:
        writes.update(archive(inc, repo, base, log, dry))
    commit = build_commit(base, f"Release {version}", writes,
                          [f"{cfg.fragments}/{f.slug}.{f.kind}.md" for f in fragments])
    log(f"release {version} ({level}) from {len(fragments)} fragment(s)")

    remote = git("ls-remote", "origin", f"refs/heads/{cfg.release_branch}").split("\t")[0]
    if remote:
        git("fetch", "--no-tags", "origin", f"+refs/heads/{cfg.release_branch}:refs/remotes/origin/{cfg.release_branch}")
    # Unchanged when the remote branch already holds the same tree on the same base.
    same = bool(remote) and [git("rev-parse", f"{remote}^{{tree}}"), git("rev-parse", f"{remote}^")] \
        == [git("rev-parse", f"{commit}^{{tree}}"), base]
    title, body = f"Release {version}", section
    if same:
        log(f"`{cfg.release_branch}` already up to date")
    else:
        log(f"`{cfg.release_branch}`: {'would force-push' if dry else 'force-pushing'} {commit[:12]}")
    if dry:
        print(f"\n--- pull request '{title}' ---\n{body}")
        return
    if not same:
        git_push("--force", "origin", f"{commit}:refs/heads/{cfg.release_branch}")
    ensure_label(repo, cfg.release_label, "Release pull request (merged by hand)")
    if pr and (pr.get("title"), (pr.get("body") or "").strip()) == (title, body.strip()):
        log(f"#{pr['number']}: release pull request already up to date")   # each pass of Converge
    elif pr:
        gh("pr", "edit", str(pr["number"]), "--repo", repo, "--title", title, "--body", body)
        log(f"#{pr['number']}: release pull request updated")
    else:
        # Opened by the writer: its `opened` event starts the tests (a push to an open pull
        # request does too, through `synchronize`).
        url = gh_write("pr", "create", "--repo", repo, "--base", cfg.base, "--head", cfg.release_branch,
                       "--title", title, "--body", body, "--label", cfg.release_label)
        log(f"release pull request created: {url}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--config", default="ci/circuit.yml")
    args = ap.parse_args()
    cfg, repo = load_config(args.config), repository()
    log = Log("Release" + (" (dry run)" if args.dry_run else ""))
    git("fetch", "--no-tags", "origin", f"+refs/heads/{cfg.base}:refs/remotes/origin/{cfg.base}")
    base = git("rev-parse", f"origin/{cfg.base}")
    publish(cfg, repo, base, log, args.dry_run)
    update_release_pr(cfg, repo, base, log, args.dry_run, incidents.load(args.config))


if __name__ == "__main__":
    main()
