"""Documentation and examples of every library (charter §4.9), on fixture trees and on the repository."""

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "ci" / "project"))
from documentation import alias_errors, check, cited_errors, declared, domains, index, index_errors, main, tour_errors  # noqa: E402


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
            "include/lever/notions/core/CMakeLists.txt": "",
            "docs/README.md": "[core](core/README.md)",
            "docs/README.fr.md": "<!-- translation-of: docs/README.md sha256:000000000000 -->",
            "docs/core/README.md": "# core",
            "docs/core/README.fr.md": "<!-- translation-of: docs/core/README.md sha256:000000000000 -->",
            "examples/core/contracts.cpp": "int main() {}",
        }
        files.update(extra)
        return {k: v for k, v in files.items() if v is not None}

    def test_complete_library_passes(self):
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

    def test_unlinked_library_fails(self):
        errors = check(self.tree(self.complete(**{"docs/README.md": "nothing"})))
        self.assertIn("a link to core/README.md", errors[0])

    def test_pending_library_passes_until_complete(self):
        files = self.complete(**{"examples/core/contracts.cpp": None,
                                 "ci/project/documentation_pending.txt": "core  # later\n"})
        self.assertEqual(check(self.tree(files)), [])
        errors = check(self.tree(self.complete(**{"ci/project/documentation_pending.txt": "core\n"})))
        self.assertIn("remove it from", errors[0])

    def test_unknown_directories_and_pending_names_fail(self):
        errors = check(self.tree(self.complete(**{"docs/nothing/README.md": "",
                                                  "ci/project/documentation_pending.txt": "ghost\n"})))
        self.assertEqual(len(errors), 2)


class Index(Fixture):
    """The index by domain (design/decisions.md S61): written from the libraries' declarations."""

    def files(self, **extra):
        block = "# index\n<!-- index: begin -->\n<!-- index: end -->\n"
        files = {
            "ci/project/domains.yml": "# comment\nnumbers: Numbers | Nombres\nanalysis: Analysis | Analyse\n",
            "include/lever/notions/integer/CMakeLists.txt": "# ℤ\nlever_add_library(integer DOMAIN numbers STRATUM M2)\n",
            "include/lever/notions/bigint/CMakeLists.txt": "lever_add_library(bigint DOMAIN numbers STRATUM substrate)\n",
            "include/lever/notions/special/CMakeLists.txt": "lever_add_library(special DOMAIN analysis STRATUM M4 GENERIC ALIAS spe\n    DEPENDS elementary)\n",
            "docs/README.md": block, "docs/README.fr.md": block,
            "docs/integer/README.md": "# `integer` — ℤ, closed and exact\n", "docs/integer/README.fr.md": "# `integer` — ℤ, clos et exact\n",
            "docs/bigint/README.md": "# `bigint` — natural numbers\n", "docs/bigint/README.fr.md": "# `bigint` — les entiers naturels\n",
        }
        files.update(extra)
        return files

    def test_declarations_and_domains(self):
        root = self.tree(self.files())
        self.assertEqual(domains(root), [("numbers", "Numbers", "Nombres"), ("analysis", "Analysis", "Analyse")])
        self.assertEqual(declared(root, "special"), {"domain": "analysis", "stratum": "M4", "alias": "spe", "generic": "yes"})
        self.assertEqual(declared(root, "integer"), {"domain": "numbers", "stratum": "M2"})

    def test_index_is_grouped_by_domain_in_stratum_order(self):
        lines, errors = index(self.tree(self.files()), french=False)
        self.assertEqual(errors, [])
        self.assertEqual(lines, ["### Numbers", "", "| Library | Stratum | Alias | What it gives |", "|---|---|---|---|",
                                 "| [`bigint`](bigint/README.md) | substrate | — | natural numbers |",
                                 "| [`integer`](integer/README.md) | M2 | — | ℤ, closed and exact |", "",
                                 "### Analysis", "", "| Library | Stratum | Alias | What it gives |", "|---|---|---|---|",
                                 "| `special` | M4, generic | `spe` | — |"])
        french, _ = index(self.tree(self.files()), french=True)
        self.assertIn("| [`integer`](integer/README.fr.md) | M2 | — | ℤ, clos et exact |", french)
        self.assertIn("| [`bigint`](bigint/README.fr.md) | substrat | — | les entiers naturels |", french)

    def test_write_then_check(self):
        root = self.tree(self.files())
        self.assertEqual(len(index_errors(root)), 2)                 # both blocks differ
        self.assertEqual(index_errors(root, write=True), [])
        self.assertEqual(index_errors(root), [])
        self.assertIn("### Nombres", (root / "docs/README.fr.md").read_text(encoding="utf-8"))
        self.assertTrue((root / "docs/README.md").read_text(encoding="utf-8").startswith("# index\n<!-- index: begin -->\n### Numbers"))

    def test_unknown_domain_missing_markers_and_title(self):
        unknown = self.files(**{"include/lever/notions/bigint/CMakeLists.txt": "lever_add_library(bigint DOMAIN machines STRATUM substrate)\n"})
        self.assertIn("DOMAIN machines is not a domain", index_errors(self.tree(unknown))[0])
        missing = self.files(**{"include/lever/notions/bigint/CMakeLists.txt": "lever_add_library(bigint STRATUM substrate)\n"})
        self.assertIn("DOMAIN (none)", index_errors(self.tree(missing))[0])
        self.assertIn("markers", index_errors(self.tree(self.files(**{"docs/README.md": "no markers"})))[0])
        untitled = self.files(**{"docs/integer/README.md": "# Integers\n"})
        self.assertIn("the first heading must be", index_errors(self.tree(untitled))[0])


class Aliases(Fixture):
    """One alias per namespace of a library (design/decisions.md S73)."""

    def files(self, **extra):
        files = {
            "include/lever/notions/sets/CMakeLists.txt": "lever_add_library(sets DOMAIN foundations STRATUM M0 GENERIC)\n",
            "include/lever/notions/measure_theory/CMakeLists.txt":
                "lever_add_library(measure_theory DOMAIN analysis STRATUM M4 GENERIC ALIAS meas DEPENDS sets)\n",
            "include/lever/notions/random/CMakeLists.txt": "lever_add_library(random DOMAIN probability STRATUM M3 ALIAS rnd)\n",
            "examples/sets/a.cpp": "namespace sets = lever::sets;\nnamespace meas = lever::measure_theory;\n"
                                   "namespace laws = lever::probability::laws;\nnamespace si = lever::si;\n",
            "docs/random/README.md": "```cpp\nnamespace rnd = lever::random;\n```\n",
        }
        files.update(extra)
        return files

    def test_the_declared_alias_or_the_own_name(self):
        self.assertEqual(alias_errors(self.tree(self.files())), [])

    def test_another_alias_is_refused_wherever_it_is_written(self):
        errors = alias_errors(self.tree(self.files(**{
            "tests/random/a.cpp": "// two\n  namespace random_draws = lever::random;\n",
            "docs/sets/README.fr.md": "namespace s = lever::sets;\n",
            "include/lever/notions/sets/a.hpp": "//     namespace mt = lever::measure_theory;\n"})))
        self.assertEqual(errors, [
            "docs/sets/README.fr.md:1: `namespace s = lever::sets;` — the alias of sets is `sets`",
            "tests/random/a.cpp:2: `namespace random_draws = lever::random;` — the alias of random is `rnd`",
            "include/lever/notions/sets/a.hpp:1: `namespace mt = lever::measure_theory;` — the alias of measure_theory is `meas`"])

    def test_an_alias_is_no_library_and_belongs_to_one(self):
        taken = self.files(**{"include/lever/notions/random/CMakeLists.txt":
                              "lever_add_library(random DOMAIN probability STRATUM M3 ALIAS sets)\n",
                              "docs/random/README.md": ""})
        self.assertEqual(alias_errors(self.tree(taken)), ["library random: its alias `sets` is the name of a library"])
        twice = self.files(**{"include/lever/notions/random/CMakeLists.txt":
                              "lever_add_library(random DOMAIN probability STRATUM M3 ALIAS meas)\n",
                              "docs/random/README.md": ""})
        self.assertEqual(alias_errors(self.tree(twice)), ["library random: its alias `meas` is also the alias of measure_theory"])


class Cited(Fixture):
    """The headers that a page cites exist."""

    def files(self, **extra):
        files = {
            "include/lever/sets": "",
            "include/lever/notions/sets/interval.hpp": "",
            "include/lever/notions/sets/detail/bound.hpp": "",
            "docs/sets/README.md": "Header `<lever/sets>`.\n## `interval` — `notions/sets/interval.hpp`\n"
                                   "(`notions/sets/detail/bound.hpp`, and `<lever/notions/sets/interval.hpp>`)\n",
            "README.md": "`#include <lever/sets>`\n",
        }
        files.update(extra)
        return files

    def test_existing_headers_pass(self):
        self.assertEqual(cited_errors(self.tree(self.files())), [])

    def test_a_path_of_before_a_renaming_is_reported_where_it_is_written(self):
        errors = cited_errors(self.tree(self.files(**{
            "docs/sets/README.fr.md": "un\n`notions/set/interval.hpp` et `notions/sets/intervals.hpp`\n",
            "README.fr.md": "`<lever/set>` puis `<lever/sets>`\n"})))
        self.assertEqual(errors, [
            "docs/sets/README.fr.md:2: cites `notions/set/interval.hpp`, which is no file of include/lever/",
            "docs/sets/README.fr.md:2: cites `notions/sets/intervals.hpp`, which is no file of include/lever/",
            "README.fr.md:1: cites `<lever/set>`, which is no public header"])

    def test_code_outside_the_pages_is_not_read(self):
        self.assertEqual(cited_errors(self.tree(self.files(**{"design/decisions.md": "`notions/linear/matrix.hpp`\n"}))), [])


class Repository(unittest.TestCase):
    def test_the_repository_passes(self):
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(main(["--root", str(ROOT)]), 0)


if __name__ == "__main__":
    unittest.main()
