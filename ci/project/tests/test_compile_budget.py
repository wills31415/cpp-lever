"""The compile budget (charter §4.3, §7.3; design/decisions.md S66): parsing, summing callgrind
output, comparison, and the writing of the budgets."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "ci" / "project"))
from compile_budget import (BASELINE, BudgetError, Budgets, Probe, collected,  # noqa: E402
                            configuration_mismatch, over_budget, parse_budgets, proposed, table, written)

HEADER = "toolchain: gcc\nversion: \"14\"\narch: x86_64\n"


class Parse(unittest.TestCase):
    def test_libraries_and_configuration(self):
        budgets = parse_budgets(HEADER + "# comment\n\nbudgets:\n  core: 260_000_000  # 2026-12-14\n  version: 5000\n")
        self.assertEqual(budgets.configuration, {"toolchain": "gcc", "version": "14", "arch": "x86_64"})
        self.assertEqual(budgets.libraries, {"core": 260_000_000, "version": 5000})      # a library named as a key

    def test_repository_file(self):
        budgets = parse_budgets((ROOT / "ci" / "project" / "compile_budget.yml").read_text(encoding="utf-8"))
        libraries = {path.parent.name for path in (ROOT / "include" / "lever" / "notions").glob("*/CMakeLists.txt")}
        self.assertEqual(set(budgets.libraries), libraries)

    def test_errors(self):
        section = HEADER + "budgets:\n"
        for text in (section + "  Core: 1\n", section + "  core: -1\n", section + "  core: 1.5\n", section + "  core\n",
                     section + "  core: 1\n  core: 2\n", HEADER + "budget: 3\n", HEADER + "  core: 1\n",
                     "toolchain: gcc\nbudgets:\n  core: 1\n", HEADER + HEADER):
            with self.subTest(text=text), self.assertRaises(BudgetError):
                parse_budgets(text)


class Collected(unittest.TestCase):
    def test_sum_of_processes(self):
        output = ("==7== Callgrind, a call-graph generating cache profiler\n"
                  "==7== Events    : Ir\n==7== Collected : 1234567\n==7== \n==7== I   refs:      1,234,567\n"
                  "==8== Events    : Ir\n==8== Collected : 122789106\n==8== I   refs:      122,789,106\n")
        self.assertEqual(collected(output), 124_023_673)

    def test_no_line(self):
        with self.assertRaises(BudgetError):
            collected("==7== I   refs: 12\n")


class Compare(unittest.TestCase):
    budgets = Budgets({"toolchain": "gcc", "version": "14", "arch": "x86_64"}, {"core": 100, "order": 200})

    def test_within_and_over(self):
        probes = [Probe(BASELINE, 500), Probe("core", 100), Probe("order", 201)]
        self.assertEqual(over_budget(probes, self.budgets),
                         ["order: 201 instructions, budget 200 (+0.5 %); if the growth is wanted, --write raises it"])

    def test_library_without_budget_and_budget_without_library(self):
        found = over_budget([Probe("core", 7), Probe("integer", 7)], self.budgets)
        self.assertEqual(len(found), 2)
        self.assertIn("integer: no budget declared", found[0])
        self.assertIn("order: a budget is declared for what is no library", found[1])

    def test_configuration(self):
        actual = {"toolchain": "gcc", "version": "16", "arch": "x86_64"}
        self.assertEqual(configuration_mismatch(self.budgets, actual), ["version: declared 14, measured on 16"])
        self.assertEqual(configuration_mismatch(self.budgets, {"toolchain": "", "version": "", "arch": "x86_64"}), [])

    def test_table_subtracts_baseline(self):
        rows = table([Probe(BASELINE, 40), Probe("core", 90)], self.budgets)
        self.assertEqual(rows, [(BASELINE, "40", "-", "-", "-"), ("core", "90", "50", "100", "90 %")])


class Write(unittest.TestCase):
    def test_twice_the_probe_rounded_to_two_digits(self):
        self.assertEqual(proposed(140_521_372), 280_000_000)
        self.assertEqual(proposed(367_828_642), 740_000_000)
        self.assertEqual(proposed(1_699_830_586), 3_400_000_000)
        self.assertEqual(proposed(19_463_492), 39_000_000)
        self.assertEqual(proposed(7), 14)

    def test_declares_raises_keeps_and_removes(self):
        text = (HEADER + "\nbudgets:\n  core:  720_000_000   # 2026-12-01, probe 359.7 M\n"
                         "  ghost: 5\n  sets:  300   # old\n\n# notes kept\n")
        probes = [Probe(BASELINE, 19), Probe("core", 400_000_000), Probe("sets", 301), Probe("linear", 364_000_000)]
        new, changes = written(text, probes, "2026-12-14")
        self.assertEqual(new, HEADER + "\nbudgets:\n  core:  720_000_000   # 2026-12-01, probe 359.7 M\n"      # within: kept
                                       "  linear:   730_000_000   # 2026-12-14, probe 364.0 M\n"
                                       "  sets:             600   # 2026-12-14, probe 0.0 M\n\n# notes kept\n")
        self.assertEqual(changes, ["ghost: budget removed (no such library)",
                                   "linear: budget 730,000,000 (declared), probe 364,000,000",
                                   "sets: budget 600 (was 300), probe 301"])
        self.assertEqual(written(new, probes, "2026-12-15"), (new, []))                # written once: nothing more
        self.assertEqual(over_budget(probes, parse_budgets(new)), [])

    def test_a_file_without_the_section(self):
        new, changes = written(HEADER, [Probe("core", 50)], "2026-12-14")
        self.assertEqual(new, HEADER + "\nbudgets:\n  core:           100   # 2026-12-14, probe 0.0 M\n")
        self.assertEqual(len(changes), 1)


if __name__ == "__main__":
    unittest.main()
