"""Unique failures: a job is credited only when it is the only one that failed in its run."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from matrix_report import table, tally  # noqa: E402


def job(name, conclusion):
    return {"name": name, "conclusion": conclusion}


class Tally(unittest.TestCase):
    def test_unique_and_shared_failures(self):
        runs = [
            [job("Plan", "success"), job("A", "failure"), job("B", "success"), job("Summary", "failure")],
            [job("Plan", "success"), job("A", "failure"), job("B", "failure"), job("Summary", "failure")],
            [job("Plan", "success"), job("A", "success"), job("B", "timed_out"), job("Summary", "failure")],
            [job("Plan", "success"), job("A", "cancelled"), job("B", "success"), job("Summary", "success")],
        ]
        ran, failures, unique = tally(runs)
        self.assertEqual(ran, {"A": 3, "B": 4})          # cancelled does not count as a run
        self.assertEqual(failures, {"A": 2, "B": 2})
        self.assertEqual(unique, {"A": 1, "B": 1})
        self.assertNotIn("Summary", failures)            # reporting jobs are never credited

    def test_table_lists_most_unique_first(self):
        ran, failures, unique = tally([[job("A", "success"), job("B", "failure")]])
        text = table(ran, failures, unique, 1)
        self.assertLess(text.index("| B |"), text.index("| A |"))


if __name__ == "__main__":
    unittest.main()
