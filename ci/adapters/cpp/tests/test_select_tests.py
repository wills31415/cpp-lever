"""Test selection by the include graph, on the repository's own tests."""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from select_tests import include_directives, select  # noqa: E402


class Selection(unittest.TestCase):
    def test_header_selects_its_includers_only(self):
        chosen = select(["include/lever/notions/core/contract.hpp"])
        self.assertIn("tests/core/contract_observe.cpp", chosen)
        self.assertIn("tests/core/core.cpp", chosen)          # through <lever/core>
        self.assertNotIn("tests/core/floating_refused.cpp", chosen)

    def test_test_support_selects_its_users(self):
        self.assertIn("tests/version/version.cpp", select(["tests/support/check.hpp"]))

    def test_neutral_paths_select_nothing(self):
        self.assertEqual(select(["changelog.d/x.fix.md", "design/charter.md", "README.md",
                                 "docs/README.md", "docs/core/README.fr.md"]), [])

    def test_examples_are_selected_like_tests(self):
        chosen = select(["include/lever/notions/core/contract.hpp"])
        self.assertIn("examples/core/contracts.cpp", chosen)
        self.assertEqual(select(["examples/core/contracts.cpp"]), ["examples/core/contracts.cpp"])

    def test_unknown_paths_select_everything(self):
        for path in ("CMakeLists.txt", "cmake/lever.cmake", "project.yml", ".github/workflows/ci.yml",
                     "tests/CMakeLists.txt", "include/lever/notions/core/CMakeLists.txt"):
            self.assertEqual(select([path]), "ALL", path)

    def test_public_header_selects_its_includers(self):
        chosen = select(["include/lever/version"])              # a public header has no extension
        self.assertEqual(chosen, ["examples/version/which.cpp", "tests/core/headers_together.cpp",
                                  "tests/version/version.cpp"])
        self.assertIn("tests/core/core.cpp", select(["include/lever/core"]))

    def test_package_consumer_is_not_a_test_source(self):
        self.assertEqual(select(["tests/package/consumer.cpp"]), [])


class Directives(unittest.TestCase):
    def test_line_numbers_and_whole_lines(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "x.hpp"
            path.write_text('#pragma once\n\n\n#include <lever/core>  // why\n#include <vector>\n# include "y.hpp"')
            found = [(d.line, d.library, d.relative, d.text) for d in include_directives(path)]
        self.assertEqual(found, [(4, "lever/core", "", "#include <lever/core>  // why"),
                                 (6, "", "y.hpp", '# include "y.hpp"')])


if __name__ == "__main__":
    unittest.main()
