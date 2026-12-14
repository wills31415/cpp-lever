#!/usr/bin/env python3
"""C++ adapter: the tests a change concerns, by the include graph (charter §7.5).

    select_tests.py <changed-files> <output>

<changed-files> lists the paths changed by the PR, one per line, or `ALL`. <output> receives the
test sources to build, one per line (paths relative to the repository root), or `ALL`.

A test (or an example, examples/<library>/<task>.cpp, built and run as a test) is selected when its include closure (itself, every `#include <lever/…>` resolved under
include/, every `#include "…"` relative to the including file, transitively) contains a changed
file. Every directive counts, even under #if: an over-approximation, so no test is ever missed.
Paths that cannot change any test (documentation, changelog fragments) select nothing; any other
path that is not a C++ source under include/, tests/ or examples/ (build files, CI, Project file…) selects
everything.
"""

from __future__ import annotations

import re
import sys
from functools import cache
from pathlib import Path
from typing import NamedTuple

ROOT = Path(__file__).resolve().parents[3]
INCLUDE = re.compile(r'^\s*#\s*include\s*(?:<(lever/[^>]+)>|"([^"]+)")', re.MULTILINE)
# No test source depends on these (the package consumer is the Package job's, which always runs).
NEUTRAL = re.compile(r"^(design/|docs/|changelog\.d/|tests/package/|LICENSE$|[^/]+\.md$|\.gitignore$)")
# C++ sources go through the graph; any other file, even under include/ or tests/ (CMakeLists.txt…),
# may change how every test is built: it selects everything.
GRAPH = re.compile(r"^(include|tests|examples)/.+\.(hpp|cpp)$")
TESTS = "tests"
EXAMPLES = "examples"


class Directive(NamedTuple):
    line: int        # 1-based line of the target
    library: str     # `lever/…` of `#include <lever/…>`, else ""
    relative: str    # `…` of `#include "…"`, else ""
    text: str        # the whole line, comments included


def include_directives(path: Path) -> list[Directive]:
    """Every `#include <lever/…>` and `#include "…"` of a file, in order."""
    text = path.read_text(encoding="utf-8", errors="replace")
    found = []
    for match in INCLUDE.finditer(text):
        start = match.start(1) if match.group(1) else match.start(2)
        begin = text.rfind("\n", 0, start) + 1
        end = text.find("\n", start)
        found.append(Directive(text.count("\n", 0, start) + 1, match.group(1) or "", match.group(2) or "",
                               text[begin:end if end >= 0 else len(text)]))
    return found


def resolve(including: Path, directive: Directive, include_dirs: tuple[Path, ...] = (ROOT / "include",)) -> Path | None:
    """The file a directive names: <lever/…> under the include directories, "…" next to the includer."""
    candidates = [d / directive.library for d in include_dirs] if directive.library \
        else [including.parent / directive.relative]
    for target in candidates:
        if directive.library and not target.suffix and target.with_suffix(".hpp").is_file():
            target = target.with_suffix(".hpp")   # relay without extension: <lever/core>
        if target.is_file():
            return target.resolve()
    return None


@cache
def direct_includes(path: Path) -> frozenset[Path]:
    return frozenset(t for d in include_directives(path) if (t := resolve(path, d)) is not None)


def closure(path: Path) -> set[str]:
    seen, pending = {path.resolve()}, [path.resolve()]
    while pending:
        for nxt in direct_includes(pending.pop()):
            if nxt not in seen:
                seen.add(nxt)
                pending.append(nxt)
    return {p.relative_to(ROOT).as_posix() for p in seen}


def test_sources() -> list[Path]:
    tests = (p for p in (ROOT / TESTS).rglob("*.cpp")
             if not p.relative_to(ROOT / TESTS).as_posix().startswith(("package/", "support/")))
    examples = (ROOT / EXAMPLES).rglob("*.cpp") if (ROOT / EXAMPLES).is_dir() else ()
    return sorted([*tests, *examples])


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
