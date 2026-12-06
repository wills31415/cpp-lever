#!/usr/bin/env python3
"""The double rule (charter §5.1), checked on the include graph of include/lever/.

    double_rule.py --domains <build>/lever-domains.json [--root .]

The domains' metadata (name, level N0..N5, stratum, DEPENDS) come from CMake, the single source:
lever_finalize() writes lever-domains.json at configure time. Rules, for an include from a header
of domain A into a header of domain B ≠ A:

1. Strata M0 < … < M7 < P0 < … < P3: B is never of a higher stratum than A; within one stratum, B
   is in the DEPENDS of A, and the declared dependencies have no cycle. Domains outside the strata
   (`none`, the core, and `substrate`) may be included by anyone; they include only `none` domains,
   and `substrate` ones too for a `substrate` domain; between two domains of the same class
   (`none` or `substrate`), B is in the DEPENDS of A, as within a stratum.
2. N1 and N2 ignore each other.
3. N1, N4 and N5 include no N3 header, except a named specialization: the include line carries the
   comment `// lever: specialization`.
4. Every header belongs to exactly one declared domain: include/lever/<name>.hpp and everything
   under include/lever/<name>/ belong to <name> (generated headers likewise).
5. The include graph of the headers has no cycle (charter §7.3: "double rule and cycles", blocking).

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

STRATA = [f"M{i}" for i in range(8)] + [f"P{i}" for i in range(4)]
OUTSIDE = {"none": "N0", "substrate": "N2"}   # stratum outside the strata → its level
SPECIALIZATION = re.compile(r"//\s*lever:\s*specialization\b")


@dataclass(frozen=True)
class Domain:
    name: str
    level: str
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


def owner(logical: str) -> str:
    """The domain owning `lever/<name>.hpp` or `lever/<name>/…`; "" outside lever/."""
    parts = logical.split("/")
    if len(parts) < 2 or parts[0] != "lever":
        return ""
    return parts[1].removesuffix(".hpp") if len(parts) == 2 else parts[1]


def stratum_rule(a: Domain, b: Domain) -> str | None:
    """Rule 1 for an include (or a dependency) from A to B ≠ A; None when allowed."""
    if a.stratum == b.stratum:
        if b.name in a.depends:
            return None
        return f"{a.name} includes {b.name} of the same stratum ({a.stratum}) without declaring it in DEPENDS"
    if b.stratum in OUTSIDE:
        if a.stratum not in OUTSIDE or b.stratum == "none":
            return None
        return f"{a.name} (core, outside the strata) includes the substrate domain {b.name}"
    if a.stratum in OUTSIDE:
        return f"{a.name} ({a.stratum}, outside the strata) includes {b.name} of stratum {b.stratum}"
    if STRATA.index(b.stratum) > STRATA.index(a.stratum):
        return f"{a.name} ({a.stratum}) includes {b.name} of the higher stratum {b.stratum}"
    return None


def levels_rule(a: Domain, b: Domain) -> str | None:
    """Rule 2: N1 and N2 ignore each other."""
    if {a.level, b.level} == {"N1", "N2"}:
        return f"{a.name} ({a.level}) includes {b.name} ({b.level}): N1 and N2 ignore each other"
    return None


def realization_rule(a: Domain, b: Domain, line: str) -> str | None:
    """Rule 3: N1, N4, N5 include no N3 header except through a named specialization."""
    if a.level in ("N1", "N4", "N5") and b.level == "N3" and not SPECIALIZATION.search(line):
        return (f"{a.name} ({a.level}) includes {b.name} (N3) outside a named specialization "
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
    def __init__(self, domains_file: Path, root: Path):
        self.root = root.resolve()
        data = json.loads(domains_file.read_text(encoding="utf-8"))
        self.domains = {d["name"]: Domain(d["name"], d["level"], d["stratum"], tuple(d["depends"]),
                                          d["declared"]) for d in data["domains"]}
        self.include_dirs = (self.root / "include",)
        if data.get("generated"):
            generated = (domains_file.parent / data["generated"]).resolve()
            if generated.is_dir():
                self.include_dirs += (generated,)
        self.violations: list[Violation] = []
        self.headers: dict[Path, str] = {}            # header → logical path lever/…
        self.header_graph: dict[str, set[str]] = {}
        self.domain_graph: dict[str, set[str]] = {name: set() for name in self.domains}

    def show(self, path: Path) -> str:
        try:
            return path.relative_to(self.root).as_posix()
        except ValueError:
            return path.as_posix()

    def report(self, path: str, line: int, rule: int, message: str) -> None:
        self.violations.append(Violation(path, line, rule, message))

    def declaration(self, domain: Domain) -> tuple[str, int]:
        source = self.root / domain.declared
        pattern = re.compile(rf"lever_add_library\(\s*{re.escape(domain.name)}\b")
        if source.is_file():
            for number, text in enumerate(source.read_text(encoding="utf-8").splitlines(), 1):
                if pattern.search(text):
                    return domain.declared, number
        return domain.declared, 1

    def check_metadata(self) -> None:
        for domain in self.domains.values():
            path, line = self.declaration(domain)
            expected = OUTSIDE.get(domain.stratum)
            if expected and domain.level != expected:
                self.report(path, line, 1, f"{domain.name}: stratum {domain.stratum} requires level {expected}, "
                                           f"not {domain.level}")
            if not expected and domain.level in OUTSIDE.values():
                self.report(path, line, 1, f"{domain.name}: level {domain.level} is outside the strata, "
                                           f"not in stratum {domain.stratum}")
            for name in domain.depends:
                target = self.domains.get(name)
                if target is None:
                    self.report(path, line, 1, f"{domain.name} depends on {name}, which is not a declared domain")
                    continue
                for rule, message in ((1, stratum_rule(domain, target)), (2, levels_rule(domain, target))):
                    if message and name != domain.name:
                        self.report(path, line, rule, f"DEPENDS: {message}")
        graph = {d.name: {n for n in d.depends if n in self.domains} for d in self.domains.values()}
        for cycle in cycles(graph):
            path, line = self.declaration(self.domains[cycle[0]])
            self.report(path, line, 1, "the declared dependencies have a cycle: " + " → ".join(cycle + cycle[:1]))

    def collect_headers(self) -> None:
        for include_dir in self.include_dirs:
            for header in sorted((include_dir / "lever").rglob("*.hpp")):
                logical = header.relative_to(include_dir).as_posix()
                self.headers[header.resolve()] = logical
                self.header_graph.setdefault(logical, set())
                if owner(logical) not in self.domains:
                    self.report(self.show(header), 1, 4, f"{logical} belongs to no declared domain "
                                                         f"(lever_add_library({owner(logical)} …))")

    def logical(self, header: Path, relative: str) -> str:
        target = Path(os.path.normpath(header.parent / relative))
        for include_dir in self.include_dirs:
            if target.is_relative_to(include_dir):
                return target.relative_to(include_dir).as_posix()
        return ""

    def check_includes(self) -> None:
        for header, logical in self.headers.items():
            source = self.domains.get(owner(logical))
            for directive in include_directives(header):
                target_logical = directive.library or self.logical(header, directive.relative)
                if not target_logical.startswith("lever/"):
                    continue
                resolved = resolve(header, directive, self.include_dirs)
                if resolved in self.headers:
                    self.header_graph[logical].add(self.headers[resolved])
                where = (self.show(header), directive.line)
                target = self.domains.get(owner(target_logical))
                if target is None:
                    self.report(*where, 4, f"includes {target_logical}, which belongs to no declared domain")
                    continue
                if source is None or source.name == target.name:
                    continue
                self.domain_graph[source.name].add(target.name)
                for rule, message in ((1, stratum_rule(source, target)), (2, levels_rule(source, target)),
                                      (3, realization_rule(source, target, directive.text))):
                    if message:
                        self.report(*where, rule, message)

    def run(self) -> list[Violation]:
        self.check_metadata()
        self.collect_headers()
        self.check_includes()
        self.check_header_cycles()
        self.violations.sort()
        return self.violations

    def check_header_cycles(self) -> None:
        """Charter §7.3: the Architecture job blocks on cycles of the include graph too (rule 5)."""
        paths = {logical: header for header, logical in self.headers.items()}
        for cycle in cycles(self.header_graph):
            self.report(self.show(paths[cycle[0]]), 1, 5, "include cycle: " + " → ".join(cycle + cycle[:1]))

    def indicators(self) -> list[tuple[str, str]]:
        header_components = components(self.header_graph)
        header_cycles = cycles(self.header_graph)
        per_domain = {name: 0 for name in self.domains}
        for logical in self.headers.values():
            if owner(logical) in per_domain:
                per_domain[owner(logical)] += 1
        rows = [
            ("Depth of the domain graph", str(depth(self.domain_graph))),
            ("Strongly connected components of the header graph",
             f"{len(header_components)} for {len(self.header_graph)} headers"),
        ]
        rows += [("Header cycle", " → ".join(c + c[:1])) for c in header_cycles]
        rows += [(f"Headers of {name}", str(count)) for name, count in sorted(per_domain.items())]
        rows.append(("Include usage rate", "not measured yet (needs compiler tooling)"))
        return rows


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--domains", type=Path, required=True, help="lever-domains.json written by CMake")
    parser.add_argument("--root", type=Path, default=Path("."), help="repository root")
    args = parser.parse_args(argv)
    checker = Checker(args.domains, args.root)
    violations = checker.run()
    for violation in violations:
        print(violation)
    print(f"Double rule: {len(violations)} violation(s), {len(checker.domains)} domain(s), "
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
