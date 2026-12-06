"""Tests of the provider image log (pure comparison, no network)."""

import sys
import unittest
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ENGINE))

import images  # noqa: E402


def rec(job, runner, image, version):
    return {"job": job, "runner": runner, "image": image, "version": version}


RECORDS = [rec("J1", "r1", "os1", "20260101.1.1"), rec("J2", "r1", "os1", "20260108.2.1"),
           rec("J3", "r1", "os1", "20260108.2.1"), rec("J4", "r2", "os2", "20260105.7.1")]


class Observe(unittest.TestCase):
    def test_newest_per_runner(self):
        self.assertEqual(images.observe(RECORDS), {
            "r1": {"image": "os1", "version": "20260108.2.1", "jobs": ["J2", "J3"]},
            "r2": {"image": "os2", "version": "20260105.7.1", "jobs": ["J4"]}})

    def test_numeric_versions(self):
        self.assertGreater(images.version_key("20260108.10"), images.version_key("20260108.9"))
        self.assertGreater(images.version_key("x"), images.version_key("20260108.9"))


class Compare(unittest.TestCase):
    def test_first_observation(self):
        observed = images.observe(RECORDS)
        changes, state = images.compare(None, observed)
        self.assertEqual([c[0] for c in changes], ["r1", "r2"])
        self.assertTrue(all(c[1] is None for c in changes))
        body = images.comment(None, observed, changes, state, "URL")
        self.assertIn("First observation", body)
        self.assertIn("| `r1` | os1 | 20260108.2.1 | J2, J3 |", body)
        self.assertEqual(images.last_state(["x", body]), state)

    def test_no_change(self):
        observed = images.observe(RECORDS)
        _, state = images.compare(None, observed)
        changes, again = images.compare(state, observed)
        self.assertEqual((changes, again), ([], state))
        self.assertIsNone(images.comment(state, observed, changes, again, "URL"))

    def test_newer_version_and_new_image(self):
        _, state = images.compare(None, images.observe(RECORDS))
        observed = images.observe([rec("J1", "r1", "os1", "20260115.1.1"), rec("J4", "r2", "os3", "1")])
        changes, new = images.compare(state, observed)
        self.assertEqual(changes, [
            ("r1", {"image": "os1", "version": "20260108.2.1"}, {"image": "os1", "version": "20260115.1.1"}),
            ("r2", {"image": "os2", "version": "20260105.7.1"}, {"image": "os3", "version": "1"})])
        body = images.comment(state, observed, changes, new, "URL")
        self.assertIn("| `r1` | os1 20260108.2.1 | os1 20260115.1.1 |", body)
        self.assertEqual(images.last_state([body]), new)

    def test_older_version_is_not_a_change(self):
        _, state = images.compare(None, images.observe(RECORDS))
        changes, new = images.compare(state, images.observe([rec("J1", "r1", "os1", "20260101.1.1")]))
        self.assertEqual((changes, new), ([], state))

    def test_unobserved_runner_is_kept_and_new_runner_added(self):
        state = {"r1": {"image": "os1", "version": "1"}}
        changes, new = images.compare(state, images.observe([rec("J", "r9", "os9", "3")]))
        self.assertEqual(changes, [("r9", None, {"image": "os9", "version": "3"})])
        self.assertEqual(new, {"r1": {"image": "os1", "version": "1"}, "r9": {"image": "os9", "version": "3"}})
        self.assertIn("(not observed before)", images.comment(state, {}, changes, new, "URL"))

    def test_last_state(self):
        self.assertIsNone(images.last_state([]))
        self.assertIsNone(images.last_state(["no marker", "<!-- images-state: {bad} -->"]))


if __name__ == "__main__":
    unittest.main()
