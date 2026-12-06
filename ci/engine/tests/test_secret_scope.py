"""Code under review never receives a guarded secret (secret_scope.py), on fixture workflows."""

import sys
import unittest
from pathlib import Path

import yaml

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import secret_scope  # noqa: E402

FIXTURES = Path(__file__).resolve().parent / "fixtures" / "secret_scope"
GUARDED = {"GUARDED_KEY"}


def found(name: str) -> list[str]:
    return secret_scope.violations(yaml.safe_load((FIXTURES / name).read_text()), GUARDED)


class Triggers(unittest.TestCase):
    def test_forms_of_on(self):
        self.assertEqual(secret_scope.triggers({True: "push"}), {"push"})
        self.assertEqual(secret_scope.triggers({True: ["push", "pull_request"]}), {"push", "pull_request"})
        self.assertEqual(secret_scope.triggers({"on": {"merge_group": None}}), {"merge_group"})
        self.assertEqual(secret_scope.triggers({"jobs": {}}), set())


class Violations(unittest.TestCase):
    def test_pull_request_naming_the_secret(self):
        self.assertEqual(found("pr_by_name.yml"),
                         ["jobs.build.steps[0].with.key: secret GUARDED_KEY, triggered by pull_request"])

    def test_another_secret_and_a_comment(self):
        self.assertEqual(found("pr_other_secret.yml"), [])

    def test_a_workflow_run_on_the_base_only(self):
        self.assertEqual(found("push_by_name.yml"), [])

    def test_every_secret_inherited(self):
        (v,) = found("target_inherit.yml")
        self.assertTrue(v.startswith("jobs.call.secrets: every secret"), v)
        self.assertIn("pull_request_target", v)

    def test_whole_context_and_bracket_form(self):
        v = found("merge_group_context.yml")
        self.assertEqual(len(v), 2, v)
        self.assertIn("every secret", v[0])
        self.assertIn("secret guarded_key, triggered by merge_group", v[1])

    def test_condition_without_delimiters(self):
        self.assertEqual(found("pr_condition.yml"),
                         ["jobs.build.steps[0].if: secret GUARDED_KEY, triggered by pull_request"])

    def test_directory(self):
        names = {v.split(":")[0] for v in secret_scope.check(FIXTURES, GUARDED)}
        self.assertEqual(names, {"pr_by_name.yml", "target_inherit.yml", "merge_group_context.yml",
                                 "pr_condition.yml"})


if __name__ == "__main__":
    unittest.main()
