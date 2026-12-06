#!/usr/bin/env python3
"""Code under review never receives a guarded secret.

A workflow triggered by an event that runs the code of a pull request (`UNTRUSTED_EVENTS`) runs
whatever the pull request wrote: it must not reference a guarded secret, neither by name
(`secrets.NAME`, `secrets['NAME']`) nor through the whole context (`toJSON(secrets)`, a reusable
workflow called with `secrets: inherit`). The guarded secrets are named in the `secret_scope`
section of the circuit configuration; comments are not read (the workflow is parsed).

Usage: secret_scope.py [--workflows DIR] [--config ci/circuit.yml]
Exits 1 listing every reference found.
"""

from __future__ import annotations

import argparse
import re
import sys
from collections.abc import Iterator
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
WORKFLOWS = ".github/workflows"
UNTRUSTED_EVENTS = ("pull_request", "pull_request_target", "merge_group")

EXPRESSION = re.compile(r"\$\{\{(.*?)\}\}", re.DOTALL)
CONTEXT = re.compile(r"(?<![\w.-])secrets\b(\s*\.\s*([A-Za-z_][\w-]*)|\s*\[\s*['\"]([^'\"]+)['\"]\s*\])?")


def triggers(doc: dict) -> set[str]:
    """The events of a workflow (`on` as a string, a list or a mapping; YAML 1.1 reads the bare
    key `on` as true)."""
    on = doc.get("on", doc.get(True)) if isinstance(doc, dict) else None
    if isinstance(on, str):
        return {on}
    if isinstance(on, list):
        return {str(e) for e in on}
    if isinstance(on, dict):
        return {str(e) for e in on}
    return set()


def strings(node, path: str = "") -> Iterator[tuple[str, str, str]]:
    """(location, key, value) of every scalar of a parsed workflow."""
    if isinstance(node, dict):
        for k, v in node.items():
            key = str(k)
            yield from strings(v, f"{path}.{key}" if path else key)
            if not isinstance(v, (dict, list)):
                yield f"{path}.{key}" if path else key, key, "" if v is None else str(v)
    elif isinstance(node, list):
        for i, v in enumerate(node):
            yield from strings(v, f"{path}[{i}]")


def references(key: str, value: str) -> Iterator[str | None]:
    """The secrets a scalar names: a name, or None for the whole context."""
    if key == "secrets" and value.strip() == "inherit":
        yield None
        return
    # `if:` holds an expression without the `${{ }}` delimiters.
    bodies = [value] if key == "if" else EXPRESSION.findall(value)
    for body in bodies:
        for m in CONTEXT.finditer(body):
            yield m.group(2) or m.group(3)


def violations(doc: dict, guarded: set[str]) -> list[str]:
    """Where a workflow run by code under review references a guarded secret."""
    events = sorted(triggers(doc) & set(UNTRUSTED_EVENTS))
    if not events:
        return []
    upper = {g.upper() for g in guarded}
    out = []
    for where, key, value in strings(doc):
        for name in references(key, value):
            if name is None:
                out.append(f"{where}: every secret ({', '.join(sorted(guarded))} included), "
                           f"triggered by {', '.join(events)}")
            elif name.upper() in upper:
                out.append(f"{where}: secret {name}, triggered by {', '.join(events)}")
    return out


def check(workflows: Path, guarded: set[str]) -> list[str]:
    out = []
    for path in sorted([*workflows.glob("*.yml"), *workflows.glob("*.yaml")]):
        doc = yaml.safe_load(path.read_text(encoding="utf-8")) or {}
        out += [f"{path.name}: {v}" for v in violations(doc, guarded)]
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--workflows", type=Path, default=ROOT / WORKFLOWS)
    ap.add_argument("--config", type=Path, default=ROOT / "ci/circuit.yml")
    args = ap.parse_args(argv)
    guarded = set(yaml.safe_load(args.config.read_text(encoding="utf-8"))["secret_scope"]["guarded"])
    found = check(args.workflows, guarded)
    for v in found:
        print(f"::error title=Guarded secret in a workflow run by a pull request::{v}")
    print(f"{len(found)} reference(s) to a guarded secret ({', '.join(sorted(guarded))}) in a workflow "
          f"run by code under review ({', '.join(UNTRUSTED_EVENTS)})")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
