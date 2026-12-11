"""Documentation and examples of every domain (charter §4.9), on fixture trees and on the repository."""

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "ci" / "project"))
from documentation import check, main, tour_errors  # noqa: E402


class Fixture(unittest.TestCase):
    def tree(self, files):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_text(text, encoding="utf-8")
        return root

    def complete(self, **extra):
        files = {
            "include/lever/core/CMakeLists.txt": "",
            "docs/README.md": "[core](core/README.md)",
            "docs/README.fr.md": "<!-- translation-of: docs/README.md sha256:000000000000 -->",
            "docs/core/README.md": "# core",
            "docs/core/README.fr.md": "<!-- translation-of: docs/core/README.md sha256:000000000000 -->",
            "examples/core/contracts.cpp": "int main() {}",
        }
        files.update(extra)
        return {k: v for k, v in files.items() if v is not None}

    def test_complete_domain_passes(self):
        self.assertEqual(check(self.tree(self.complete())), [])

    def test_tour(self):
        tour = "int main() {\n    // tour: begin\n    int x = 1;\n\n    x += 1;\n    // tour: end\n}\n"
        block = "<!-- examples/tour.cpp -->\n```cpp\nint x = 1;\n\nx += 1;\n```\n"
        root = self.tree({"examples/tour.cpp": tour, "README.md": block, "README.fr.md": "# fr\n" + block})
        self.assertEqual(tour_errors(root), [])
        (root / "README.fr.md").write_text(block.replace("x += 1", "x += 2"), encoding="utf-8")
        self.assertIn("README.fr.md: the tour's code block differs", tour_errors(root)[0])
        (root / "README.md").write_text("no marker", encoding="utf-8")
        self.assertIn("the marker", tour_errors(root)[0])
        (root / "examples/tour.cpp").write_text("int main() {}", encoding="utf-8")
        self.assertIn("markers", tour_errors(root)[0])

    def test_each_missing_piece_is_named(self):
        for name, piece in (("docs/core/README.md", "docs/core/README.md"),
                            ("docs/core/README.fr.md", "README.fr.md"),
                            ("examples/core/contracts.cpp", "an example")):
            errors = check(self.tree(self.complete(**{name: None})))
            self.assertEqual(len(errors), 1, name)
            self.assertIn(piece, errors[0])

    def test_unlinked_domain_fails(self):
        errors = check(self.tree(self.complete(**{"docs/README.md": "nothing"})))
        self.assertIn("a link to core/README.md", errors[0])

    def test_pending_domain_passes_until_complete(self):
        files = self.complete(**{"examples/core/contracts.cpp": None,
                                 "ci/project/documentation_pending.txt": "core  # later\n"})
        self.assertEqual(check(self.tree(files)), [])
        errors = check(self.tree(self.complete(**{"ci/project/documentation_pending.txt": "core\n"})))
        self.assertIn("remove it from", errors[0])

    def test_unknown_directories_and_pending_names_fail(self):
        errors = check(self.tree(self.complete(**{"docs/nothing/README.md": "",
                                                  "ci/project/documentation_pending.txt": "ghost\n"})))
        self.assertEqual(len(errors), 2)


class Repository(unittest.TestCase):
    def test_the_repository_passes(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(main(["--root", str(ROOT)]), 0)


if __name__ == "__main__":
    unittest.main()
