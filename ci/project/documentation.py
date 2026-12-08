#!/usr/bin/env python3
"""Every domain has its documentation and an example (charter §4.9).

    documentation.py [--root ROOT]

A domain is a directory include/lever/<domain>/ with a CMakeLists.txt. It needs:

- docs/<domain>/README.md, linked from docs/README.md;
- docs/<domain>/README.fr.md, its French translation (a translation-of marker naming the English
  file: ci/engine/translations.py reports it when it lags);
- at least one example, examples/<domain>/<task>.cpp, built and run as a test.

docs/README.md and docs/README.fr.md are the index. A domain not documented yet is listed in
ci/project/documentation_pending.txt; the check fails on a domain neither documented nor pending, on
a pending domain that is complete (remove it from the list), and on a directory of docs/ or
examples/ that names no domain.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

PENDING = Path("ci/project/documentation_pending.txt")
MARKER = re.compile(r"<!--\s*translation-of:\s*(\S+)\s+sha256:[0-9a-f]+\s*-->")


def domains(root: Path) -> list[str]:
    base = root / "include" / "lever"
    return sorted(p.parent.name for p in base.glob("*/CMakeLists.txt"))


def pending(root: Path) -> list[str]:
    path = root / PENDING
    if not path.is_file():
        return []
    lines = (line.split("#", 1)[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return [line for line in lines if line]


def translates(path: Path, source: str) -> bool:
    match = MARKER.search(path.read_text(encoding="utf-8")) if path.is_file() else None
    return bool(match) and match.group(1) == source


def missing(root: Path, domain: str) -> list[str]:
    """What the domain lacks, empty when complete."""
    lacks = []
    readme = f"docs/{domain}/README.md"
    if not (root / readme).is_file():
        lacks.append(readme)
    index = root / "docs" / "README.md"
    if not index.is_file() or f"({domain}/README.md)" not in index.read_text(encoding="utf-8"):
        lacks.append(f"a link to {domain}/README.md in docs/README.md")
    french = root / "docs" / domain / "README.fr.md"
    if not translates(french, readme):
        lacks.append(f"docs/{domain}/README.fr.md (translation-of: {readme})")
    examples = root / "examples" / domain
    if not (examples.is_dir() and any(examples.glob("*.cpp"))):
        lacks.append(f"an example, examples/{domain}/<task>.cpp")
    return lacks


def check(root: Path) -> list[str]:
    errors = []
    known = domains(root)
    waiting = pending(root)
    for name in ("docs/README.md", "docs/README.fr.md"):
        if not (root / name).is_file():
            errors.append(f"{name} is missing (the index of the documentation)")
    if (root / "docs/README.fr.md").is_file() and not translates(root / "docs/README.fr.md", "docs/README.md"):
        errors.append("docs/README.fr.md declares no translation-of: docs/README.md")
    for name in waiting:
        if name not in known:
            errors.append(f"{PENDING}: {name} is no domain")
    for domain in known:
        lacks = missing(root, domain)
        if lacks and domain not in waiting:
            errors.append(f"domain {domain} lacks: " + "; ".join(lacks))
        if not lacks and domain in waiting:
            errors.append(f"domain {domain} is documented: remove it from {PENDING}")
    for top in ("docs", "examples"):
        base = root / top
        for child in sorted(p for p in base.iterdir() if p.is_dir()) if base.is_dir() else []:
            if child.name not in known:
                errors.append(f"{top}/{child.name}/ names no domain (include/lever/{child.name}/)")
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    args = parser.parse_args(argv)
    errors = check(args.root)
    known, waiting = domains(args.root), pending(args.root)
    for error in errors:
        print(f"::error title=Documentation::{error}")
    print(f"Domains documented: {len(known) - len(waiting)} of {len(known)}"
          + (f"; pending: {', '.join(waiting)}" if waiting else ""))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
