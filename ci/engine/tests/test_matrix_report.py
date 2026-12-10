"""Unique failures: a job is credited only when it is the only one that failed in its run; the count
starts afresh at each release, the closed cycle kept as a comment."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from matrix_report import FOOTER, MARKER, closed_cycle, heading, since_of, table, tally  # noqa: E402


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
        text = table(ran, failures, unique, "Last 1 completed CI runs.")
        self.assertLess(text.index("| B |"), text.index("| A |"))


RELEASE = {"tag_name": "v0.3.0", "published_at": "2026-12-10T23:00:31Z"}


def body(since, rows="| A | 3 | 1 | 1 |"):
    marker = MARKER.format(since) if since else ""
    return f"Some heading.\n\n| Job | Ran | Failures | Unique failures |\n|---|---|---|---|\n{rows}\n\n{FOOTER}; text.\n{marker}\n"


class Cycles(unittest.TestCase):
    def test_heading_names_the_window(self):
        self.assertEqual(heading(12, RELEASE, 300), "Completed CI runs since release v0.3.0 (2026-12-10): 12.")
        self.assertEqual(heading(300, RELEASE, 300), "Completed CI runs since release v0.3.0 (2026-12-10): 300, the most recent 300.")
        self.assertEqual(heading(7, None, 300), "Last 7 completed CI runs (no release yet).")

    def test_marker_round_trip(self):
        self.assertEqual(since_of(body("v0.2.0")), "v0.2.0")
        self.assertIsNone(since_of(body(None)))

    def test_same_release_keeps_no_comment(self):
        self.assertIsNone(closed_cycle(body("v0.3.0"), RELEASE))

    def test_new_release_keeps_the_closed_table(self):
        comment = closed_cycle(body("v0.2.0"), RELEASE)
        self.assertTrue(comment.startswith("Closed cycle, runs from v0.2.0 to v0.3.0:"))
        self.assertIn("| A | 3 | 1 | 1 |", comment)
        self.assertNotIn(FOOTER, comment)
        self.assertNotIn("<!--", comment)

    def test_body_without_marker_closes_the_cycle_before_the_release(self):
        comment = closed_cycle(body(None), RELEASE)
        self.assertTrue(comment.startswith("Closed cycle, runs before v0.3.0:"))

    def test_empty_body_keeps_no_comment(self):
        self.assertIsNone(closed_cycle("", RELEASE))


if __name__ == "__main__":
    unittest.main()
