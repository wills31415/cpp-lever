#!/usr/bin/env python3
"""Compile-time budget of each library (charter §4.3, §7.3; design/decisions.md S66), in instructions.

    compile_budget.py --libraries <build>/lever-libraries.json [--budgets ci/project/compile_budget.yml]
                      [--cxx g++] [--root .] [--toolchain gcc --version 14] [--write]

One probe unit per library, `#include <lever/<library>>`, and a baseline probe that includes
nothing from LEVER. Each probe is compiled with `<cxx> -std=c++23 -fsyntax-only` under
`valgrind --tool=callgrind --trace-children=yes`: the instruction count is exact, identical from
run to run for the same paths and environment (a time or a hardware counter would vary); the
probes are written in `<build>/compile-budget/` and compiled in a fixed environment. Valgrind
prints one `Collected` line per process (the driver and the compiler proper); the count of a probe
is their sum.

Blocking: a library whose probe exceeds its budget or that has none, a budget declared for what is
no library, and a measuring configuration (toolchain, version, architecture) other than the one the
budgets were declared for. The table of all probes and the library's own cost (probe minus
baseline) are printed and appended to $GITHUB_STEP_SUMMARY when it is set.

A budget is twice the probe of its library when it was declared or last raised, rounded to two
digits: a library grows freely until it doubles. `--write` declares the budget of a library that has
none and raises the budget of one that exceeds it, each with its date and its probe: the raise
shows in the diff of the budget file (a budget never bends an interface: it is raised).
"""

from __future__ import annotations

import argparse
import datetime
import json
import os
import platform
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

FLAGS = ("-std=c++23", "-fsyntax-only")
COLLECTED = re.compile(r"^==\d+==\s+Collected\s*:\s*(\d+)\s*$", re.MULTILINE)
NAME = re.compile(r"^[a-z][a-z0-9_]*$")
CONFIGURATION = ("toolchain", "version", "arch")
SECTION = "budgets"
BASELINE = "(baseline)"


class BudgetError(Exception):
    pass


@dataclass(frozen=True)
class Budgets:
    configuration: dict[str, str]     # toolchain, version, arch the numbers were measured with
    libraries: dict[str, int]         # library → budget in instructions


@dataclass(frozen=True)
class Probe:
    name: str                         # library name, or BASELINE
    count: int


def parse_budgets(text: str, source: str = "compile_budget.yml") -> Budgets:
    """The budget file (a YAML subset, no YAML library needed): `#` comments, the flat lines
    `toolchain`, `version` and `arch`, then the section `budgets:` with one indented line per library,
    `<library>: <integer>` (`_` separators allowed)."""
    configuration: dict[str, str] = {}
    libraries: dict[str, int] = {}
    section = False
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.split("#", 1)[0].rstrip()
        if not line.strip():
            continue
        key, colon, value = (part.strip() for part in line.partition(":"))
        value = value.strip("\"'")
        where = f"{source}:{number}"
        if line[0] not in " \t":
            section = key == SECTION and bool(colon) and not value
            if section:
                continue
            if not colon or not key or not value:
                raise BudgetError(f"{where}: expected `key: value`, got {raw.strip()!r}")
            if key not in CONFIGURATION:
                raise BudgetError(f"{where}: unknown key {key} (expected {', '.join(CONFIGURATION)} or {SECTION})")
            if key in configuration:
                raise BudgetError(f"{where}: duplicate key {key}")
            configuration[key] = value
        elif not section:
            raise BudgetError(f"{where}: an indented line outside the section `{SECTION}:`: {raw.strip()!r}")
        elif not colon or not NAME.match(key):
            raise BudgetError(f"{where}: expected `<library>: <budget>`, got {raw.strip()!r}")
        elif key in libraries:
            raise BudgetError(f"{where}: duplicate budget for {key}")
        elif not re.fullmatch(r"[1-9][0-9_]*", value):
            raise BudgetError(f"{where}: the budget of {key} must be a positive integer, got {value!r}")
        else:
            libraries[key] = int(value.replace("_", ""))
    missing = [key for key in CONFIGURATION if key not in configuration]
    if missing:
        raise BudgetError(f"{source}: missing {', '.join(missing)} (the configuration the budgets were measured with)")
    return Budgets(configuration, libraries)


def proposed(count: int) -> int:
    """The budget declared for a probe: twice the probe, rounded to two digits."""
    target = 2 * count
    unit = 10 ** max(len(str(target)) - 2, 0)
    return (target + unit // 2) // unit * unit


def written(text: str, probes: list[Probe], today: str) -> tuple[str, list[str]]:
    """The budget file with the section `budgets:` written for these probes, and what changed: a
    library within its budget keeps its line; one without a budget, or above it, gets twice its probe
    with the date and the probe; a budget of what is no library goes."""
    budgets = parse_budgets(text)
    lines = text.splitlines()
    start = next((i for i, raw in enumerate(lines) if raw.split("#", 1)[0].rstrip() == f"{SECTION}:"), None)
    if start is None:
        lines += ["", f"{SECTION}:"]
        start = len(lines) - 1
    end = next((i for i in range(start + 1, len(lines)) if lines[i][:1] not in (" ", "\t")), len(lines))   # its indented lines
    kept = {raw.split(":", 1)[0].strip(): raw for raw in lines[start + 1:end] if raw.split("#", 1)[0].strip()}
    names = sorted(probe.name for probe in probes if probe.name != BASELINE)
    width = max((len(name) for name in names), default=0) + 1
    section, changes = [], [f"{name}: budget removed (no such library)" for name in sorted(set(kept) - set(names))]
    for probe in sorted((p for p in probes if p.name != BASELINE), key=lambda p: p.name):
        budget = budgets.libraries.get(probe.name)
        if budget is not None and probe.count <= budget:
            section.append(kept[probe.name])
            continue
        new = proposed(probe.count)
        section.append(f"  {probe.name + ':':<{width}} {new:>13_}   # {today}, probe {probe.count / 1e6:.1f} M")
        changes.append(f"{probe.name}: budget {new:,}" + (f" (was {budget:,})" if budget else " (declared)")
                       + f", probe {probe.count:,}")
    return "\n".join(lines[:start + 1] + section + lines[end:]) + "\n", changes


def collected(output: str) -> int:
    """Sum of the `Collected` lines of a callgrind run (one per traced process)."""
    counts = [int(n) for n in COLLECTED.findall(output)]
    if not counts:
        raise BudgetError("valgrind printed no `Collected` line")
    return sum(counts)


def configuration_mismatch(budgets: Budgets, actual: dict[str, str]) -> list[str]:
    """The keys where the measuring configuration differs from the declared one."""
    return [f"{key}: declared {budgets.configuration[key]}, measured on {actual[key]}"
            for key in CONFIGURATION if actual.get(key) and actual[key] != budgets.configuration[key]]


def over_budget(probes: list[Probe], budgets: Budgets) -> list[str]:
    """One message per library probe above its budget or without one, and per budget of no library."""
    found = []
    for probe in probes:
        if probe.name == BASELINE:
            continue
        budget = budgets.libraries.get(probe.name)
        if budget is None:
            found.append(f"{probe.name}: no budget declared (measured {probe.count:,} instructions; "
                         f"--write declares twice the probe)")
        elif probe.count > budget:
            found.append(f"{probe.name}: {probe.count:,} instructions, budget {budget:,} "
                         f"(+{100 * (probe.count - budget) / budget:.1f} %); if the growth is wanted, --write raises it")
    measured = {probe.name for probe in probes}
    found += [f"{name}: a budget is declared for what is no library (--write removes it)"
              for name in sorted(set(budgets.libraries) - measured)]
    return found


def table(probes: list[Probe], budgets: Budgets) -> list[tuple[str, ...]]:
    """Rows: probe, instructions, library cost (probe minus baseline), budget, use."""
    baseline = next((p.count for p in probes if p.name == BASELINE), 0)
    rows = []
    for probe in probes:
        budget = budgets.libraries.get(probe.name)
        library = probe.name != BASELINE
        rows.append((probe.name, f"{probe.count:,}", f"{probe.count - baseline:,}" if library else "-",
                     f"{budget:,}" if budget else "-", f"{100 * probe.count / budget:.0f} %" if budget else "-"))
    return rows


def measure(cxx: str, source: Path, include_dirs: list[Path]) -> int:
    command = ["valgrind", "--tool=callgrind", "--trace-children=yes", "--callgrind-out-file=/dev/null",
               cxx, *FLAGS, *(f"-I{d}" for d in include_dirs), str(source)]
    # A fixed environment and fixed paths: the count depends on them (slightly), not on the caller.
    environment = {"PATH": os.environ.get("PATH", "/usr/bin:/bin"), "LC_ALL": "C"}
    result = subprocess.run(command, capture_output=True, text=True, env=environment, cwd=source.parent)
    if result.returncode != 0:
        raise BudgetError(f"probe {source.name} failed (exit {result.returncode}):\n{result.stderr}")
    return collected(result.stderr)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--libraries", type=Path, required=True, help="lever-libraries.json written by CMake")
    parser.add_argument("--budgets", type=Path, default=Path(__file__).with_name("compile_budget.yml"))
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"), help="compiler (default: $CXX)")
    parser.add_argument("--root", type=Path, default=Path("."), help="repository root")
    parser.add_argument("--toolchain", default=os.environ.get("TOOLCHAIN", ""), help="default: $TOOLCHAIN")
    parser.add_argument("--version", default=os.environ.get("VERSION", ""), help="default: $VERSION")
    parser.add_argument("--write", action="store_true",
                        help="declare the missing budgets and raise the exceeded ones (twice the probe), then stop")
    args = parser.parse_args(argv)

    try:
        budgets = parse_budgets(args.budgets.read_text(encoding="utf-8"), args.budgets.as_posix())
    except BudgetError as error:
        print(error)
        return 1
    actual = {"toolchain": args.toolchain, "version": args.version, "arch": platform.machine()}
    if mismatch := configuration_mismatch(budgets, actual):
        print("The budgets were declared for another configuration; measure again and update "
              f"{args.budgets.as_posix()}:\n  " + "\n  ".join(mismatch))
        return 1
    unchecked = [key for key in CONFIGURATION if not actual[key]]
    if unchecked:
        print(f"Note: {', '.join(unchecked)} not given; the configuration is not checked against the budgets.")

    data = json.loads(args.libraries.read_text(encoding="utf-8"))
    include_dirs = [(args.root / "include").resolve()]
    units = [(BASELINE, "int main() {}\n")]
    units += [(d["name"], f"#include <lever/{d['name']}>\nint main() {{}}\n")
              for d in sorted(data["libraries"], key=lambda d: d["name"])]

    probes = []
    directory = args.libraries.parent.resolve() / "compile-budget"     # fixed path, in the build tree
    directory.mkdir(exist_ok=True)
    for name, text in units:
        source = directory / f"probe_{name.strip('()')}.cpp"
        source.write_text(text, encoding="utf-8")
        try:
            probes.append(Probe(name, measure(args.cxx, source, include_dirs)))
        except BudgetError as error:
            print(error)
            return 1

    if args.write:
        text, changes = written(args.budgets.read_text(encoding="utf-8"), probes, datetime.date.today().isoformat())
        args.budgets.write_text(text, encoding="utf-8")
        for change in changes:
            print(f"budget written: {change}")
        print(f"{len(changes)} budget(s) written in {args.budgets.as_posix()}.")
        return 0

    failures = over_budget(probes, budgets)
    for failure in failures:
        print(f"over budget: {failure}")
    rows = table(probes, budgets)
    header = ("Probe", "Instructions", "Library cost", "Budget", "Use")
    print(f"Compile budget ({args.cxx} {' '.join(FLAGS)}): {len(failures)} failure(s), "
          f"{len(probes) - 1} library probe(s).")
    widths = [max(len(row[i]) for row in [header, *rows]) for i in range(len(header))]
    for row in [header, *rows]:
        print("  " + "  ".join(cell.rjust(width) if i >= 1 else cell.ljust(width)
                               for i, (cell, width) in enumerate(zip(row, widths))))
    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as out:
            out.write(f"### Compile budget\n\n{len(failures)} failure(s). Instructions of "
                      f"`{args.cxx} {' '.join(FLAGS)}` per probe (valgrind callgrind); library cost = "
                      f"probe minus baseline, for information.\n\n")
            out.writelines(f"- {failure}\n" for failure in failures)
            out.write("\n| " + " | ".join(header) + " |\n|---|--:|--:|--:|--:|\n")
            out.writelines("| " + " | ".join(row) + " |\n" for row in rows)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
