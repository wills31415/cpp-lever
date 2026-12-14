#!/usr/bin/env python3
"""Compile-time budget per technical level (charter §4.3, §7.3), measured in instructions.

    compile_budget.py --libraries <build>/lever-libraries.json [--budgets ci/project/compile_budget.yml]
                      [--cxx g++] [--root .] [--toolchain gcc --version 14]

One probe unit per library, `#include <lever/<library>.hpp>`, and a baseline probe that includes
nothing from LEVER. Each probe is compiled with `<cxx> -std=c++23 -fsyntax-only` under
`valgrind --tool=callgrind --trace-children=yes`: the instruction count is exact, identical from
run to run for the same paths and environment (a time or a hardware counter would vary); the
probes are written in `<build>/compile-budget/` and compiled in a fixed environment. Valgrind
prints one `Collected` line per process (the driver and the compiler proper); the count of a probe
is their sum.

Blocking: a library whose probe exceeds the budget of its level, or whose level has no budget, and a
measuring configuration (toolchain, version, architecture) other than the one the budgets were
declared for. The table of all probes and the library's own cost (probe minus baseline) are
printed and appended to $GITHUB_STEP_SUMMARY when it is set.
"""

from __future__ import annotations

import argparse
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
LEVEL = re.compile(r"^L[0-5]$")
CONFIGURATION = ("toolchain", "version", "arch")
BASELINE = "(baseline)"


class BudgetError(Exception):
    pass


@dataclass(frozen=True)
class Budgets:
    configuration: dict[str, str]     # toolchain, version, arch the numbers were measured with
    levels: dict[str, int]            # level L0..L5 → budget in instructions


@dataclass(frozen=True)
class Probe:
    name: str                         # library name, or BASELINE
    level: str                        # "" for the baseline
    count: int


def parse_budgets(text: str, source: str = "compile_budget.yml") -> Budgets:
    """The budget file: flat `key: value` lines (a YAML subset, no YAML library needed), `#`
    comments. Keys: toolchain, version, arch, and L0..L5 with an integer (`_` separators allowed)."""
    configuration: dict[str, str] = {}
    levels: dict[str, int] = {}
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        key, colon, value = (part.strip() for part in line.partition(":"))
        value = value.strip("\"'")
        where = f"{source}:{number}"
        if not colon or not key or not value:
            raise BudgetError(f"{where}: expected `key: value`, got {raw.strip()!r}")
        if key in configuration or key in levels:
            raise BudgetError(f"{where}: duplicate key {key}")
        if key in CONFIGURATION:
            configuration[key] = value
        elif LEVEL.match(key):
            if not re.fullmatch(r"[1-9][0-9_]*", value):
                raise BudgetError(f"{where}: the budget of {key} must be a positive integer, got {value!r}")
            levels[key] = int(value.replace("_", ""))
        else:
            raise BudgetError(f"{where}: unknown key {key} (expected {', '.join(CONFIGURATION)} or L0..L5)")
    missing = [key for key in CONFIGURATION if key not in configuration]
    if missing:
        raise BudgetError(f"{source}: missing {', '.join(missing)} (the configuration the budgets were measured with)")
    return Budgets(configuration, levels)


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
    """One message per library probe above the budget of its level, or with no budget declared."""
    found = []
    for probe in probes:
        if not probe.level:
            continue
        budget = budgets.levels.get(probe.level)
        if budget is None:
            found.append(f"{probe.name} ({probe.level}): no budget declared for level {probe.level} "
                         f"(measured {probe.count:,} instructions; declare one in the budget file)")
        elif probe.count > budget:
            found.append(f"{probe.name} ({probe.level}): {probe.count:,} instructions, "
                         f"budget {budget:,} (+{100 * (probe.count - budget) / budget:.1f} %)")
    return found


def table(probes: list[Probe], budgets: Budgets) -> list[tuple[str, ...]]:
    """Rows: probe, level, instructions, library cost (probe minus baseline), budget, use."""
    baseline = next((p.count for p in probes if p.name == BASELINE), 0)
    rows = []
    for probe in probes:
        budget = budgets.levels.get(probe.level)
        rows.append((probe.name, probe.level or "-", f"{probe.count:,}",
                     f"{probe.count - baseline:,}" if probe.level else "-",
                     f"{budget:,}" if budget else "-",
                     f"{100 * probe.count / budget:.0f} %" if budget else "-"))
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
    if data.get("generated"):
        include_dirs.append((args.libraries.parent / data["generated"]).resolve())
    units = [(BASELINE, "", "int main() {}\n")]
    units += [(d["name"], d["level"], f"#include <lever/{d['name']}.hpp>\nint main() {{}}\n")
              for d in sorted(data["libraries"], key=lambda d: d["name"])]

    probes = []
    directory = args.libraries.parent.resolve() / "compile-budget"     # fixed path, in the build tree
    directory.mkdir(exist_ok=True)
    for name, level, text in units:
        source = directory / f"probe_{name.strip('()')}.cpp"
        source.write_text(text, encoding="utf-8")
        try:
            probes.append(Probe(name, level, measure(args.cxx, source, include_dirs)))
        except BudgetError as error:
            print(error)
            return 1

    failures = over_budget(probes, budgets)
    for failure in failures:
        print(f"over budget: {failure}")
    rows = table(probes, budgets)
    header = ("Probe", "Level", "Instructions", "Library cost", "Budget", "Use")
    print(f"Compile budget ({args.cxx} {' '.join(FLAGS)}): {len(failures)} failure(s), "
          f"{len(probes) - 1} library probe(s).")
    widths = [max(len(row[i]) for row in [header, *rows]) for i in range(len(header))]
    for row in [header, *rows]:
        print("  " + "  ".join(cell.rjust(width) if i >= 2 else cell.ljust(width)
                               for i, (cell, width) in enumerate(zip(row, widths))))
    if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(summary, "a", encoding="utf-8") as out:
            out.write(f"### Compile budget\n\n{len(failures)} failure(s). Instructions of "
                      f"`{args.cxx} {' '.join(FLAGS)}` per probe (valgrind callgrind); library cost = "
                      f"probe minus baseline, for information.\n\n")
            out.writelines(f"- {failure}\n" for failure in failures)
            out.write("\n| " + " | ".join(header) + " |\n|---|---|--:|--:|--:|--:|\n")
            out.writelines("| " + " | ".join(row) + " |\n" for row in rows)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
