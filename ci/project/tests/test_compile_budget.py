"""The compile budget (charter §4.3, §7.3): parsing, summing callgrind output, comparison."""

import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "ci" / "project"))
from compile_budget import (BASELINE, BudgetError, Budgets, Probe, collected,  # noqa: E402
                            configuration_mismatch, over_budget, parse_budgets, table)

HEADER = "toolchain: gcc\nversion: \"14\"\narch: x86_64\n"


class Parse(unittest.TestCase):
    def test_levels_and_configuration(self):
        budgets = parse_budgets(HEADER + "# comment\n\nL0: 260_000_000  # core\nL3: 5000\n")
        self.assertEqual(budgets.configuration, {"toolchain": "gcc", "version": "14", "arch": "x86_64"})
        self.assertEqual(budgets.levels, {"L0": 260_000_000, "L3": 5000})

    def test_repository_file(self):
        budgets = parse_budgets((ROOT / "ci" / "project" / "compile_budget.yml").read_text())
        self.assertIn("L0", budgets.levels)
        self.assertTrue(set(budgets.levels) <= {f"L{i}" for i in range(6)})

    def test_errors(self):
        for text in (HEADER + "L6: 1\n", HEADER + "L0: -1\n", HEADER + "L0: 1.5\n", HEADER + "L0\n",
                     HEADER + "L0: 1\nL0: 2\n", HEADER + "budget: 3\n", "toolchain: gcc\nL0: 1\n"):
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
    budgets = Budgets({"toolchain": "gcc", "version": "14", "arch": "x86_64"}, {"L0": 100, "L1": 200})

    def test_within_and_over(self):
        probes = [Probe(BASELINE, "", 500), Probe("core", "L0", 100), Probe("order", "L1", 201)]
        self.assertEqual(over_budget(probes, self.budgets), ["order (L1): 201 instructions, budget 200 (+0.5 %)"])

    def test_level_without_budget(self):
        found = over_budget([Probe("integer", "L3", 7)], self.budgets)
        self.assertEqual(len(found), 1)
        self.assertIn("no budget declared for level L3", found[0])

    def test_configuration(self):
        actual = {"toolchain": "gcc", "version": "16", "arch": "x86_64"}
        self.assertEqual(configuration_mismatch(self.budgets, actual), ["version: declared 14, measured on 16"])
        self.assertEqual(configuration_mismatch(self.budgets, {"toolchain": "", "version": "", "arch": "x86_64"}), [])

    def test_table_subtracts_baseline(self):
        rows = table([Probe(BASELINE, "", 40), Probe("core", "L0", 90)], self.budgets)
        self.assertEqual(rows, [(BASELINE, "-", "40", "-", "-", "-"), ("core", "L0", "90", "50", "100", "90 %")])


if __name__ == "__main__":
    unittest.main()
