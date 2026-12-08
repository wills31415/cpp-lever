"""Announcements are matched on their titles, reported once, and the dependencies inventoried."""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from announcements import dependencies, last_seen, matches, report  # noqa: E402


def ann(number, title, body=""):
    return {"number": number, "title": title, "body": body, "html_url": f"https://example.com/{number}"}


class Matching(unittest.TestCase):
    def test_whole_words_case_insensitive(self):
        words = ["runner-2025", "Tool X"]
        self.assertEqual(matches("Runner-2025 retires; tool x 3 is out", words), ["runner-2025", "Tool X"])
        self.assertEqual(matches("runner-2025-v2 retires", words), [])   # a longer label is another one

    def test_report_once_then_nothing(self):
        announcements = [ann(2, "Tool X 3 is out"), ann(1, "Unrelated change", "body names Tool X")]
        body, seen = report(announcements, ["Tool X"], [])
        self.assertIn("Tool X 3 is out", body)
        self.assertNotIn("Unrelated change", body)       # the body is never matched
        self.assertEqual(seen, [2])
        self.assertEqual(last_seen(["text", body]), [2])
        self.assertEqual(report(announcements, ["Tool X"], seen), (None, [2]))

    def test_dependencies_are_inventoried(self):
        root = Path(tempfile.mkdtemp())
        (root / "ci/adapters/a").mkdir(parents=True)
        (root / ".github/workflows").mkdir(parents=True)
        (root / "ci/platform.yml").write_text("runners:\n  - label: runner-1\n    names: [Image One]\n")
        (root / "project.yml").write_text("adapter: a\n")
        (root / "ci/adapters/a/adapter.yml").write_text("image_tools: [Tool X]\n")
        (root / ".github/workflows/w.yml").write_text("steps:\n  - uses: owner/action@v1\n  - uses: ./.github/actions/c\n")
        (root / ".github/actions/c").mkdir(parents=True)
        (root / ".github/actions/c/action.yml").write_text("runs:\n  steps:\n    - uses: owner/inner@v2\n")
        self.assertEqual(dependencies(root), ["Image One", "Tool X", "owner/action", "owner/inner", "runner-1"])


if __name__ == "__main__":
    unittest.main()
