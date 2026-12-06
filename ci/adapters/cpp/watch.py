"""C++ adapter of the platform watch (charter §7.4): the latest stable compilers and their images.

The engine (`ci/engine/watch.py`) calls two functions:

- `latest(toolchain) -> str | None`: the latest stable major version that the CI can install, or
  None when unknown or not installable yet (the watch tries again on its next run).
- `pin(toolchain, version, root, promised) -> list[str]`: declares the pinned container of
  `version` in `toolchains.yml` and drops the containers of versions no longer `promised`;
  returns what changed.

Sources, read-only: GCC release tags of the GitHub mirror and the official `gcc` image of Docker
Hub (pinned by its multi-arch index digest); LLVM's latest GitHub release and apt.llvm.org, where
`setup.sh` installs Clang from. Standard library only (`gh` for GitHub, `urllib` otherwise).
"""

from __future__ import annotations

import datetime
import functools
import json
import re
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

TABLE = "ci/adapters/cpp/toolchains.yml"
TIMEOUT = 30                                     # seconds, per request
ARCHES = ("amd64", "arm64")                      # the Linux runners of the Project file
GCC_TAGS = "repos/gcc-mirror/gcc/git/matching-refs/tags/releases/gcc-"
GCC_IMAGE = "https://hub.docker.com/v2/repositories/library/gcc/tags/{}"
LLVM_RELEASE = "repos/llvm/llvm-project/releases/latest"
LLVM_APT = "https://apt.llvm.org/noble/dists/llvm-toolchain-noble-{}/Release"


class WatchError(Exception):
    """A source answered something unexpected."""


def _note(msg: str) -> None:
    print(f"cpp adapter: {msg}", file=sys.stderr)


def _gh_api(path: str, paginate: bool = False):
    args = ["gh", "api", *(["--paginate", "--slurp"] if paginate else []), path]
    p = subprocess.run(args, capture_output=True, text=True, timeout=TIMEOUT * 4)
    if p.returncode != 0:
        raise WatchError(f"gh api {path}: {p.stderr.strip()}")
    data = json.loads(p.stdout)
    return [item for page in data for item in page] if paginate else data


def _http_json(url: str) -> dict | None:
    """The JSON at `url`, or None on 404."""
    try:
        with urllib.request.urlopen(url, timeout=TIMEOUT) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return None
        raise WatchError(f"{url}: HTTP {e.code}") from e


def _http_exists(url: str) -> bool:
    try:
        with urllib.request.urlopen(urllib.request.Request(url, method="HEAD"), timeout=TIMEOUT):
            return True
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return False
        raise WatchError(f"{url}: HTTP {e.code}") from e


def _key(version: str) -> tuple[int, ...]:
    return tuple(int(x) for x in version.split("."))


# --- GCC -----------------------------------------------------------------------------------------

def gcc_releases(refs: list[str]) -> list[str]:
    """Full release versions `X.Y.Z` among tag refs, oldest first."""
    found = (re.fullmatch(r"refs/tags/releases/gcc-(\d+\.\d+\.\d+)", r) for r in refs)
    return sorted((m.group(1) for m in found if m), key=_key)


@functools.cache
def _gcc_releases() -> tuple[str, ...]:
    return tuple(gcc_releases([r["ref"] for r in _gh_api(GCC_TAGS, paginate=True)]))


def gcc_full(major: str, releases) -> str | None:
    """The newest release `X.Y.Z` of a major version."""
    return next((v for v in reversed(releases) if v.split(".")[0] == major), None)


def gcc_index_digest(tag: dict | None, arches=ARCHES) -> str | None:
    """The multi-arch index digest of a Docker Hub tag, if it holds every architecture."""
    if not tag or not tag.get("digest"):
        return None
    have = {i.get("architecture") for i in tag.get("images", [])}
    return tag["digest"] if set(arches) <= have else None


@functools.cache
def _gcc_image(full: str) -> str | None:
    digest = gcc_index_digest(_http_json(GCC_IMAGE.format(full)))
    return f"gcc:{full}@{digest}" if digest else None


def _latest_gcc() -> str | None:
    releases = _gcc_releases()
    if not releases:
        return None
    major = releases[-1].split(".")[0]
    full = gcc_full(major, releases)
    if _gcc_image(full) is None:
        _note(f"GCC {full} released, but no image gcc:{full} for {'/'.join(ARCHES)} yet")
        return None
    return major


# --- Clang ---------------------------------------------------------------------------------------

def llvm_major(tag_name: str) -> str | None:
    m = re.fullmatch(r"llvmorg-(\d+)\.\d+\.\d+", tag_name or "")
    return m.group(1) if m else None


def _latest_clang() -> str | None:
    release = _gh_api(LLVM_RELEASE)
    if release.get("prerelease") or release.get("draft"):
        return None
    major = llvm_major(release.get("tag_name", ""))
    if major is None:
        raise WatchError(f"{LLVM_RELEASE}: unexpected tag {release.get('tag_name')!r}")
    if not _http_exists(LLVM_APT.format(major)):
        _note(f"LLVM {major} released, but apt.llvm.org has no llvm-toolchain-noble-{major} yet")
        return None
    return major


# --- Interface -----------------------------------------------------------------------------------

LATEST = {"gcc": _latest_gcc, "clang": _latest_clang}


def latest(toolchain: str) -> str | None:
    """The latest stable major version of `toolchain` that the CI can install, or None."""
    fn = LATEST.get(toolchain)
    return fn() if fn else None


def container_for(toolchain: str, version: str, table: str) -> str:
    """The pinned image of a new version: the official GCC image, or the image of the other Clang
    versions (Clang is installed in it at the start of the job)."""
    if toolchain == "gcc":
        full = gcc_full(version, _gcc_releases())
        image = _gcc_image(full) if full else None
        if image is None:
            raise WatchError(f"no multi-arch image gcc:{full or version}")
        return image
    if toolchain == "clang":
        images = set(containers(table, toolchain).values())
        if len(images) != 1:
            raise WatchError(f"{TABLE}: clang: expected one image shared by its versions, found {sorted(images)}")
        return images.pop()
    raise WatchError(f"no container rule for toolchain {toolchain!r}")


def pin(toolchain: str, version: str, root: Path, promised, today: str | None = None) -> list[str]:
    path = Path(root) / TABLE
    text = path.read_text(encoding="utf-8")
    image = container_for(toolchain, version, text)
    note = f"  # fetched {today or datetime.date.today().isoformat()}" if toolchain == "gcc" else ""
    new, changes = set_container(text, toolchain, version, image, note, set(promised) | {version})
    path.write_text(new, encoding="utf-8")
    return [f"{TABLE}: {c}" for c in changes]


# --- Text edits of toolchains.yml (minimal: other lines are kept byte for byte) ------------------

ENTRY = re.compile(r'^(\s+)"?([^"\s:]+)"?:\s*(\S+)')


def _containers_block(lines: list[str], toolchain: str) -> tuple[int, int, str]:
    """(index of the `containers:` line, end index of its entries, entry indentation)."""
    start = next((i for i, line in enumerate(lines) if re.match(rf"^{re.escape(toolchain)}:", line)), None)
    if start is None:
        raise WatchError(f"{TABLE}: no entry {toolchain!r}")
    end = next((i for i in range(start + 1, len(lines)) if re.match(r"^\S", lines[i]) and not lines[i].startswith("#")),
               len(lines))
    head = next((i for i in range(start + 1, end) if re.match(r"^\s+containers:\s*(#.*)?$", lines[i])), None)
    if head is None:
        raise WatchError(f"{TABLE}: {toolchain}: no block `containers:`")
    outer = len(lines[head]) - len(lines[head].lstrip())
    last, indent = head, " " * (outer + 2)
    for i in range(head + 1, end):
        stripped = lines[i].strip()
        if not stripped or stripped.startswith("#"):
            continue
        depth = len(lines[i]) - len(lines[i].lstrip())
        if depth <= outer:
            break
        last, indent = i, lines[i][:depth]
    return head, last + 1, indent


def containers(text: str, toolchain: str) -> dict[str, str]:
    lines = text.splitlines()
    head, end, _ = _containers_block(lines, toolchain)
    return {m.group(2): m.group(3) for line in lines[head + 1:end] if (m := ENTRY.match(line))}


def set_container(text: str, toolchain: str, version: str, image: str, note: str,
                  keep: set[str]) -> tuple[str, list[str]]:
    """Add (or replace) the container of `version`; drop those of versions not in `keep`."""
    lines = text.splitlines(keepends=True)
    head, end, indent = _containers_block([line.rstrip("\n") for line in lines], toolchain)
    out, changes, entries = lines[:head + 1], [], []
    for line in lines[head + 1:end]:
        m = ENTRY.match(line)
        if m and m.group(2) == version:
            continue
        if m and m.group(2) not in keep:
            changes.append(f"{toolchain}: container of {m.group(2)} removed (no longer promised)")
            continue
        entries.append(line)
    entries.append(f'{indent}"{version}": {image}{note}\n')
    changes.append(f"{toolchain}: container of {version} pinned to {image}")
    out += entries + lines[end:]
    return "".join(out), changes
