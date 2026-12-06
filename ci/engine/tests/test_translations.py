"""Translations that lag behind their source are reported; a missing source is an error."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import translations  # noqa: E402


class Translations(unittest.TestCase):
    def repo(self, files: dict[str, str]) -> Path:
        root = Path(tempfile.mkdtemp())
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text, encoding="utf-8")
        subprocess.run(["git", "init", "-q"], cwd=root, check=True)
        subprocess.run(["git", "add", "-A"], cwd=root, check=True)
        return root

    def test_stamp_then_up_to_date_then_lagging(self):
        root = self.repo({"doc.md": "Source\n", "doc.fr.md": "<!-- translation-of: doc.md sha256:000000000000 -->\nTraduction\n"})
        self.assertEqual(translations.stamp(root, Path("doc.fr.md")), 0)
        [(_, source, recorded)] = translations.declared(root)
        self.assertEqual((source, recorded), ("doc.md", translations.fingerprint(root / "doc.md")))
        self.assertEqual(translations.check(root), 0)
        (root / "doc.md").write_text("Source, changed\n", encoding="utf-8")
        self.assertNotEqual(translations.fingerprint(root / "doc.md"), recorded)
        self.assertEqual(translations.check(root), 0)   # lagging: a warning, never a failure

    def test_missing_source_is_an_error(self):
        root = self.repo({"doc.fr.md": "<!-- translation-of: gone.md sha256:0123456789ab -->\n"})
        self.assertEqual(translations.check(root), 1)

    def test_files_without_marker_are_ignored(self):
        root = self.repo({"a.md": "nothing\n", "b.py": 'x = "<!-- translation-of: a.md sha256:0123456789ab -->"\n'})
        self.assertEqual(translations.declared(root), [])   # quoted, not on a line of its own


if __name__ == "__main__":
    unittest.main()
