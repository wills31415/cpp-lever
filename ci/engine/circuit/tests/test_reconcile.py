"""When the reconciliation re-runs a run (it failed only at the pull request rules), and when a
head has a run that can satisfy the required checks."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from incidents import GATE_STEP  # noqa: E402
from pr_checks import RULES_STEP  # noqa: E402
from reconcile import failed_only_at, failed_only_at_rules, run_state  # noqa: E402


def run(event, status="completed", conclusion="success"):
    return {"event": event, "status": status, "conclusion": conclusion}


class RunState(unittest.TestCase):
    def test_a_pull_request_run(self):
        self.assertEqual(run_state([run("pull_request", "in_progress", None)]), "run")

    def test_a_dispatched_run_does_not_count(self):
        # As release PR #12: green in a dispatched run, blocked as a pull request.
        self.assertEqual(run_state([run("workflow_dispatch")]), "none")

    def test_held_for_approval(self):
        held = run("pull_request", "completed", "action_required")
        self.assertEqual(run_state([held, run("workflow_dispatch")]), "held")
        self.assertEqual(run_state([run("pull_request", "action_required", None)]), "held")

    def test_a_held_run_and_a_real_one(self):
        held = run("pull_request", "completed", "action_required")
        self.assertEqual(run_state([held, run("pull_request", "completed", "failure")]), "run")

    def test_nothing(self):
        self.assertEqual(run_state([]), "none")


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


class FailedOnlyAtTheGate(unittest.TestCase):
    def test_summary_failed_only_at_the_gate(self):
        # The release pull request: the matrix green, Summary's gate holds it: re-run Summary.
        jobs = [job("Plan", "success"), job("Release · X", "success"), job("Summary", "failure", GATE_STEP)]
        self.assertTrue(failed_only_at(jobs, REQUIRED, {GATE_STEP}))
        self.assertFalse(failed_only_at_rules(jobs, REQUIRED))

    def test_gate_and_a_failure_of_the_code(self):
        jobs = [job("Plan", "success"), job("Release · X", "failure", "Build and test"),
                job("Summary", "failure", "Summary", GATE_STEP)]
        self.assertFalse(failed_only_at(jobs, REQUIRED, {GATE_STEP}))

    def test_summary_failed_on_its_own_verdict(self):
        jobs = [job("Plan", "success"), job("Summary", "failure", "Summary", GATE_STEP)]
        self.assertFalse(failed_only_at(jobs, REQUIRED, {GATE_STEP}))


if __name__ == "__main__":
    unittest.main()
