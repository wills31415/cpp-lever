"""Keep the release pull request up to date, and publish a merged release.

Stateless and idempotent: everything is derived from the tip of the base branch.
1. Publish: if the version file names a version whose changelog section exists and whose tag
   `vX.Y.Z` does not, tag the commit that set the version and create the GitHub release.
2. Release pull request: from the fragments on the base, compute the next version (highest bump
   among their kinds). None releasable -> close the release pull request if open. Otherwise build
   one commit on the base (version file, changelog section prepended, fragments deleted),
   force-push it to the release branch if it changed, and create or update the pull request. It is
   never auto-merged.

Usage: release.py [--dry-run] [--config ci/circuit.yml]   (needs the full history of the base)
"""

import argparse
import datetime
import os
import tempfile
from pathlib import PurePosixPath

from common import Log, gh, gh_json, git, load_config, repository
from fragments import (Fragment, assemble_section, bump, extract_section, format_version,
                       insert_section, parse_fragment_name, parse_version, release_level)

BOT = ("github-actions[bot]", "41898282+github-actions[bot]@users.noreply.github.com")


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
                  "--state", "open", "--json", "number,headRefOid,labels")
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
            gh("release", "create", tag, "--repo", repo, "--target", target, "--title", tag, "--notes-file", f.name)


def build_commit(base: str, message: str, writes: dict[str, str], removals: list[str]) -> str:
    """One commit on `base` with files written and removed, built without touching the work tree."""
    with tempfile.TemporaryDirectory() as tmp:
        env = {**os.environ, "GIT_INDEX_FILE": os.path.join(tmp, "index")}
        if os.environ.get("GITHUB_ACTIONS"):
            env.update(GIT_AUTHOR_NAME=BOT[0], GIT_AUTHOR_EMAIL=BOT[1],
                       GIT_COMMITTER_NAME=BOT[0], GIT_COMMITTER_EMAIL=BOT[1])
        git("read-tree", base, env=env)
        for path, content in writes.items():
            blob = git("hash-object", "-w", "--stdin", input=content)
            git("update-index", "--add", "--cacheinfo", f"100644,{blob},{path}", env=env)
        for path in removals:
            git("update-index", "--force-remove", path, env=env)
        tree = git("write-tree", env=env)
        return git("commit-tree", tree, "-p", base, "-m", message, env=env)


def ensure_label(repo: str, label: str) -> None:
    if label not in gh("label", "list", "--repo", repo, "--limit", "200", "--json", "name", "-q", ".[].name").split("\n"):
        gh("label", "create", label, "--repo", repo, "--color", "5319e7",
           "--description", "Release pull request (merged by hand)")


def update_release_pr(cfg, repo: str, base: str, log, dry: bool) -> None:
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
    commit = build_commit(base, f"Release {version}",
                          {cfg.version_file: version + "\n", cfg.changelog: changelog},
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
        git("push", "--force", "origin", f"{commit}:refs/heads/{cfg.release_branch}")
    ensure_label(repo, cfg.release_label)
    if pr:
        gh("pr", "edit", str(pr["number"]), "--repo", repo, "--title", title, "--body", body)
        log(f"#{pr['number']}: release pull request updated")
    else:
        try:
            url = gh("pr", "create", "--repo", repo, "--base", cfg.base, "--head", cfg.release_branch,
                     "--title", title, "--body", body, "--label", cfg.release_label)
        except RuntimeError as error:
            if "not permitted to create" not in str(error):
                raise
            # A repository setting, the owner's decision: say what to enable, without failing
            # every reconciliation until then.
            log(f"`{cfg.release_branch}` is ready, but the repository does not let workflows create "
                "pull requests: enable Settings > Actions > General > \"Allow GitHub Actions to create "
                "and approve pull requests\", or open the pull request by hand.")
            print(f"::warning title=Release pull request not created::Workflows may not create pull "
                  f"requests in this repository; `{cfg.release_branch}` is ready.")
            return
        log(f"release pull request created: {url}")
    if not same:
        # A push made with the workflow token triggers no workflow: start the tests explicitly.
        gh("workflow", "run", cfg.ci_workflow, "--repo", repo, "--ref", cfg.release_branch)
        log(f"`{cfg.ci_workflow}` dispatched on `{cfg.release_branch}`")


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
    update_release_pr(cfg, repo, base, log, args.dry_run)


if __name__ == "__main__":
    main()
