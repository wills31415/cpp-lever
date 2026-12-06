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


class MergedBranchesToDelete(unittest.TestCase):
    """The branch of a merged pull request is deleted only while it points at the merged head."""

    def setUp(self):
        from reconcile import merged_branches_to_delete
        self.f = merged_branches_to_delete

    def pr(self, name, head, fork=False):
        return {"headRefName": name, "headRefOid": head, "isCrossRepository": fork}

    def test_a_merged_branch_still_at_its_head(self):
        self.assertEqual(self.f([self.pr("sets", "a1")], {"main": "m", "sets": "a1"}, {"main"}), ["sets"])

    def test_already_deleted(self):
        self.assertEqual(self.f([self.pr("sets", "a1")], {"main": "m"}, {"main"}), [])

    def test_recreated_under_the_same_name(self):
        self.assertEqual(self.f([self.pr("sets", "a1")], {"main": "m", "sets": "b2"}, {"main"}), [])

    def test_a_fork_branch_is_not_ours(self):
        self.assertEqual(self.f([self.pr("sets", "a1", fork=True)], {"sets": "a1"}, set()), [])

    def test_kept_branches(self):
        prs = [self.pr("release/next", "r1"), self.pr("main", "m")]
        self.assertEqual(self.f(prs, {"main": "m", "release/next": "r1"}, {"main", "release/next"}), [])

    def test_two_prs_of_one_branch(self):
        prs = [self.pr("fix", "c1"), self.pr("fix", "c1")]
        self.assertEqual(self.f(prs, {"fix": "c1"}, set()), ["fix"])
