"""Tests of the timeouts computed on the history (pure computation, no network)."""

import json
import sys
import tempfile
import unittest
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
REPO = ENGINE.parents[1]
sys.path.insert(0, str(ENGINE))

import timeouts  # noqa: E402

RULE = timeouts.Rule(runs=20, factor=3, floor=10, ceiling=60, default=45, idle_step="Idle")


def job(name, seconds, conclusion="success", steps=()):
    return {"name": name, "conclusion": conclusion, "started_at": "2026-01-01T00:00:00Z",
            "completed_at": f"2026-01-01T{seconds // 3600:02d}:{seconds // 60 % 60:02d}:{seconds % 60:02d}Z",
            "steps": [{"name": s, "conclusion": "success"} for s in steps]}


class Rule(unittest.TestCase):
    def test_clamp(self):
        self.assertEqual(RULE.minutes(None), 45)        # no history: the default
        self.assertEqual(RULE.minutes(60), 10)          # 3 min, raised to the floor
        self.assertEqual(RULE.minutes(5 * 60 + 1), 16)  # ceil(15.05)
        self.assertEqual(RULE.minutes(4 * 60), 12)
        self.assertEqual(RULE.minutes(30 * 60), 60)     # 90 min, lowered to the ceiling

    def test_load_the_repository_rule(self):
        rule = timeouts.load_rule(REPO)
        self.assertLessEqual(rule.floor, rule.ceiling)
        self.assertGreater(rule.default, 0)

    def test_load_errors(self):
        root = Path(tempfile.mkdtemp())
        (root / "ci").mkdir()
        with self.assertRaisesRegex(timeouts.TimeoutsError, "file not found"):
            timeouts.load_rule(root)
        (root / "ci/circuit.yml").write_text("base: main\n")
        with self.assertRaisesRegex(timeouts.TimeoutsError, "missing section"):
            timeouts.load_rule(root)
        (root / "ci/circuit.yml").write_text(
            "timeouts: {runs: 5, factor: 2, floor_minutes: 30, ceiling_minutes: 10, default_minutes: 9}\n")
        with self.assertRaisesRegex(timeouts.TimeoutsError, "floor_minutes exceeds"):
            timeouts.load_rule(root)
        (root / "ci/circuit.yml").write_text(
            "timeouts: {runs: 5, factor: 2, floor_minutes: 1, ceiling_minutes: 10}\n")
        with self.assertRaisesRegex(timeouts.TimeoutsError, "default_minutes"):
            timeouts.load_rule(root)


class History(unittest.TestCase):
    def test_longest_over_runs(self):
        runs = [[job("A", 120), job("B", 30)], [job("A", 300), job("B", 20)]]
        self.assertEqual(timeouts.longest(runs), {"A": (300.0, 2), "B": (30.0, 2)})

    def test_samples(self):
        runs = [[job("A", 900, "failure"), job("A", 60, "cancelled"), job("A", 600, steps=["Idle"]),
                 job("A", 240, steps=["Build"]), {"name": "A", "conclusion": "success"}]]
        self.assertEqual(timeouts.longest(runs, "Idle"), {"A": (240.0, 1)})
        self.assertEqual(timeouts.longest(runs), {"A": (600.0, 2)})

    def test_compute(self):
        runs = [[job("A", 240), job("B", 10, steps=["Idle"])], [job("C", 3000)]]
        self.assertEqual(timeouts.compute(runs, RULE), {"default": 45, "jobs": {"A": 12, "C": 60}})
        self.assertEqual(timeouts.compute([], RULE), {"default": 45, "jobs": {}})

    def test_table(self):
        text = timeouts.table([[job("A", 245)]], RULE, "a note")
        self.assertIn("| A | 1 | 4 min 05 s | 13 min |", text)
        self.assertIn("> a note", text)
        self.assertIn("any other job: 45 minutes", text)

    def test_output_is_read_by_the_inventory(self):
        import inventory
        path = Path(tempfile.mkdtemp()) / "t.json"
        path.write_text(json.dumps(timeouts.compute([[job("A", 240)]], RULE)))
        self.assertEqual(inventory.load_timeouts(path), {"default": 45, "jobs": {"A": 12}})


if __name__ == "__main__":
    unittest.main()
