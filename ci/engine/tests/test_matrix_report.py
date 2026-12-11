"""Unique failures: a job is credited only when it is the only one that failed in its run; the count
starts afresh at each release, the closed cycle kept as a comment."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from matrix_report import (DATA, FOOTER, MARKER, attempts, closed_cycle, data_of, heading, merge,  # noqa: E402
                           resolve_timeouts, runs_counted, since_of, table, tally)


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


class Attempts(unittest.TestCase):
    def test_a_re_run_does_not_hide_the_failure_it_followed(self):
        jobs = [{"name": "A", "conclusion": "failure", "run_attempt": 1, "started_at": "t1", "completed_at": "t2"},
                {"name": "B", "conclusion": "success", "run_attempt": 1, "started_at": "t1", "completed_at": "t3"},
                {"name": "A", "conclusion": "success", "run_attempt": 2, "started_at": "t4", "completed_at": "t5"},
                {"name": "B", "conclusion": "success", "run_attempt": 2, "started_at": "t1", "completed_at": "t3"}]  # a copy
        grouped = attempts(7, jobs)
        self.assertEqual(sorted(grouped), ["7/1", "7/2"])
        self.assertEqual([j["name"] for j in grouped["7/2"]], ["A"])
        ran, failures, unique = tally(list(grouped.values()))
        self.assertEqual((ran["A"], failures["A"], unique["A"]), (2, 1, 1))
        self.assertEqual(ran["B"], 1)

    def test_a_time_limit_is_a_failure_a_superseded_cancellation_is_not(self):
        notes = {1: ["The job has exceeded the maximum execution time of 30m0s"], 2: ["The operation was canceled."]}
        jobs = resolve_timeouts([{"id": 1, "name": "A", "conclusion": "cancelled"},
                                 {"id": 2, "name": "B", "conclusion": "cancelled"},
                                 {"id": 3, "name": "C", "conclusion": "success"}], lambda i: notes.get(i, []))
        self.assertEqual([j["conclusion"] for j in jobs], ["timed_out", "cancelled", "success"])
        ran, failures, unique = tally([jobs])
        self.assertEqual((ran, failures, unique), ({"A": 1, "C": 1}, {"A": 1}, {"A": 1}))


class Increments(unittest.TestCase):
    def test_merge_is_idempotent(self):
        first = merge(None, {"1/1": [job("A", "failure"), job("B", "success")]})
        again = merge(first, {"1/1": [job("A", "failure"), job("B", "success")]})
        self.assertEqual(first, again)
        more = merge(first, {"2/1": [job("A", "success"), job("B", "failure")], "2/2": [job("B", "success")]})
        self.assertEqual(more["counted"], ["1/1", "2/1", "2/2"])
        self.assertEqual((more["ran"], more["failures"], more["unique"]), ({"A": 2, "B": 3}, {"A": 1, "B": 1}, {"A": 1, "B": 1}))
        self.assertEqual(runs_counted(more), 2)

    def test_data_round_trip(self):
        data = merge(None, {"5/1": [job("A", "success")]})
        text = "table\n" + DATA.format(__import__("json").dumps(data)) + "\n"
        self.assertEqual(data_of(text), data)
        self.assertIsNone(data_of("no data"))
        self.assertIsNone(data_of(DATA.format("{broken")))


RELEASE = {"tag_name": "v0.3.0", "published_at": "2026-12-10T23:00:31Z"}


def body(since, rows="| A | 3 | 1 | 1 |"):
    marker = MARKER.format(since) if since else ""
    return f"Some heading.\n\n| Job | Ran | Failures | Unique failures |\n|---|---|---|---|\n{rows}\n\n{FOOTER}; text.\n{marker}\n"


class Cycles(unittest.TestCase):
    def test_heading_names_the_window(self):
        self.assertEqual(heading(12, RELEASE, 300), "Completed CI runs since release v0.3.0 (2026-12-10): 12.")
        self.assertEqual(heading(300, RELEASE, 300), "Completed CI runs since release v0.3.0 (2026-12-10): 300, the most recent 300.")
        self.assertEqual(heading(7, None, 300), "Last 7 completed CI runs (no release yet).")
        self.assertEqual(heading(12, RELEASE, 300, 13), "Completed CI runs since release v0.3.0 (2026-12-10): 12 (13 attempts).")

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
