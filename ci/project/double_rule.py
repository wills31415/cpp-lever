#!/usr/bin/env python3
"""The double rule (charter §5.1), checked on the include graph of include/lever/.

    double_rule.py --libraries <build>/lever-libraries.json [--root .] [--write]

The libraries' metadata (name, stratum, the GENERIC mark, DEPENDS) come from CMake, the single
source: lever_finalize() writes lever-libraries.json at configure time. Rules, for an include from a
header of library A into a header of library B ≠ A:

1. Strata M0 < … < M5 < P0 < … < P3: B is never of a higher stratum than A (M5 holds the branches,
   with no order among them: design/decisions.md S65). Libraries outside the
   strata (`none`, the core, and `substrate`) may be included by anyone; they include only `none`
   libraries, and `substrate` ones too for a `substrate` library.
2. The theories (the strata M0 and M1) include no library of the substrate: axioms do not depend on
   the machine, and what a theory includes nearly every library pays.
3. A GENERIC library names no concrete type of numbers: it includes no library of the strata that
   is not GENERIC, except a named specialization — the include line carries the comment
   `// lever: specialization`. The mark is for the libraries of the strata (design/decisions.md S66).
4. Every header belongs to exactly one declared library: its public header include/lever/<name>
   (without extension) and its notions, everything under include/lever/notions/<name>/.
5. The include graph of the headers has no cycle (charter §7.3: "double rule and cycles", blocking).

And the layout of the headers (design/decisions.md S62):

6. No include between quotes: a header names another by `<lever/…>`, a standard one between angle
   brackets. A public header may bear the name of a standard header (`<lever/complex>`); quotes would
   search the directory of the includer first.
7. One public header per library, and nothing else for the user to include: it holds only includes
   of `<lever/…>`, and reaches every notion of its library outside the `detail/` directories.
8. No library is named `notions` (the directory of the notions) or by a file name that Windows
   reserves (`con`, `aux`, `nul`…).
9. An example includes public headers only, as a user does: never `<lever/notions/…>`.

And the dependencies (design/decisions.md S64):

10. Every dependency between libraries is declared, and every declaration is used: B is in the
    DEPENDS of A exactly when a header of A includes a header of B — the core excepted, which every
    library may include and none declares. The declared dependencies have no cycle. `--write`
    writes the DEPENDS of every lever_add_library call from the includes (configure again after it).

And the direct check of what the generic mark promises (design/decisions.md S67):

11. Every GENERIC library has a test with types of a user: `tests/<library>/foreign.cpp`, which
    includes `../support/foreign.hpp` (types written outside the namespace lever, unknown to the
    library) and no concrete library of the strata — the test would prove nothing if a number type
    of LEVER were there to lean on. A generic library with nothing to instantiate is listed with its
    reason in ci/project/foreign_test_exceptions.txt, and an entry that is no longer true is refused.

Every violation is printed as `path:line: rule N: message`; the exit status is 1 if there is one.
Indicators (non-blocking) are printed and appended to $GITHUB_STEP_SUMMARY when it is set.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "adapters" / "cpp"))
from select_tests import include_directives, resolve  # noqa: E402

STRATA = [f"M{i}" for i in range(6)] + [f"P{i}" for i in range(4)]
OUTSIDE = ("none", "substrate")               # outside the strata: the core, then the substrate
THEORIES = ("M0", "M1")
SPECIALIZATION = re.compile(r"//\s*lever:\s*specialization\b")
IMPLICIT = "core"   # every library may include it; none declares it (rule 10)
FOREIGN_TYPES = "../support/foreign.hpp"                      # what a foreign test includes (rule 11)
FOREIGN_EXCEPTIONS = "ci/project/foreign_test_exceptions.txt"
WIDTH = 100         # of the lines that --write writes


@dataclass(frozen=True)
class Library:
    name: str
    generic: bool
    stratum: str
    depends: tuple[str, ...]
    declared: str


class Violation(NamedTuple):
    path: str
    line: int
    rule: int
    message: str

    def __str__(self) -> str:
        return f"{self.path}:{self.line}: rule {self.rule}: {self.message}"


RESERVED = {"notions", "con", "prn", "aux", "nul"} | {f"{port}{i}" for port in ("com", "lpt") for i in range(10)}
PUBLIC_LINE = re.compile(r"\s*(//.*|#\s*pragma\s+once|#\s*include\s*<lever/[^>]+>\s*(//.*)?)?")


def owner(logical: str) -> str:
    """The library owning the public header `lever/<name>` or a notion `lever/notions/<name>/…`; "" otherwise."""
    parts = logical.split("/")
    if len(parts) == 2 and parts[0] == "lever":
        return parts[1]
    if len(parts) >= 4 and parts[:2] == ["lever", "notions"]:
        return parts[2]
    return ""


def public(logical: str) -> bool:
    return logical.count("/") == 1


def stratum_rule(a: Library, b: Library) -> str | None:
    """Rule 1 for an include (or a dependency) from A to B ≠ A; None when allowed."""
    if a.stratum == b.stratum:
        return None
    if b.stratum in OUTSIDE:
        if a.stratum not in OUTSIDE or b.stratum == "none":
            return None
        return f"{a.name} (core, outside the strata) includes the substrate library {b.name}"
    if a.stratum in OUTSIDE:
        return f"{a.name} ({a.stratum}, outside the strata) includes {b.name} of stratum {b.stratum}"
    if STRATA.index(b.stratum) > STRATA.index(a.stratum):
        return f"{a.name} ({a.stratum}) includes {b.name} of the higher stratum {b.stratum}"
    return None


def declared_rule(a: Library, b: Library) -> str | None:
    """Rule 10 for an include from A to B ≠ A: B is declared, unless it is the core."""
    if b.name == IMPLICIT or b.name in a.depends:
        return None
    return f"{a.name} includes {b.name} without declaring it in DEPENDS (double_rule.py --write writes it)"


def theories_rule(a: Library, b: Library) -> str | None:
    """Rule 2: the theories include no library of the substrate."""
    if a.stratum in THEORIES and b.stratum == "substrate":
        return f"{a.name} ({a.stratum}, a theory) includes {b.name} of the substrate"
    return None


def generic_rule(a: Library, b: Library, line: str) -> str | None:
    """Rule 3: a generic library includes no concrete library of the strata except through a named
    specialization."""
    if a.generic and not b.generic and b.stratum not in OUTSIDE and not SPECIALIZATION.search(line):
        return (f"{a.name} (generic) includes {b.name}, which is not, outside a named specialization "
                f"(mark the line `// lever: specialization`)")
    return None


def components(graph: dict[str, set[str]]) -> list[list[str]]:
    """Strongly connected components (Tarjan, iterative), in reverse topological order."""
    index: dict[str, int] = {}
    low: dict[str, int] = {}
    stack: list[str] = []
    on_stack: set[str] = set()
    result: list[list[str]] = []
    for root in sorted(graph):
        if root in index:
            continue
        work = [(root, iter(sorted(graph[root])))]
        index[root] = low[root] = len(index)
        stack.append(root)
        on_stack.add(root)
        while work:
            node, successors = work[-1]
            for nxt in successors:
                if nxt not in index:
                    index[nxt] = low[nxt] = len(index)
                    stack.append(nxt)
                    on_stack.add(nxt)
                    work.append((nxt, iter(sorted(graph[nxt]))))
                    break
                if nxt in on_stack:
                    low[node] = min(low[node], index[nxt])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[node])
                if low[node] == index[node]:
                    component = []
                    while True:
                        member = stack.pop()
                        on_stack.discard(member)
                        component.append(member)
                        if member == node:
                            break
                    result.append(sorted(component))
    return result


def cycles(graph: dict[str, set[str]]) -> list[list[str]]:
    """The components that contain a cycle (several nodes, or one node with a loop)."""
    return [c for c in components(graph) if len(c) > 1 or c[0] in graph[c[0]]]


def depth(graph: dict[str, set[str]]) -> int:
    """Longest chain of the graph, in nodes, on its condensation (a cycle counts once)."""
    longest: dict[int, int] = {}
    component_of: dict[str, int] = {}
    for number, component in enumerate(components(graph)):   # successors come first
        for node in component:
            component_of[node] = number
        below = [longest[component_of[n]] for node in component for n in graph[node]
                 if component_of.get(n, number) != number]
        longest[number] = 1 + max(below, default=0)
    return max(longest.values(), default=0)


class Checker:
    def __init__(self, libraries_file: Path, root: Path):
        self.root = root.resolve()
        data = json.loads(libraries_file.read_text(encoding="utf-8"))
        self.libraries = {d["name"]: Library(d["name"], bool(d["generic"]), d["stratum"], tuple(d["depends"]),
                                          d["declared"]) for d in data["libraries"]}
        self.include_dirs = (self.root / "include",)
        self.violations: list[Violation] = []
        self.headers: dict[Path, str] = {}            # header → logical path lever/…
        self.header_graph: dict[str, set[str]] = {}
        self.library_graph: dict[str, set[str]] = {name: set() for name in self.libraries}

    def show(self, path: Path) -> str:
        try:
            return path.relative_to(self.root).as_posix()
        except ValueError:
            return path.as_posix()

    def report(self, path: str, line: int, rule: int, message: str) -> None:
        self.violations.append(Violation(path, line, rule, message))

    def declaration(self, library: Library) -> tuple[str, int]:
        source = self.root / library.declared
        pattern = re.compile(rf"lever_add_library\(\s*{re.escape(library.name)}\b")
        if source.is_file():
            for number, text in enumerate(source.read_text(encoding="utf-8").splitlines(), 1):
                if pattern.search(text):
                    return library.declared, number
        return library.declared, 1

    def check_metadata(self) -> None:
        for library in self.libraries.values():
            path, line = self.declaration(library)
            if library.name in RESERVED:
                self.report(path, line, 8, f"{library.name} cannot name a library: `notions` is the directory of "
                                           f"the notions, and Windows reserves the others as file names")
            if library.generic and library.stratum in OUTSIDE:
                self.report(path, line, 3, f"{library.name} is outside the strata ({library.stratum}): GENERIC marks "
                                           f"a library of the strata")
            for name in library.depends:
                target = self.libraries.get(name)
                if target is None:
                    self.report(path, line, 10, f"{library.name} depends on {name}, which is not a declared library")
                    continue
                if name == IMPLICIT:
                    self.report(path, line, 10, f"{library.name} declares {IMPLICIT} in DEPENDS: every library may "
                                                f"include it, none declares it")
                    continue
                for rule, message in ((1, stratum_rule(library, target)), (2, theories_rule(library, target))):
                    if message and name != library.name:
                        self.report(path, line, rule, f"DEPENDS: {message}")
        graph = {d.name: {n for n in d.depends if n in self.libraries} for d in self.libraries.values()}
        for cycle in cycles(graph):
            path, line = self.declaration(self.libraries[cycle[0]])
            self.report(path, line, 10, "the declared dependencies have a cycle: " + " → ".join(cycle + cycle[:1]))

    def collect_headers(self) -> None:
        for include_dir in self.include_dirs:
            for header in sorted(p for p in (include_dir / "lever").rglob("*") if p.is_file() and p.name != "CMakeLists.txt"):
                logical = header.relative_to(include_dir).as_posix()
                self.headers[header.resolve()] = logical
                self.header_graph.setdefault(logical, set())
                if owner(logical) not in self.libraries:
                    self.report(self.show(header), 1, 4, f"{logical} belongs to no declared library "
                                                         f"(lever_add_library({owner(logical)} …))")

    def logical(self, header: Path, relative: str) -> str:
        target = Path(os.path.normpath(header.parent / relative))
        for include_dir in self.include_dirs:
            if target.is_relative_to(include_dir):
                return target.relative_to(include_dir).as_posix()
        return ""

    def check_includes(self) -> None:
        for header, logical in self.headers.items():
            source = self.libraries.get(owner(logical))
            for directive in include_directives(header):
                if directive.relative:
                    self.report(self.show(header), directive.line, 6,
                                f'include between quotes, "{directive.relative}": write <lever/…>, or a standard '
                                f"header between angle brackets")
                target_logical = directive.library or self.logical(header, directive.relative)
                if not target_logical.startswith("lever/"):
                    continue
                resolved = resolve(header, directive, self.include_dirs)
                if resolved in self.headers:
                    self.header_graph[logical].add(self.headers[resolved])
                where = (self.show(header), directive.line)
                target = self.libraries.get(owner(target_logical))
                if target is None:
                    self.report(*where, 4, f"includes {target_logical}, which belongs to no declared library")
                    continue
                if source is None or source.name == target.name:
                    continue
                self.library_graph[source.name].add(target.name)
                for rule, message in ((1, stratum_rule(source, target)), (2, theories_rule(source, target)),
                                      (3, generic_rule(source, target, directive.text)),
                                      (10, declared_rule(source, target))):
                    if message:
                        self.report(*where, rule, message)

    def check_declarations(self) -> None:
        """Rule 10, the other way: a declared dependency is included."""
        for library in self.libraries.values():
            for name in library.depends:
                if name in self.libraries and name != IMPLICIT and name not in self.library_graph[library.name]:
                    self.report(*self.declaration(library), 10,
                                f"{library.name} declares {name} in DEPENDS and includes none of its headers "
                                f"(double_rule.py --write removes it)")

    def write_declarations(self) -> list[str]:
        """Writes the DEPENDS of every lever_add_library call from the include graph; the files changed."""
        changed = []
        for library in self.libraries.values():
            source = self.root / library.declared
            text = source.read_text(encoding="utf-8")
            call = re.search(rf"lever_add_library\(\s*({re.escape(library.name)}\b[^)]*)\)", text)
            if call is None:
                raise SystemExit(f"{library.declared}: no lever_add_library({library.name} …) call")
            head = "lever_add_library(" + " ".join(re.split(r"\bDEPENDS\b", call.group(1))[0].split())
            names = sorted(self.library_graph[library.name] - {IMPLICIT})
            lines = [head + "".join(f" {word}" for word in ["DEPENDS", *names] if names)]
            if len(lines[0]) + 1 > WIDTH:                           # the closing parenthesis counts
                lines = [head, "    DEPENDS"]                       # the dependencies on lines of their own
                for name in names:
                    if len(lines[-1]) + 1 + len(name) + 1 > WIDTH:
                        lines.append(" " * 11)
                    lines[-1] += " " + name
            new = text[:call.start()] + "\n".join(lines) + ")" + text[call.end():]
            if new != text:
                source.write_text(new, encoding="utf-8")
                changed.append(library.declared)
        return changed

    def check_public_headers(self) -> None:
        """Rule 7: a public header holds only includes and reaches every notion of its library."""
        paths = {logical: header for header, logical in self.headers.items()}
        for name in self.libraries:
            logical = f"lever/{name}"
            if logical not in paths:
                self.report(*self.declaration(self.libraries[name]), 7,
                            f"{name} has no public header include/lever/{name} (without extension)")
                continue
            for number, text in enumerate(paths[logical].read_text(encoding="utf-8").splitlines(), 1):
                if not PUBLIC_LINE.fullmatch(text):
                    self.report(self.show(paths[logical]), number, 7,
                                f"a public header holds only includes of <lever/…>: `{text.strip()}`")
            reached, pending = {logical}, [logical]
            while pending:
                for target in self.header_graph.get(pending.pop(), ()):
                    if target not in reached:
                        reached.add(target)
                        pending.append(target)
            for notion in sorted(self.header_graph):
                if owner(notion) == name and not public(notion) and "/detail/" not in notion and notion not in reached:
                    self.report(self.show(paths[notion]), 1, 7,
                                f"{notion} is reached by no include of <lever/{name}>: a user could not have it")

    def foreign_exceptions(self) -> dict[str, tuple[int, str]]:
        """The generic libraries declared to have nothing to instantiate: name → (line, reason)."""
        path = self.root / FOREIGN_EXCEPTIONS
        entries: dict[str, tuple[int, str]] = {}
        for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines() if path.is_file() else [], 1):
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            name, _, reason = (part.strip() for part in line.partition(":"))
            if not reason:
                self.report(FOREIGN_EXCEPTIONS, number, 11, f"`{line}`: expected `<library>: <why it has nothing to instantiate>`")
            entries[name] = (number, reason)
        return entries

    def check_foreign_tests(self) -> None:
        """Rule 11: a generic library is tested with types of a user."""
        exceptions = self.foreign_exceptions()
        for name, library in self.libraries.items():
            test = self.root / "tests" / name / "foreign.cpp"
            if name in exceptions:
                number = exceptions[name][0]
                if not library.generic:
                    self.report(FOREIGN_EXCEPTIONS, number, 11, f"{name} is not marked GENERIC: the entry is to remove")
                elif test.is_file():
                    self.report(FOREIGN_EXCEPTIONS, number, 11, f"{name} has its test {self.show(test)}: the entry is to remove")
                continue
            if not library.generic:
                continue
            if not test.is_file():
                self.report(*self.declaration(library), 11,
                            f"{name} is marked GENERIC and has no test with types of a user: tests/{name}/foreign.cpp, "
                            f"which includes \"{FOREIGN_TYPES}\" (or an entry with its reason in {FOREIGN_EXCEPTIONS})")
                continue
            directives = list(include_directives(test))
            if not any(directive.relative == FOREIGN_TYPES for directive in directives):
                self.report(self.show(test), 1, 11, f"the test with types of a user includes \"{FOREIGN_TYPES}\"")
            for directive in directives:
                target = self.libraries.get(owner(directive.library))
                if target is not None and not target.generic and target.stratum not in OUTSIDE:
                    self.report(self.show(test), directive.line, 11,
                                f"a test with types of a user includes <{directive.library}>, of the concrete library "
                                f"{target.name}: it would prove nothing")
        for name, (number, _) in exceptions.items():
            if name not in self.libraries:
                self.report(FOREIGN_EXCEPTIONS, number, 11, f"{name} is not a declared library: the entry is to remove")

    def check_examples(self) -> None:
        """Rule 9: an example includes public headers only."""
        examples = self.root / "examples"
        for source in sorted(examples.rglob("*.cpp")) if examples.is_dir() else []:
            for directive in include_directives(source):
                if directive.library.startswith("lever/notions/"):
                    self.report(self.show(source), directive.line, 9,
                                f"an example includes <{directive.library}>: a user includes the library, "
                                f"<lever/{owner(directive.library)}>")

    def run(self) -> list[Violation]:
        self.check_metadata()
        self.collect_headers()
        self.check_includes()
        self.check_declarations()
        self.check_header_cycles()
        self.check_public_headers()
        self.check_examples()
        self.check_foreign_tests()
        self.violations.sort()
        return self.violations

    def check_header_cycles(self) -> None:
        """Charter §7.3: the Architecture job blocks on cycles of the include graph too (rule 5)."""
        paths = {logical: header for header, logical in self.headers.items()}
        for cycle in cycles(self.header_graph):
            self.report(self.show(paths[cycle[0]]), 1, 5, "include cycle: " + " → ".join(cycle + cycle[:1]))

    def strata_indicators(self) -> list[tuple[str, str]]:
        """For each library of a stratum, its declared stratum beside the highest it includes (charter
        §5.2 item 7: the stratum is that of the library's object, declared; a wide gap is a placement
        to look at, not a fault). The widest gaps first; a library that includes its own stratum's
        height is left out."""
        order = ["none", "substrate", *STRATA]
        rows = []
        for name, library in self.libraries.items():
            if library.stratum in OUTSIDE:
                continue
            highest = max((self.libraries[n].stratum for n in self.library_graph[name]), key=order.index, default="none")
            gap = order.index(library.stratum) - order.index(highest)
            if gap > 0:
                included = {"none": "the core only"}.get(highest, highest)
                rows.append((gap, name, (f"Stratum of {name}", f"declared {library.stratum}, includes at most {included}")))
        return [row for _, _, row in sorted(rows, key=lambda r: (-r[0], r[1]))]

    def indicators(self) -> list[tuple[str, str]]:
        header_components = components(self.header_graph)
        header_cycles = cycles(self.header_graph)
        per_library = {name: 0 for name in self.libraries}
        for logical in self.headers.values():
            if owner(logical) in per_library:
                per_library[owner(logical)] += 1
        rows = [
            ("Depth of the library graph", str(depth(self.library_graph))),
            ("Strongly connected components of the header graph",
             f"{len(header_components)} for {len(self.header_graph)} headers"),
        ]
        rows += [("Header cycle", " → ".join(c + c[:1])) for c in header_cycles]
        rows += [(f"Headers of {name}", str(count)) for name, count in sorted(per_library.items())]
        rows += self.strata_indicators()
        rows.append(("Include usage rate", "not measured yet (needs compiler tooling)"))
        return rows


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--libraries", type=Path, required=True, help="lever-libraries.json written by CMake")
    parser.add_argument("--root", type=Path, default=Path("."), help="repository root")
    parser.add_argument("--write", action="store_true",
                        help="write the DEPENDS of every library from the includes, then stop (configure again)")
    args = parser.parse_args(argv)
    checker = Checker(args.libraries, args.root)
    violations = checker.run()
    if args.write:
        changed = checker.write_declarations()
        for path in changed:
            print(f"DEPENDS written: {path}")
        print(f"{len(changed)} declaration(s) written" + ("; configure again before the check." if changed else "."))
        return 0
    for violation in violations:
        print(violation)
    print(f"Double rule: {len(violations)} violation(s), {len(checker.libraries)} libraries, "
          f"{len(checker.headers)} header(s).")
    rows = checker.indicators()
    print("Indicators (non-blocking):")
    for name, value in rows:
        print(f"  {name}: {value}")
    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as out:
            out.write(f"### Double rule\n\n{len(violations)} violation(s).\n\n| Indicator | Value |\n|---|---|\n")
            out.writelines(f"| {name} | {value} |\n" for name, value in rows)
    return 1 if violations else 0


if __name__ == "__main__":
    sys.exit(main())
