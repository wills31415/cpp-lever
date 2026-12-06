"""The anomaly issues (no network): body and markers, new issue or comment or already recorded,
the closing check, who counts, the release gate, the archive."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from incidents import (OUTSIDER, Occurrence, Record, Trust, archive_entry, assemble, decide,  # noqa: E402
                       gate, issue_body, marker, markers, missing, missing_comment, occurrence_comment,
                       outsider_comment, sections, trusted_author)

BOT = "workflow-bot[bot]"
BOTS = frozenset({BOT})
WRITER, OUTSIDER_LOGIN = "maintainer", "passer-by"
PERMISSIONS = {WRITER: {"role_name": "write"}, OUTSIDER_LOGIN: {"role_name": "read"}}
URL = "https://example.invalid/owner/repo"


def trusted(login):
    return login == BOT or login == WRITER


def occ(run=101, kind="timeout", subject="Build · A"):
    return Occurrence(run, kind, subject, f"CI anomaly: {kind}, `{subject}`",
                      (("Kind", f"`{kind}`"), ("Run", f"[{run}]({URL}/actions/runs/{run})"), ("Detail", "60.0 min")))


def rec(number, body, state="open", author=BOT, comments=(), title="CI anomaly: x", closed="", closer=""):
    return Record(number, title, state, author, body, f"{URL}/issues/{number}", "2026-01-10T12:00:00Z",
                  closed, closer, list(comments))


def filled(body, cause="A cache key missed the compiler version.", action="Key fixed in #9; green since."):
    return body.replace("## Cause\n\n", f"## Cause\n\n{cause}\n").replace("## Action\n\n", f"## Action\n\n{action}\n")


class Body(unittest.TestCase):
    def test_sections_and_marker(self):
        body = issue_body(occ())
        self.assertEqual(markers(body), [(101, "timeout", "Build · A")])
        s = sections(body)
        self.assertEqual(list(s), ["Symptom", "Cause", "Action"])
        self.assertIn("- **Detail**: 60.0 min", s["Symptom"])
        self.assertEqual((s["Cause"], s["Action"]), ("", ""))   # the guidance is a hidden comment

    def test_marker_survives_a_hostile_subject(self):
        m = marker(5, "unstable", "job --> <!-- x")
        self.assertEqual(len(markers(m)), 1)
        self.assertEqual(markers(m)[0][:2], (5, "unstable"))

    def test_comment_carries_the_marker(self):
        self.assertEqual(markers(occurrence_comment(occ(202))), [(202, "timeout", "Build · A")])


class Decide(unittest.TestCase):
    def test_new_issue(self):
        self.assertEqual(decide(occ(), [], trusted), ("issue", None))

    def test_already_in_a_body(self):
        self.assertEqual(decide(occ(), [rec(3, issue_body(occ()), "closed")], trusted), ("reported", 3))

    def test_already_in_a_comment(self):
        r = rec(3, issue_body(occ(100)), comments=[(BOT, occurrence_comment(occ(101)))])
        self.assertEqual(decide(occ(101), [r], trusted), ("reported", 3))

    def test_comment_on_the_open_issue_of_the_same_kind_and_job(self):
        self.assertEqual(decide(occ(101), [rec(3, issue_body(occ(100)))], trusted), ("comment", 3))

    def test_closed_issue_of_the_same_job_gives_a_new_issue(self):
        self.assertEqual(decide(occ(101), [rec(3, issue_body(occ(100)), "closed")], trusted), ("issue", None))

    def test_other_job_or_other_kind_gives_a_new_issue(self):
        open_ = [rec(3, issue_body(occ(100)))]
        self.assertEqual(decide(occ(101, subject="Build · B"), open_, trusted), ("issue", None))
        self.assertEqual(decide(occ(101, kind="unstable"), open_, trusted), ("issue", None))

    def test_blocked_pull_request_is_its_subject(self):
        open_ = [rec(3, issue_body(occ(100, "blocked", "#41")))]
        self.assertEqual(decide(occ(101, "blocked", "#41"), open_, trusted), ("comment", 3))
        self.assertEqual(decide(occ(101, "blocked", "#42"), open_, trusted), ("issue", None))

    def test_an_outsiders_marker_records_nothing(self):
        # A forged marker in an outsider's issue or comment neither silences nor absorbs an anomaly.
        forged = rec(3, issue_body(occ(101)), author=OUTSIDER_LOGIN)
        self.assertEqual(decide(occ(101), [forged], trusted), ("issue", None))
        commented = rec(4, issue_body(occ(100)), comments=[(OUTSIDER_LOGIN, occurrence_comment(occ(101)))])
        self.assertEqual(decide(occ(101), [commented], trusted), ("comment", 4))

    def test_run_in_the_archive(self):
        self.assertEqual(decide(occ(101), [], trusted, archived={101}), ("reported", None))


class Closing(unittest.TestCase):
    def test_detector_issue_misses_cause_and_action(self):
        self.assertEqual(missing(issue_body(occ())), ["Cause", "Action"])

    def test_explained(self):
        self.assertEqual(missing(filled(issue_body(occ()))), [])

    def test_one_missing(self):
        self.assertEqual(missing(filled(issue_body(occ()), action="")), ["Action"])

    def test_a_hidden_comment_is_not_an_explanation(self):
        body = "## Symptom\n\nx\n\n## Cause\n\n<!-- todo -->\n\n## Action\n\ndone\n"
        self.assertEqual(missing(body), ["Cause"])

    def test_absent_sections_and_level_three_headings(self):
        self.assertEqual(missing("A free text."), ["Cause", "Action"])
        body = "## Symptom\nx\n## Cause\n### Detail\ny\n## Action\nz\n"
        self.assertEqual(missing(body), [])

    def test_comment_names_what_is_missing(self):
        text = missing_comment("ci-anomaly", ["Cause", "Action"])
        self.assertIn("**Cause** and **Action**", text)
        self.assertIn("sections are empty", text)
        self.assertIn("section is empty", missing_comment("ci-anomaly", ["Action"]))


class Authors(unittest.TestCase):
    def test_who_counts(self):
        self.assertTrue(trusted_author(BOT, BOTS, None))
        for role in ("admin", "maintain", "write"):
            self.assertTrue(trusted_author("x", BOTS, {"role_name": role}), role)
        self.assertFalse(trusted_author("x", BOTS, {"role_name": "triage"}))
        self.assertFalse(trusted_author("x", BOTS, None))
        self.assertFalse(trusted_author("other-app[bot]", BOTS, {"role_name": "write"}))   # another bot

    def test_permissions_read_once_and_unknown(self):
        reads = []

        def read(login):
            reads.append(login)
            return PERMISSIONS.get(login)

        t = Trust("owner/repo", BOTS, read)
        self.assertEqual([t.known(x) for x in (WRITER, WRITER, OUTSIDER_LOGIN, BOT, "app[bot]", "ghost")],
                         [True, True, False, True, False, None])
        self.assertEqual(reads, [WRITER, OUTSIDER_LOGIN, "ghost"])
        self.assertFalse(t("ghost"))

    def test_outsider_comment_once(self):
        self.assertIn(OUTSIDER, outsider_comment("ci-anomaly"))


class Gate(unittest.TestCase):
    RECORDS = [rec(1, "", author=BOT), rec(2, "", author=OUTSIDER_LOGIN), rec(3, "", "closed"),
               rec(4, "", author="ghost")]

    @staticmethod
    def known(login):
        return {BOT: True, OUTSIDER_LOGIN: False}.get(login)

    def test_ordinary_pull_request_never_affected(self):
        self.assertEqual(gate({"feature"}, "release", self.RECORDS, self.known), ([], []))

    def test_release_counts_open_issues_of_the_circuit_and_unknown_authors(self):
        counted, ignored = gate({"release"}, "release", self.RECORDS, self.known)
        self.assertEqual([r.number for r in counted], [1, 4])
        self.assertEqual([r.number for r in ignored], [2])

    def test_release_passes_when_every_counted_issue_is_closed(self):
        self.assertEqual(gate({"release"}, "release", [rec(3, "", "closed"), self.RECORDS[1]], self.known)[0], [])


class Archive(unittest.TestCase):
    HEAD = "# CI incidents\n\nHeader.\n\n## 2026-01-01 — an old entry\n\n- **Status**: closed.\n"

    def closed(self, number=7, author=BOT, **kw):
        body = filled(issue_body(occ(101)), **kw)
        return rec(number, body, "closed", author, title="CI anomaly: job stopped at its time limit, `Build · A`",
                   closed="2026-01-12T09:00:00Z", closer=f"[#9]({URL}/pull/9)",
                   comments=[(BOT, occurrence_comment(occ(202))), (OUTSIDER_LOGIN, occurrence_comment(occ(303)))])

    def test_entry(self):
        entry = archive_entry(self.closed(), trusted)
        self.assertTrue(entry.startswith("## 2026-01-10 — job stopped at its time limit, `Build · A`\n\n"))
        self.assertIn(f"- **Issue**: [#7]({URL}/issues/7)", entry)
        self.assertIn("- **Symptom**:\n  - **Kind**: `timeout`", entry)
        self.assertIn(f"- **Later occurrences**: run [202]({URL}/actions/runs/202)", entry)
        self.assertNotIn("303", entry)   # an outsider's comment
        self.assertIn("- **Cause**: A cache key missed the compiler version.", entry)
        self.assertIn("- **Action**: Key fixed in #9; green since.", entry)
        self.assertIn(f"- **Status**: closed (2026-01-12, [#9]({URL}/pull/9)).", entry)

    def test_closed_by_hand(self):
        r = self.closed()
        r.closer = ""
        self.assertIn(f"- **Status**: closed (2026-01-12, [#7]({URL}/issues/7)).", archive_entry(r, trusted))

    def test_assembly_appends_once(self):
        records = [self.closed(7), rec(8, issue_body(occ(102)))]   # the open one waits
        text, done, incomplete = assemble(self.HEAD, records, trusted)
        self.assertTrue(text.startswith(self.HEAD))
        self.assertEqual(([r.number for r in done], incomplete), ([7], []))
        self.assertEqual(text.count("## 2026-01-10"), 1)
        again, done2, _ = assemble(text, records, trusted)
        self.assertEqual((again, done2), (text, []))

    def test_incomplete_and_outsiders_are_not_archived(self):
        records = [self.closed(7, cause=""), self.closed(8, author=OUTSIDER_LOGIN)]
        text, done, incomplete = assemble(self.HEAD, records, trusted)
        self.assertEqual((text, done, [r.number for r in incomplete]), (self.HEAD, [], [7]))

    def test_issue_number_prefix_is_not_a_citation(self):
        text = self.HEAD + f"\n- **Issue**: [#70]({URL}/issues/70)\n"
        _, done, _ = assemble(text, [self.closed(7)], trusted)
        self.assertEqual([r.number for r in done], [7])

    def test_entries_in_closing_order(self):
        a, b = self.closed(7), self.closed(8)
        a.closed, b.closed = "2026-01-13T00:00:00Z", "2026-01-12T00:00:00Z"
        text, _, _ = assemble(self.HEAD, [a, b], trusted)
        self.assertLess(text.index("/issues/8)"), text.index("/issues/7)"))


if __name__ == "__main__":
    unittest.main()
