#!/usr/bin/env python3
"""What each library reaches, and what a change adds to it (design/decisions.md S70).

    reach.py [--root .] [--base origin/main]

A library declares what it includes itself (`DEPENDS`, checked both ways: S64); what it *reaches* —
its dependencies, theirs, and so on — may grow with no change of its own declaration, when one of
its dependencies gains one. This indicator shows it: for the declarations of the working tree
against those of `--base`, every library that reaches a library it did not reach, and through which
of its dependencies. Never blocking: it prints its lines, appends them to $GITHUB_STEP_SUMMARY when
it is set, and returns 0. The core is left out: every library may include it.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

DECLARATIONS = "include/lever/notions"
CALL = re.compile(r"lever_add_library\(\s*([a-z][a-z0-9_]*)\b([^)]*)\)")
IMPLICIT = "core"


def declared(texts: list[str]) -> dict[str, set[str]]:
    """Library → the libraries of its DEPENDS, from the texts of the declarations."""
    graph: dict[str, set[str]] = {}
    for text in texts:
        for name, arguments in CALL.findall(text):
            words = arguments.split()
            graph[name] = set(words[words.index("DEPENDS") + 1:]) - {"GENERIC"} if "DEPENDS" in words else set()
    return graph


def reach(graph: dict[str, set[str]]) -> dict[str, set[str]]:
    """Library → every library it reaches through its dependencies (a cycle does not loop)."""
    result: dict[str, set[str]] = {}
    for start in graph:
        seen: set[str] = set()
        pending = list(graph[start])
        while pending:
            name = pending.pop()
            if name not in seen and name != start:
                seen.add(name)
                pending += graph.get(name, ())
        result[start] = seen - {IMPLICIT}
    return result


def changes(base: dict[str, set[str]], head: dict[str, set[str]]) -> list[str]:
    """One line per library of `head` whose reach gains libraries (each with the dependencies that
    bring it), or that is new."""
    before, after = reach(base), reach(head)
    lines = []
    for name in sorted(head):
        if name not in base:
            lines.append(f"{name} is new: it reaches {', '.join(sorted(after[name])) or 'nothing but the core'}")
            continue
        gains = []
        for gained in sorted(after[name] - before[name]):
            through = sorted(d for d in head[name] if gained in after.get(d, ()))
            gains.append(f"{gained} ({'directly' if gained in head[name] else 'through ' + ', '.join(through)})")
        if gains:
            lines.append(f"{name} now reaches {', '.join(gains)}")
    return lines


def base_texts(root: Path, base: str) -> list[str]:
    """The declarations as they are in the commit `base`."""
    def git(*arguments: str) -> str:
        return subprocess.run(["git", "-C", str(root), *arguments], check=True, capture_output=True, text=True).stdout
    paths = [p for p in git("ls-tree", "-r", "--name-only", base, DECLARATIONS).splitlines() if p.endswith("/CMakeLists.txt")]
    return [git("show", f"{base}:{path}") for path in paths]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path("."), help="repository root")
    parser.add_argument("--base", default="origin/main", help="the commit to compare with")
    args = parser.parse_args(argv)
    head = declared([p.read_text(encoding="utf-8") for p in sorted((args.root / DECLARATIONS).glob("*/CMakeLists.txt"))])
    try:
        lines = changes(declared(base_texts(args.root, args.base)), head)
    except (subprocess.CalledProcessError, FileNotFoundError) as error:
        print(f"::warning::Reach of the libraries: not compared with {args.base} ({error})")
        return 0
    text = [f"- {line}" for line in lines] or [f"No library reaches anything new (compared with `{args.base}`)."]
    print("Reach of the libraries (indicator, non-blocking):")
    print("\n".join(f"  {line}" for line in text))
    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as out:
            out.write("### Reach of the libraries\n\n" + "\n".join(text) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
