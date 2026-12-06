#!/usr/bin/env python3
"""Translations that lag behind their source.

A translated file declares its source on a line of its own:

    <!-- translation-of: <source path> sha256:<first 12 hex digits of the source's SHA-256> -->

The fingerprint is the source's content when the translation was last brought up to date.

    translations.py check            report every translation whose source changed since (a
                                     warning: a translation may lag, it never blocks); exit 1
                                     only if a declared source does not exist
    translations.py stamp <file>     record the current fingerprint of <file>'s source, once the
                                     translation is up to date

Files searched: the tracked text files of the repository (git ls-files).
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
import subprocess
import sys
from pathlib import Path

# Alone on its line: the marker quoted inside code or prose does not declare anything.
MARKER = re.compile(r"^<!-- translation-of: (\S+) sha256:([0-9a-f]{12}) -->$", re.MULTILINE)


def fingerprint(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()[:12]


def declared(root: Path) -> list[tuple[Path, str, str]]:
    """(translation, source, recorded fingerprint) for every file that declares a source."""
    files = subprocess.run(["git", "ls-files"], cwd=root, check=True, capture_output=True, text=True).stdout.split()
    found = []
    for name in files:
        try:
            text = (root / name).read_text(encoding="utf-8")
        except (UnicodeDecodeError, OSError):
            continue
        for source, recorded in MARKER.findall(text):
            found.append((Path(name), source, recorded))
    return found


def check(root: Path) -> int:
    missing, stale, fresh = [], [], []
    for translation, source, recorded in declared(root):
        if not (root / source).is_file():
            missing.append(f"{translation}: declared source {source} does not exist")
        elif fingerprint(root / source) != recorded:
            stale.append(f"{translation} lags behind {source} (translated from sha256:{recorded}, "
                         f"source now sha256:{fingerprint(root / source)})")
        else:
            fresh.append(str(translation))
    lines = [f"Translations up to date: {len(fresh)}; lagging: {len(stale)}."]
    lines += [f"- {s}" for s in stale + missing]
    for s in stale:
        print(f"::warning title=Translation lags behind its source::{s}")
    for m in missing:
        print(f"::error title=Translation source missing::{m}")
    text = "\n".join(lines)
    print(text)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write("## Translations\n\n" + text + "\n")
    return 1 if missing else 0


def stamp(root: Path, translation: Path) -> int:
    text = (root / translation).read_text(encoding="utf-8")
    match = MARKER.search(text)
    if not match:
        print(f"{translation}: no translation-of marker", file=sys.stderr)
        return 1
    source = match.group(1)
    new = f"<!-- translation-of: {source} sha256:{fingerprint(root / source)} -->"
    (root / translation).write_text(text.replace(match.group(0), new, 1), encoding="utf-8")
    print(f"{translation}: {new}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("action", choices=["check", "stamp"])
    ap.add_argument("file", nargs="?")
    ap.add_argument("--root", default=".")
    args = ap.parse_args()
    root = Path(args.root).resolve()
    if args.action == "stamp":
        if not args.file:
            ap.error("stamp needs the translated file")
        return stamp(root, Path(args.file))
    return check(root)


if __name__ == "__main__":
    sys.exit(main())
