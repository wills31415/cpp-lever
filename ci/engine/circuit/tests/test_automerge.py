"""Who gets auto-merge: a ready pull request, not merged by hand, by an author with write access."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from automerge import author_may_merge, decide, from_rest, is_bot, needs_permission  # noqa: E402

BY_HAND = {"release", "watch"}
PERSON = {"login": "someone", "is_bot": False}
APP = {"login": "app/some-circuit", "is_bot": True}


def pr(author=PERSON, labels=("feature",), draft=False, state="OPEN"):
    return {"author": author, "labels": [{"name": n} for n in labels], "isDraft": draft, "state": state}


class Author(unittest.TestCase):
    def test_bots(self):
        self.assertTrue(is_bot(APP))
        self.assertTrue(is_bot({"login": "some-circuit[bot]"}))
        self.assertTrue(is_bot({"login": "x", "type": "Bot"}))
        self.assertFalse(is_bot(PERSON))

    def test_roles_that_may_merge(self):
        for role in ("admin", "maintain", "write"):
            self.assertTrue(author_may_merge(PERSON, {"role_name": role})[0], role)
        # The legacy field alone (maintain reads `write` there).
        self.assertTrue(author_may_merge(PERSON, {"permission": "write"})[0])

    def test_roles_that_may_not(self):
        for answer in ({"role_name": "triage", "permission": "read"}, {"role_name": "read"},
                       {"permission": "none"}, None):
            allowed, reason = author_may_merge(PERSON, answer)
            self.assertFalse(allowed, answer)
            self.assertIn("no write access", reason)

    def test_a_bot_never_even_with_write_access(self):
        allowed, reason = author_may_merge(APP, {"role_name": "write"})
        self.assertFalse(allowed)
        self.assertIn("bot", reason)


class Decide(unittest.TestCase):
    def test_ready_pull_request_by_a_writer(self):
        self.assertTrue(decide(pr(), BY_HAND, {"role_name": "write"})[0])

    def test_reasons_before_the_author(self):
        for p, word in ((pr(draft=True), "draft"), (pr(state="CLOSED"), "closed"),
                        (pr(labels=("release",)), "merged by hand")):
            allowed, reason = decide(p, BY_HAND, {"role_name": "admin"})
            self.assertFalse(allowed)
            self.assertIn(word, reason)
            self.assertFalse(needs_permission(p, BY_HAND), "no permission read when the answer is known")

    def test_permission_read_only_when_it_decides(self):
        self.assertTrue(needs_permission(pr(), BY_HAND))
        self.assertFalse(needs_permission(pr(author=APP), BY_HAND))

    def test_state_is_optional(self):
        p = pr()
        del p["state"]
        self.assertTrue(decide(p, BY_HAND, {"role_name": "maintain"})[0])

    def test_from_the_rest_api(self):
        rest = {"draft": False, "labels": [{"name": "fix"}], "user": {"login": "someone", "type": "User"}}
        self.assertTrue(decide(from_rest(rest), BY_HAND, {"role_name": "write"})[0])
        bot = {**rest, "user": {"login": "circuit[bot]", "type": "Bot"}}
        self.assertFalse(decide(from_rest(bot), BY_HAND, {"role_name": "write"})[0])
        self.assertFalse(decide(from_rest({**rest, "draft": True}), BY_HAND, {"role_name": "write"})[0])

    def test_a_leaked_writer_key(self):
        # A pull request opened with the circuit's app: never merged automatically.
        self.assertFalse(decide(pr(author=APP), BY_HAND, None)[0])


if __name__ == "__main__":
    unittest.main()
