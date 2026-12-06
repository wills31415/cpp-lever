#!/usr/bin/env python3
"""C++ adapter: the tests a change concerns, by the include graph (charter §7.5).

    select_tests.py <changed-files> <output>

<changed-files> lists the paths changed by the PR, one per line, or `ALL`. <output> receives the
test sources to build, one per line (paths relative to the repository root), or `ALL`.

A test is selected when its include closure (itself, every `#include <lever/…>` resolved under
include/, every `#include "…"` relative to the including file, transitively) contains a changed
file. Every directive counts, even under #if: an over-approximation, so no test is ever missed.
Paths that cannot change any test (documentation, changelog fragments) select nothing; any other
path that is not a C++ source under include/ or tests/ (build files, CI, Project file…) selects
everything.
"""

from __future__ import annotations

import re
import sys
from functools import cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
INCLUDE = re.compile(r'^\s*#\s*include\s*(?:<(lever/[^>]+)>|"([^"]+)")', re.MULTILINE)
# No test source depends on these (the package consumer is the Package job's, which always runs).
NEUTRAL = re.compile(r"^(design/|changelog\.d/|tests/package/|LICENSE$|[^/]+\.md$|\.gitignore$)")
# C++ sources go through the graph; any other file, even under include/ or tests/ (CMakeLists.txt…),
# may change how every test is built: it selects everything.
GRAPH = re.compile(r"^(include|tests)/.+\.(hpp|cpp)$")
TESTS = "tests"


@cache
def direct_includes(path: Path) -> frozenset[Path]:
    found = set()
    for library, relative in INCLUDE.findall(path.read_text(encoding="utf-8", errors="replace")):
        target = ROOT / "include" / library if library else path.parent / relative
        if library and not target.suffix and target.with_suffix(".hpp").is_file():
            target = target.with_suffix(".hpp")   # relay without extension: <lever/core>
        if target.is_file():
            found.add(target.resolve())
    return frozenset(found)


def closure(path: Path) -> set[str]:
    seen, pending = {path.resolve()}, [path.resolve()]
    while pending:
        for nxt in direct_includes(pending.pop()):
            if nxt not in seen:
                seen.add(nxt)
                pending.append(nxt)
    return {p.relative_to(ROOT).as_posix() for p in seen}


def test_sources() -> list[Path]:
    return sorted(p for p in (ROOT / TESTS).rglob("*.cpp")
                  if not p.relative_to(ROOT / TESTS).as_posix().startswith(("package/", "support/")))


def select(changed: list[str]) -> list[str] | str:
    if "ALL" in changed:
        return "ALL"
    relevant = set()
    for path in changed:
        if NEUTRAL.match(path):
            continue
        if not GRAPH.match(path):
            return "ALL"   # build files, CI, unknown path: everything
        relevant.add(path)
    return [p.relative_to(ROOT).as_posix() for p in test_sources() if closure(p) & relevant]


def main() -> int:
    changed = [line.strip() for line in Path(sys.argv[1]).read_text().splitlines() if line.strip()]
    selected = select(changed)
    text = "ALL\n" if selected == "ALL" else "".join(f"{s}\n" for s in selected)
    Path(sys.argv[2]).write_text(text)
    total = len(test_sources())
    print("Selected: every test" if selected == "ALL" else f"Selected: {len(selected)} of {total} test sources")
    for s in ([] if selected == "ALL" else selected):
        print(f"  {s}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
