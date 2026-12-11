#!/usr/bin/env python3
# /// script
# requires-python = ">=3.12"
# dependencies = ["libclang==18.1.1"]
# ///
"""Conflicts of names in the library's headers (design/decisions.md S52), from Clang's syntax tree.

    uv run ci/project/names.py            the conflicts, exit 1 when one is not declared
    uv run ci/project/names.py --list     every conflict, the declared ones included

Two kinds of conflict, each reported with both declarations:

- **Hiding**: a variable, parameter or alias declared in a function body (templates included, which
  GCC and Clang do not check for this) has the name of a variable declared at namespace scope in an
  enclosing namespace. MSVC reports it as an error (C4459 under /WX) whatever the order of the
  declarations. The internal name is renamed: a public name never moves for it (S52). A local that
  hides a type is legal and silent on every compiler: not reported.
- **Two kinds under one name** in one namespace: a type and a function, a variable and a function…
  (overloads of one function are no conflict). When both are public — outside `detail`, a hidden
  friend counting in the namespace of its class — it is a question of design for the user (`real(z)`
  beside the type `lever::real`: under `using namespace lever`, the call constructs the type), and the
  user's decision is declared in ci/project/names.yml with its number; otherwise the internal one is
  renamed.

The translation unit is tests/core/headers_together.cpp (every public header, generated), parsed by
libclang as C++23; the generated <lever/core/version.hpp> is written to a temporary directory.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tempfile
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
INCLUDE = ROOT / "include"
UNIT = ROOT / "tests" / "core" / "headers_together.cpp"
DECLARED = Path(__file__).with_name("names.yml")


@dataclass(frozen=True)
class Declaration:
    namespace: tuple[str, ...]   # enclosing namespaces, outermost first
    name: str
    kind: str                    # variable, type, function, namespace
    where: str                   # path:line

    @property
    def public(self) -> bool:
        return "detail" not in self.namespace and not self.name.startswith("_")

    @property
    def qualified(self) -> str:
        return "::".join((*self.namespace, self.name))


def version_header(directory: Path) -> None:
    """The generated header the core includes, with the version of the VERSION file."""
    major, minor, patch = (ROOT / "VERSION").read_text().strip().split(".")
    text = (ROOT / "cmake" / "version.hpp.in").read_text()
    for key, value in {"PROJECT_VERSION_MAJOR": major, "PROJECT_VERSION_MINOR": minor,
                       "PROJECT_VERSION_PATCH": patch, "PROJECT_VERSION": f"{major}.{minor}.{patch}"}.items():
        text = text.replace(f"@{key}@", value)
    target = directory / "lever" / "core" / "version.hpp"
    target.parent.mkdir(parents=True)
    target.write_text(text)


def resource_directory() -> str:
    """The built-in headers (stddef.h, stdarg.h…) of a Clang of libclang's major version: the wheel has
    none. On Ubuntu, the package clang-18 (the CI's runner has it)."""
    for command in (["clang-18", "-print-resource-dir"], ["clang", "-print-resource-dir"]):
        try:
            out = subprocess.run(command, capture_output=True, text=True, check=True).stdout.strip()
        except (OSError, subprocess.CalledProcessError):
            continue
        if Path(out).name.split(".")[0] == "18" or "/18" in out:
            return out
    sys.exit("names.py needs Clang 18's built-in headers: install clang-18 (Ubuntu: apt-get install clang-18)")


def arguments(generated: Path) -> list[str]:
    return ["-x", "c++", "-std=c++23", f"-I{INCLUDE}", f"-I{generated}", "-resource-dir", resource_directory()]


def ours(cursor) -> bool:
    location = cursor.location.file
    return location is not None and Path(location.name).resolve().is_relative_to(INCLUDE)


def where(cursor) -> str:
    return f"{Path(cursor.location.file.name).resolve().relative_to(ROOT)}:{cursor.location.line}"


def collect(tu, cindex):
    """Namespace-scope declarations, and the local names of function bodies with their namespaces."""
    K = cindex.CursorKind
    kinds = {
        K.VAR_DECL: "variable",
        K.FUNCTION_DECL: "function", K.FUNCTION_TEMPLATE: "function",
        K.CLASS_DECL: "type", K.STRUCT_DECL: "type", K.CLASS_TEMPLATE: "type", K.UNION_DECL: "type",
        K.ENUM_DECL: "type", K.TYPE_ALIAS_DECL: "type", K.TYPEDEF_DECL: "type",
        K.TYPE_ALIAS_TEMPLATE_DECL: "type", K.CONCEPT_DECL: "type",
        K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION: None,  # a specialization, not a new name
    }
    functions = {K.FUNCTION_DECL, K.FUNCTION_TEMPLATE, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                 K.CONVERSION_FUNCTION, K.LAMBDA_EXPR}
    locals_ = {K.VAR_DECL: "variable", K.PARM_DECL: "parameter", K.TYPE_ALIAS_DECL: "alias",
               K.TYPEDEF_DECL: "alias"}
    scope: list[Declaration] = []
    local: list[tuple[Declaration, str]] = []  # (the local, its kind)

    def walk(cursor, namespace: tuple[str, ...], in_class: bool, in_function: bool) -> None:
        for child in cursor.get_children():
            kind = child.kind
            if kind == K.NAMESPACE:
                if ours(child) and not in_function:
                    scope.append(Declaration(namespace, child.spelling, "namespace", where(child)))
                walk(child, (*namespace, child.spelling), False, False)
                continue
            if not ours(child) and kind != K.LINKAGE_SPEC:
                continue
            if in_function:
                if kind in locals_ and child.spelling:
                    local.append((Declaration(namespace, child.spelling, locals_[kind], where(child)), locals_[kind]))
                walk(child, namespace, in_class, True)
                continue
            if kind == K.FRIEND_DECL:
                # A hidden friend belongs, for lookup by argument, to the namespace of its class.
                for friend in child.get_children():
                    if friend.kind in (K.FUNCTION_DECL, K.FUNCTION_TEMPLATE) and friend.spelling:
                        scope.append(Declaration(namespace, friend.spelling, "function", where(friend)))
                        walk(friend, namespace, False, True)
                continue
            if kind in functions:
                if not in_class and kind in (K.FUNCTION_DECL, K.FUNCTION_TEMPLATE) and not child.spelling.startswith("operator"):
                    scope.append(Declaration(namespace, child.spelling, "function", where(child)))
                walk(child, namespace, in_class, True)
                continue
            at_namespace_scope = child.semantic_parent is not None and child.semantic_parent.kind in (K.NAMESPACE, K.TRANSLATION_UNIT)
            if not in_class and at_namespace_scope and kinds.get(kind) and child.spelling:
                scope.append(Declaration(namespace, child.spelling, kinds[kind], where(child)))
            if kind in (K.CLASS_DECL, K.STRUCT_DECL, K.CLASS_TEMPLATE, K.UNION_DECL, K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION):
                walk(child, namespace, True, False)
            elif kind == K.LINKAGE_SPEC:
                walk(child, namespace, in_class, in_function)

    walk(tu.cursor, (), False, False)
    return scope, local


def conflicts(scope: list[Declaration], local: list[tuple[Declaration, str]]) -> list[tuple[str, str]]:
    """(key, message) per conflict; the key is what names.yml declares."""
    found: list[tuple[str, str]] = []
    by_place: dict[tuple[tuple[str, ...], str], dict[str, Declaration]] = defaultdict(dict)
    for d in scope:
        by_place[(d.namespace, d.name)].setdefault(d.kind, d)
    # Two kinds under one name in one namespace.
    for (namespace, name), kinds in sorted(by_place.items()):
        if len(kinds) < 2:
            continue
        decls = sorted(kinds.values(), key=lambda d: d.kind)
        both_public = all(d.public for d in decls)
        verdict = ("two public names: a question of design for the user (S52), declared in names.yml"
                   if both_public else "rename the internal one (S52)")
        listing = "; ".join(f"{d.kind} at {d.where}" for d in decls)
        found.append((f"kinds {decls[0].qualified}", f"{decls[0].qualified}: {listing} — {verdict}"))
    # Hiding: a local name equal to a variable of an enclosing namespace (MSVC's C4459; a local that
    # hides a type is legal and silent on every compiler of the CI: not reported).
    hideable = defaultdict(list)
    for d in scope:
        if d.kind == "variable":
            hideable[d.name].append(d)
    seen = set()
    for decl, kind in local:
        for outer in hideable.get(decl.name, ()):
            if decl.namespace[: len(outer.namespace)] != outer.namespace:
                continue  # not an enclosing namespace: nothing hidden
            key = f"hides {outer.qualified} at {decl.where}"
            if key in seen:
                continue
            seen.add(key)
            found.append((key, f"the {kind} {decl.name} at {decl.where} hides the {outer.kind} {outer.qualified} "
                               f"({outer.where}): rename the {kind} (S52; MSVC C4459)"))
    return found


def declared() -> set[str]:
    """The conflicts the user decided to keep: `- key  # decision`, one per line."""
    if not DECLARED.exists():
        return set()
    keys = set()
    for line in DECLARED.read_text().splitlines():
        m = re.match(r"\s*-\s*\"?(.+?)\"?\s*(#.*)?$", line)
        if m:
            keys.add(m.group(1).strip())
    return keys


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--list", action="store_true", help="every conflict, the declared ones included")
    args = ap.parse_args(argv)
    from clang import cindex  # the pinned libclang of the script's metadata

    with tempfile.TemporaryDirectory() as tmp:
        generated = Path(tmp)
        version_header(generated)
        tu = cindex.Index.create().parse(str(UNIT), args=arguments(generated))
    errors = [d for d in tu.diagnostics if d.severity >= cindex.Diagnostic.Error]
    if errors:
        for d in errors[:20]:
            print(f"parse error: {d}", file=sys.stderr)
        return 2
    scope, local = collect(tu, cindex)
    found = conflicts(scope, local)
    accepted = declared()
    unresolved = [(k, m) for k, m in found if k not in accepted]
    shown = found if args.list else unresolved
    for _, message in shown:
        print(message)
    stale = sorted(accepted - {k for k, _ in found})
    for key in stale:
        print(f"names.yml declares a conflict that no longer exists: {key}")
    print(f"{len(scope)} namespace-scope declarations, {len(local)} local names; "
          f"{len(found)} conflicts, {len(found) - len(unresolved)} declared, {len(unresolved)} to resolve")
    return 1 if unresolved or stale else 0


if __name__ == "__main__":
    sys.exit(main())
