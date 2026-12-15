"""Unit tests of the detection of CI anomalies (no network): one per signal and per exemption."""

import sys
import unittest
from datetime import datetime, timedelta, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from anomalies import (FORMER_STEP, LOST_MARKS, TIMEOUT_MARK, Lazy, Settings, detect,  # noqa: E402
                       instant, occurrences, subject)
from incidents import GATE_STEP  # noqa: E402
from pr_checks import RULES_STEP  # noqa: E402

T0 = datetime(2026, 1, 10, 12, 0, tzinfo=timezone.utc)
NOW = T0 + timedelta(hours=6)
S = Settings(base="trunk", since=T0 - timedelta(days=1), window_days=14, blocked_minutes=5,
             required=frozenset({"Gate"}), strict=True)


def at(minutes: float) -> str:
    return (T0 + timedelta(minutes=minutes)).strftime("%Y-%m-%dT%H:%M:%SZ")


def run(id, sha, minute, conclusion="success", event="pull_request", branch="topic", end=None, attempt=1):
    return {"id": id, "head_sha": sha, "head_branch": branch, "event": event, "status": "completed",
            "conclusion": conclusion, "run_attempt": attempt, "created_at": at(minute),
            "updated_at": at(end if end is not None else minute + 5)}


def job(id, name, conclusion="success", failed=(), attempt=1, start=0, end=5):
    steps = [{"name": "Checkout", "conclusion": "success"}]
    steps += [{"name": s, "conclusion": "cancelled" if conclusion == "cancelled" else "failure"} for s in failed]
    return {"id": id, "name": name, "conclusion": conclusion, "run_attempt": attempt, "steps": steps,
            "started_at": at(start), "completed_at": at(end)}


def ok(base_id, attempt=1):
    """A run whose jobs all succeeded."""
    return [job(base_id + 1, "Plan", attempt=attempt), job(base_id + 2, "Build · A", attempt=attempt),
            job(base_id + 3, "Gate", attempt=attempt)]


def code_failure(base_id, attempt=1):
    """A run that failed because of the code: a build fails, the gate aggregates it."""
    return [job(base_id + 1, "Plan", attempt=attempt),
            job(base_id + 2, "Build · A", "failure", ["Build and test"], attempt=attempt),
            job(base_id + 3, "Gate", "failure", ["Gate"], attempt=attempt)]


def rules_failure(base_id, attempt=1):
    """A run that failed at the circuit rules: the others are skipped, the gate aggregates it."""
    return [job(base_id + 1, "Plan", "failure", [RULES_STEP], attempt=attempt),
            job(base_id + 2, "Build · A", "skipped", attempt=attempt),
            job(base_id + 3, "Gate", "failure", ["Gate"], attempt=attempt)]


def pr(number, minute, merged=None, closed=None, branch="topic"):
    return {"number": number, "head": {"ref": branch}, "created_at": at(minute),
            "merged_at": at(merged) if merged is not None else None,
            "closed_at": at(closed if closed is not None else merged) if (merged or closed) is not None else None}


def find(runs, prs=(), jobs=None, notes=None, eligible=None, behind=None, s=S, now=NOW):
    def given(m):
        return {} if m is None else m   # an empty Lazy is falsy: never `m or {}`
    return detect(list(runs), list(prs), given(jobs), given(notes), given(eligible), given(behind), now, s)


def kinds(found):
    return [(a.run, a.kind) for a in found]


class Timeouts(unittest.TestCase):
    def test_job_stopped_at_its_limit(self):
        jobs = {1: [job(11, "Plan"), job(12, "Build · A", "cancelled", ["Build and test"], end=60),
                    job(13, "Gate", "failure", ["Gate"], end=61)]}
        notes = {12: [f"The job has {TIMEOUT_MARK} of 1h0m0s", "The operation was canceled."]}
        found = find([run(1, "a", 0, "cancelled", end=61)], jobs=jobs, notes=notes)
        self.assertEqual(kinds(found), [(1, "timeout")])
        self.assertEqual(found[0].job, "Build · A")

    def test_timeout_in_a_run_that_failed_elsewhere(self):
        # Run 49631427253 (issue #186): one job stopped at its limit, another that no runner took;
        # the aggregate failed, so the run concluded `failure`, not `cancelled`.
        jobs = {1: [job(11, "Plan"), job(12, "Build · A", "cancelled", [], end=16),
                    job(13, "Build · B", "cancelled", ["Build and test"], start=12, end=47),
                    job(14, "Gate", "failure", ["Gate"], end=48)]}
        notes = {12: ["The job was not acquired by Runner of type hosted even after multiple attempts"],
                 13: ["The job has exceeded the maximum execution time of 30m0s"]}
        found = find([run(1, "a", 0, "failure", end=48)], jobs=jobs, notes=notes)
        self.assertEqual(sorted((a.kind, a.job) for a in found), [("lost", "Build · A"), ("timeout", "Build · B")])

    def test_timed_out_conclusion(self):
        jobs = {1: [job(11, "Build · A", "timed_out", end=30)]}
        self.assertEqual(kinds(find([run(1, "a", 0, "timed_out", end=30)], jobs=jobs)), [(1, "timeout")])

    def test_cancelled_by_a_newer_run_of_the_branch(self):
        # Concurrency: the annotations are not even read.
        jobs = {1: [job(11, "Build · A", "cancelled", ["Build and test"], end=7)]}
        notes = Lazy(lambda job_id: self.fail(f"annotations of {job_id} read"))
        runs = [run(1, "a", 0, "cancelled", end=7), run(2, "b", 6)]
        self.assertEqual(find(runs, jobs={**jobs, 2: ok(20)}, notes=notes), [])

    def test_cancelled_by_hand_or_by_the_background_rule(self):
        jobs = {1: [job(11, "Build · A", "cancelled", ["Build and test"], end=7)]}
        notes = {11: ["The run was canceled by @someone."]}
        self.assertEqual(find([run(1, "a", 0, "cancelled", event="workflow_dispatch", branch="trunk", end=7)],
                              jobs=jobs, notes=notes), [])


class Lost(unittest.TestCase):
    LOST = ("The hosted runner lost communication with the server. Anything in your workflow that "
            "terminates the runner process, starves it for CPU/Memory, or blocks its network access "
            "can cause this error.")

    def test_runner_lost_during_a_background_run(self):
        # Run 48084663536: every remaining step failed, the gate aggregates it.
        jobs = {1: [job(11, "Plan"), job(12, "Release · A", "failure", ["Build and test", "Post Checkout"], end=45),
                    job(13, "Gate", "failure", ["Gate"], end=46)]}
        found = find([run(1, "a", 0, "failure", event="workflow_dispatch", branch="trunk", end=46)],
                     jobs=jobs, notes={12: [self.LOST]})
        self.assertEqual(kinds(found), [(1, "lost")])
        self.assertEqual(found[0].job, "Release · A")
        self.assertIn(LOST_MARKS[0], found[0].detail)

    def test_shutdown_signal_on_a_cancelled_job(self):
        jobs = {1: [job(11, "Build · A", "cancelled", ["Build and test"], end=20)]}
        notes = {11: ["The runner has received a shutdown signal."]}
        self.assertEqual(kinds(find([run(1, "a", 0, "cancelled", end=20)], jobs=jobs, notes=notes)), [(1, "lost")])

    def test_job_that_no_runner_acquired(self):
        # Run 49337085633 (issue #165): cancelled by the provider after 15 minutes, with no step.
        jobs = {1: [job(11, "Plan"), job(12, "Build · B", "cancelled", [], end=16), job(13, "Gate", "failure", ["Gate"], end=17)]}
        notes = {12: ["The job was not acquired by Runner of type hosted even after multiple attempts"]}
        found = find([run(1, "a", 0, "failure", end=17)], jobs=jobs, notes=notes)
        self.assertEqual(kinds(found), [(1, "lost")])
        self.assertEqual(found[0].job, "Build · B")
        self.assertIn("no runner took the job in", found[0].detail)

    def test_code_failure_is_not_a_lost_runner(self):
        notes = {12: ["Process completed with exit code 1."]}
        self.assertEqual(find([run(1, "a", 0, "failure")], jobs={1: code_failure(10)}, notes=notes), [])

    def test_only_jobs_that_ended_of_their_own_are_read(self):
        # The rules failure and the gate that aggregates a failure are never read.
        read = []
        notes = Lazy(lambda job_id: read.append(job_id) or [])
        find([run(1, "a", 0, "failure")], jobs={1: rules_failure(10)}, notes=notes)
        find([run(2, "b", 0, "failure")], jobs={2: code_failure(20)}, notes=notes)
        self.assertEqual(read, [22])


class Main(unittest.TestCase):
    def background(self, id, conclusion="failure", minute=0, attempt=1):
        return run(id, "m", minute, conclusion, event="workflow_dispatch", branch="trunk", end=minute + 40,
                   attempt=attempt)

    def test_a_failed_background_run(self):
        found = find([self.background(1)], jobs={1: code_failure(10)})
        self.assertEqual(kinds(found), [(1, "main")])
        self.assertEqual(subject(found[0]), "trunk")   # one issue for the base, later runs comment it
        self.assertIn("Build · A (Build and test)", found[0].detail)
        self.assertNotIn("Gate", found[0].detail)      # the aggregating check is not a cause

    def test_a_lost_runner_wins(self):
        jobs = {1: [job(11, "Plan"), job(12, "Build · A", "failure", ["Build and test"], end=45),
                    job(13, "Gate", "failure", ["Gate"], end=46)]}
        notes = {12: [f"The hosted runner {LOST_MARKS[0]}."]}
        self.assertEqual(kinds(find([self.background(1)], jobs=jobs, notes=notes)), [(1, "lost")])

    def test_a_cancelled_or_green_background_run(self):
        runs = [self.background(1, "cancelled"), self.background(2, "success", minute=60)]
        jobs = {1: [job(11, "Build · A", "cancelled", ["Build and test"], end=7)], 2: ok(20)}
        self.assertEqual(find(runs, jobs=jobs, notes={11: ["The run was canceled by @someone."]}), [])

    def test_a_pull_request_failure_is_the_code(self):
        self.assertEqual(find([run(1, "a", 0, "failure")], jobs={1: code_failure(10)}), [])

    def test_a_dispatch_on_another_branch(self):
        self.assertEqual(find([run(1, "a", 0, "failure", event="workflow_dispatch")], jobs={1: code_failure(10)}), [])


class Unstable(unittest.TestCase):
    def test_same_job_same_commit_success_and_failure(self):
        runs = [run(1, "a", 0, event="workflow_dispatch"), run(2, "a", 10, "failure")]
        found = find(runs, jobs={1: ok(10), 2: code_failure(20)})
        self.assertEqual(kinds(found), [(2, "unstable")])
        self.assertEqual(found[0].job, "Build · A")   # the gate only aggregates the build

    def test_across_attempts(self):
        jobs = {1: code_failure(10, attempt=1) + ok(20, attempt=2)}
        found = find([run(1, "a", 0, attempt=2)], jobs=jobs)
        self.assertIn((1, "unstable"), kinds(found))

    def test_code_failure_everywhere_is_not_unstable(self):
        runs = [run(1, "a", 0, "failure", event="workflow_dispatch", branch="probe"),
                run(2, "a", 10, "failure", event="workflow_dispatch", branch="probe")]
        self.assertEqual(find(runs, jobs={1: code_failure(10), 2: code_failure(20)}), [])

    def test_rules_failure_is_not_a_verdict_of_the_commit(self):
        # Verified before the pull request, then its run fails at the rules (branch behind).
        runs = [run(1, "a", 0, event="workflow_dispatch"), run(2, "a", 10, "failure")]
        self.assertEqual(find(runs, jobs={1: ok(10), 2: rules_failure(20)}), [])

    def test_failure_of_the_former_check_is_not_a_verdict_of_the_commit(self):
        plan = job(21, "Plan", "failure", [FORMER_STEP])
        runs = [run(1, "a", 0, event="workflow_dispatch"), run(2, "a", 10, "failure")]
        jobs = {1: ok(10), 2: [plan, job(22, "Build · A", "skipped"), job(23, "Gate", "failure", ["Gate"])]}
        self.assertEqual(find(runs, jobs=jobs), [])

    def test_gate_of_its_own(self):
        # Every job passed but the gate failed: a verdict of its own, unstable.
        jobs = {1: ok(10), 2: ok(20)[:2] + [job(23, "Gate", "failure", ["Gate"])]}
        runs = [run(1, "a", 0, event="workflow_dispatch"), run(2, "a", 10, "failure")]
        self.assertEqual([(a.run, a.kind, a.job) for a in find(runs, jobs=jobs)], [(2, "unstable", "Gate")])


class Reruns(unittest.TestCase):
    def test_rerun_after_a_failure_elsewhere(self):
        jobs = {1: code_failure(10, attempt=1) + code_failure(20, attempt=2)}
        self.assertEqual(kinds(find([run(1, "a", 0, "failure", attempt=2)], jobs=jobs)), [(1, "rerun")])

    def test_rerun_after_rules_only_failure_is_the_reconciliation(self):
        jobs = {1: rules_failure(10, attempt=1) + ok(20, attempt=2)}
        self.assertEqual(find([run(1, "a", 0, attempt=2)], jobs=jobs), [])


class Duplicates(unittest.TestCase):
    def test_two_pull_request_runs_on_one_commit(self):
        runs = [run(1, "a", 0), run(2, "a", 0, "cancelled")]
        jobs = {2: [job(21, "Plan", "cancelled"), job(22, "Gate", "failure", ["Gate"])]}
        self.assertEqual(kinds(find(runs, jobs=jobs)), [(2, "duplicate")])

    def test_dispatch_after_the_pull_request_run(self):
        # The race of the reconciliation: the push's run cancelled before its first job.
        runs = [run(1, "a", 0, "cancelled", end=0.2), run(2, "a", 0.1, event="workflow_dispatch")]
        self.assertEqual(kinds(find(runs, jobs={1: [], 2: ok(20)})), [(2, "duplicate")])

    def test_dispatch_before_the_pull_request_is_a_verification(self):
        runs = [run(1, "a", 0, event="workflow_dispatch"), run(2, "a", 10)]
        self.assertEqual(find(runs, jobs={1: ok(10), 2: ok(20)}), [])

    def test_run_held_for_approval_then_dispatch(self):
        # A push by the workflow token: its run waits for an approval, the reconciliation dispatches.
        runs = [run(1, "a", 0, "action_required", end=0), run(2, "a", 1, event="workflow_dispatch")]
        self.assertEqual(find(runs, jobs={2: ok(20)}), [])

    def test_held_run_ended_with_the_pull_request(self):
        runs = [run(1, "a", 0, "failure", end=30), run(2, "a", 1, event="workflow_dispatch")]
        self.assertEqual(find(runs, jobs={1: [], 2: ok(20)}), [])


class Blocked(unittest.TestCase):
    def test_merged_long_after_green(self):
        runs = [run(1, "a", 0, end=10)]
        found = find(runs, [pr(7, -1, merged=25)], jobs={1: ok(10)}, eligible={7: True},
                     behind={("a", instant(at(10))): 0})
        self.assertEqual(kinds(found), [(1, "blocked")])
        self.assertIn("#7", found[0].where)

    def test_open_and_green_until_now(self):
        runs = [run(1, "a", 0, end=10)]
        found = find(runs, [pr(7, -1)], jobs={1: ok(10)}, eligible={7: True},
                     behind={("a", instant(at(10))): 0}, now=T0 + timedelta(minutes=20))
        self.assertEqual(kinds(found), [(1, "blocked")])

    def test_merged_at_once(self):
        runs = [run(1, "a", 0, end=10)]
        eligible = Lazy(lambda n: self.fail("eligibility read for a pull request merged at once"))
        self.assertEqual(find(runs, [pr(7, -1, merged=10.1)], jobs={1: ok(10)}, eligible=eligible), [])

    def test_not_eligible(self):
        # Merged by hand (a release, a draft, an outsider): green for hours is no anomaly.
        runs = [run(1, "a", 0, end=10)]
        self.assertEqual(find(runs, [pr(7, -1, merged=200)], jobs={1: ok(10)}, eligible={7: False}), [])

    def test_behind_the_base(self):
        # The rules require the branch up to date: the reconciliation updates it, by design.
        runs = [run(1, "a", 0, end=10), run(2, "b", 30, end=40)]
        found = find(runs, [pr(7, -1, merged=41)], jobs={1: ok(10), 2: ok(20)},
                     eligible={7: True}, behind={("a", instant(at(10))): 2})
        self.assertEqual(found, [])

    def test_green_head_with_a_failed_run_is_not_green(self):
        runs = [run(1, "a", 0, end=10, event="workflow_dispatch"), run(2, "a", 1, "failure", end=3)]
        found = find(runs, [pr(7, 0.5)], jobs={1: ok(10), 2: rules_failure(20)},
                     eligible={7: True}, behind={})
        self.assertEqual(found, [])


def gate_failure(base_id, attempt=1):
    """A run of the release pull request: every job passed, the gate (in the required check) failed."""
    return [job(base_id + 1, "Plan", attempt=attempt), job(base_id + 2, "Build · A", attempt=attempt),
            job(base_id + 3, "Gate", "failure", [GATE_STEP], attempt=attempt)]


class ReleaseGate(unittest.TestCase):
    def test_gate_failure_is_not_a_verdict_of_the_commit(self):
        # Failed at the gate (an anomaly issue open), then its failed jobs re-run once it is closed.
        jobs = {1: gate_failure(10, attempt=1) + [job(24, "Gate", attempt=2)]}
        self.assertEqual(find([run(1, "a", 0, attempt=2)], jobs=jobs), [])

    def test_gate_and_a_build_failure(self):
        jobs = {1: code_failure(10, attempt=1)[:2] + [job(13, "Gate", "failure", ["Summary", GATE_STEP])]
                + code_failure(20, attempt=2)}
        self.assertEqual(kinds(find([run(1, "a", 0, "failure", attempt=2)], jobs=jobs)), [(1, "rerun")])


class Occurrences(unittest.TestCase):
    def test_subject_is_the_job_else_the_pull_request(self):
        jobs = {1: [job(11, "Build · A", "timed_out", end=30)]}
        timeout = find([run(1, "a", 0, "timed_out", end=30)], [pr(7, -1)], jobs=jobs)[0]
        self.assertEqual(subject(timeout), "Build · A")
        dup = find([run(1, "a", 0), run(2, "a", 0, "cancelled")], [pr(7, -1)],
                   jobs={2: [job(21, "Plan", "cancelled"), job(22, "Gate", "failure", ["Gate"])]})[0]
        self.assertEqual(subject(dup), "#7")

    def test_facts_of_a_timeout(self):
        runs = [{**run(1, "abcdef0123456789", 0, "cancelled", end=61), "html_url": "https://x/runs/1"}]
        jobs = {1: [job(12, "Build · A", "cancelled", ["Build and test"], end=60)]}
        notes = {12: [f"The job has {TIMEOUT_MARK} of 1h0m0s"]}
        found = find(runs, [pr(7, -1)], jobs=jobs, notes=notes)
        (o,) = occurrences(found, {1: runs[0]})
        facts = dict(o.facts)
        self.assertEqual((o.run, o.kind, o.subject), (1, "timeout", "Build · A"))
        self.assertIn("[1](https://x/runs/1)", facts["Run"])
        self.assertEqual(facts["Head commit"], "`abcdef012345` on `topic`")
        self.assertEqual(facts["Pull request"], "#7")
        self.assertIn(TIMEOUT_MARK, facts["Detail"])   # the annotation
        self.assertTrue(o.title.startswith("CI anomaly: "))

    def test_one_occurrence_per_run_kind_and_subject(self):
        # Two unstable jobs in one run: two occurrences, one per job.
        runs = [run(1, "a", 0, event="workflow_dispatch"), run(2, "a", 10, "failure")]
        failing = [job(21, "Plan"), job(22, "Build · A", "failure", ["Build and test"]),
                   job(23, "Build · B", "failure", ["Build and test"]), job(24, "Gate", "failure", ["Gate"])]
        ok3 = ok(10) + [job(14, "Build · B")]
        found = find(runs, jobs={1: ok3, 2: failing})
        self.assertEqual([(o.run, o.subject) for o in occurrences(found, {})], [(2, "Build · A"), (2, "Build · B")])


class Scope(unittest.TestCase):
    def test_code_failure_of_a_branch_without_pull_request(self):
        runs = [run(1, "a", 0, "failure", event="workflow_dispatch", branch="probe"),
                run(2, "b", 10, event="workflow_dispatch", branch="probe")]
        self.assertEqual(find(runs, jobs={1: code_failure(10), 2: ok(20)}), [])

    def test_runs_before_since_are_not_read(self):
        s = Settings(**{**S.__dict__, "since": T0 + timedelta(minutes=5)})
        runs = [run(1, "a", 0), run(2, "a", 0, "cancelled")]
        self.assertEqual(find(runs, jobs={2: [job(21, "Plan", "cancelled")]}, s=s), [])

    def test_run_in_progress_is_not_counted(self):
        runs = [run(1, "a", 0), {**run(2, "a", 1), "status": "in_progress", "conclusion": None}]
        self.assertEqual(find(runs, jobs={1: ok(10)}), [])


if __name__ == "__main__":
    unittest.main()
