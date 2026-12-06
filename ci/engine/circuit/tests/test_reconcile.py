"""When the reconciliation re-runs a run: it failed only at the pull request rules."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from pr_checks import RULES_STEP  # noqa: E402
from reconcile import failed_only_at_rules  # noqa: E402


def job(name, conclusion, *failed_steps):
    steps = [{"name": "Checkout", "conclusion": "success"}]
    steps += [{"name": s, "conclusion": "failure"} for s in failed_steps]
    return {"name": name, "conclusion": conclusion, "steps": steps}


REQUIRED = frozenset({"Summary"})


class FailedOnlyAtRules(unittest.TestCase):
    def test_rules_and_the_aggregating_required_check(self):
        # As run 47640833899: the plan failed at the rules, Summary failed with it.
        jobs = [job("Plan", "failure", RULES_STEP), job("Summary", "failure", "Summary")]
        self.assertTrue(failed_only_at_rules(jobs, REQUIRED))

    def test_a_failure_of_the_code(self):
        jobs = [job("Plan", "success"), job("Release · X", "failure", "Build and test"),
                job("Summary", "failure", "Summary")]
        self.assertFalse(failed_only_at_rules(jobs, REQUIRED))

    def test_rules_and_another_failure(self):
        jobs = [job("Plan", "failure", RULES_STEP), job("Release · X", "failure", "Build and test"),
                job("Summary", "failure", "Summary")]
        self.assertFalse(failed_only_at_rules(jobs, REQUIRED))

    def test_a_required_check_failing_alone_is_its_own_failure(self):
        jobs = [job("Plan", "success"), job("Summary", "failure", "Summary")]
        self.assertFalse(failed_only_at_rules(jobs, REQUIRED))

    def test_nothing_failed(self):
        self.assertFalse(failed_only_at_rules([job("Plan", "success")], REQUIRED))


if __name__ == "__main__":
    unittest.main()
