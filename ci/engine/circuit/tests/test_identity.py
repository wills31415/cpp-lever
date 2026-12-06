"""The identity of the circuit's writer: its commits' address, the reach of its installation."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from identity import bot_identity, git_env, scope_errors  # noqa: E402


class Identity(unittest.TestCase):
    def test_bot_address(self):
        # As the workflow token's own bot: 41898282+github-actions[bot]@users.noreply.github.com.
        self.assertEqual(bot_identity("github-actions", 41898282),
                         ("github-actions[bot]", "41898282+github-actions[bot]@users.noreply.github.com"))

    def test_author_and_committer(self):
        env = git_env("a[bot]", "1+a[bot]@users.noreply.github.com")
        self.assertEqual(set(env), {"GIT_AUTHOR_NAME", "GIT_AUTHOR_EMAIL", "GIT_COMMITTER_NAME",
                                    "GIT_COMMITTER_EMAIL"})
        self.assertEqual(env["GIT_COMMITTER_NAME"], "a[bot]")


class Scope(unittest.TestCase):
    def test_this_repository_only(self):
        self.assertEqual(scope_errors(["owner/one"], "owner/one"), [])

    def test_other_repositories(self):
        (e,) = scope_errors(["owner/one", "owner/two"], "owner/one")
        self.assertIn("owner/two", e)

    def test_not_this_repository(self):
        self.assertEqual(len(scope_errors(["owner/two"], "owner/one")), 2)
        self.assertEqual(len(scope_errors([], "owner/one")), 1)


if __name__ == "__main__":
    unittest.main()
