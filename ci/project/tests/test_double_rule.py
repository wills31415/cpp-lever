"""The double rule (charter §5.1) on small fixture trees, and on the repository itself."""

import contextlib
import io
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "ci" / "project"))
from double_rule import RESERVED, Checker, depth, main  # noqa: E402


def library(name, level, stratum, *depends):
    return {"name": name, "level": level, "stratum": stratum, "depends": list(depends),
            "declared": f"include/lever/notions/{name}/CMakeLists.txt"}


class Fixture(unittest.TestCase):
    """A temporary repository: libraries (JSON) and headers {logical path: text}."""

    def tree(self, libraries, headers):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        headers = dict(headers)
        for d in libraries:          # a public header for each library that has none: it includes its notions
            notions = sorted(h for h in headers if h.startswith(f"lever/notions/{d['name']}/") and "/detail/" not in h)
            headers.setdefault(f"lever/{d['name']}", includes(*notions))
        for logical, text in headers.items():
            path = root / "include" / logical
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        for d in libraries:
            cmake = root / d["declared"]
            cmake.parent.mkdir(parents=True, exist_ok=True)
            cmake.write_text(f"# {d['name']}\nlever_add_library({d['name']} LEVEL {d['level']} STRATUM {d['stratum']})\n")
        (root / "build").mkdir(exist_ok=True)
        libraries_file = root / "build" / "lever-libraries.json"
        libraries_file.write_text(json.dumps({"libraries": libraries}))
        return libraries_file, root

    def check(self, libraries, headers):
        checker = Checker(*self.tree(libraries, headers))
        return checker, checker.run()

    def rules(self, libraries, headers):
        return sorted({v.rule for v in self.check(libraries, headers)[1]})


def includes(*targets, comment=""):
    return "#pragma once\n" + "".join(f"#include <{t}>{comment}\n" for t in targets)


class Strata(Fixture):
    def test_lower_stratum_allowed(self):
        self.assertEqual(self.rules([library("order", "L1", "M1"), library("integer", "L3", "M2")],
                                    {"lever/integer": includes("lever/order")}), [])

    def test_higher_stratum_refused(self):
        _, found = self.check([library("order", "L1", "M1"), library("integer", "L4", "M2")],
                              {"lever/notions/order/lattice.hpp": "#pragma once\n\n#include <lever/integer>\n"})
        self.assertEqual([str(v) for v in found],
                         ["include/lever/notions/order/lattice.hpp:3: rule 1: order (M1) includes integer of the "
                          "higher stratum M2"])

    def test_metrology_is_above_every_mathematical_stratum(self):
        self.assertEqual(self.rules([library("random", "L4", "M7"), library("units", "L5", "P0")],
                                    {"lever/random": includes("lever/units")}), [1])

    def test_same_stratum_needs_depends(self):
        headers = {"lever/group": includes("lever/order")}
        self.assertEqual(self.rules([library("group", "L1", "M1"), library("order", "L1", "M1")], headers), [1])
        self.assertEqual(self.rules([library("group", "L1", "M1", "order"), library("order", "L1", "M1")], headers), [])

    def test_depends_cycle_refused(self):
        _, found = self.check([library("group", "L1", "M1", "order"), library("order", "L1", "M1", "group")], {})
        self.assertEqual(len(found), 1)
        self.assertIn("cycle: group → order → group", found[0].message)
        self.assertEqual((found[0].path, found[0].line), ("include/lever/notions/group/CMakeLists.txt", 2))

    def test_depends_on_higher_stratum_or_unknown_refused(self):
        self.assertEqual(self.rules([library("order", "L1", "M1", "integer"), library("integer", "L3", "M2")], {}), [1])
        self.assertEqual(self.rules([library("order", "L1", "M1", "ghost")], {}), [1])

    def test_relative_include_belongs_to_the_included_library(self):
        self.assertEqual(self.rules([library("order", "L1", "M1"), library("integer", "L4", "M2")],
                                    {"lever/notions/order/a.hpp": '#include "../integer/b.hpp"\n',
                                     "lever/notions/integer/b.hpp": "#pragma once\n"}), [1, 6])   # and quotes: rule 6


class OutsideStrata(Fixture):
    LIBRARIES = [library("core", "L0", "none"), library("base", "L0", "none"), library("fpa", "L2", "substrate"),
               library("mdarray", "L2", "substrate"), library("tensor", "L4", "M3")]

    def test_anyone_includes_core_and_substrate(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/tensor": includes("lever/core", "lever/fpa"),
                                                   "lever/fpa": includes("lever/core")}), [])

    def test_core_includes_no_substrate_and_no_stratum(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/core": includes("lever/fpa")}), [1])
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/core": includes("lever/tensor")}), [1])

    def test_substrate_includes_no_stratum(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/fpa": includes("lever/tensor")}), [1])

    def test_same_class_needs_depends(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/mdarray": includes("lever/fpa")}), [1])
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/core": includes("lever/base")}), [1])
        declared = self.LIBRARIES[:3] + [library("mdarray", "L2", "substrate", "fpa")] + self.LIBRARIES[4:]
        self.assertEqual(self.rules(declared, {"lever/mdarray": includes("lever/fpa")}), [])

    def test_level_must_match_the_class(self):
        self.assertEqual(self.rules([library("core", "L1", "none")], {}), [1])
        self.assertEqual(self.rules([library("fpa", "L2", "M2")], {}), [1])


class Levels(Fixture):
    LIBRARIES = [library("core", "L0", "none"), library("fpa", "L2", "substrate"), library("order", "L1", "M1"),
               library("real", "L3", "M2"), library("analysis", "L4", "M4"), library("ring", "L1", "M3")]

    def test_theories_and_substrate_ignore_each_other(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/order": includes("lever/fpa")}), [2])

    def test_realizations_may_use_both(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/real": includes("lever/fpa", "lever/order")}), [])

    def test_no_realization_in_theories_constructions_physics(self):
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/analysis": includes("lever/real")}), [3])
        self.assertEqual(self.rules(self.LIBRARIES, {"lever/ring": includes("lever/real")}), [3])

    def test_named_specialization_allowed(self):
        self.assertEqual(self.rules(self.LIBRARIES, {
            "lever/notions/analysis/real.hpp": includes("lever/real", comment="  // lever: specialization")}), [])

    def test_specialization_does_not_lift_the_strata(self):
        self.assertEqual(self.rules([library("order", "L1", "M1"), library("real", "L3", "M2")], {
            "lever/order": includes("lever/real", comment="  // lever: specialization")}), [1])


class Ownership(Fixture):
    def test_unowned_header_refused(self):
        _, found = self.check([library("core", "L0", "none")], {"lever/core": "", "lever/notions/stray/x.hpp": ""})
        self.assertEqual([(v.path, v.rule) for v in found], [("include/lever/notions/stray/x.hpp", 4)])

    def test_include_of_an_undeclared_library_refused(self):
        self.assertEqual(self.rules([library("core", "L0", "none")], {"lever/core": includes("lever/ghost")}), [4])


class StrataIndicators(Fixture):
    """Non-blocking: the declared stratum beside the highest included (charter §5.2 item 7)."""

    def test_gaps_widest_first(self):
        libraries = [library("core", "L0", "none"), library("order", "L1", "M1"), library("integer", "L3", "M2"),
                     library("draws", "L3", "M6"), library("laws", "L3", "M6", "draws")]
        checker, found = self.check(libraries, {"lever/notions/integer/a.hpp": includes("lever/order"),
                                                "lever/notions/draws/a.hpp": includes("lever/core"),
                                                "lever/notions/laws/a.hpp": includes("lever/draws", "lever/integer")})
        self.assertEqual(found, [])
        rows = [row for row in checker.indicators() if row[0].startswith("Stratum of")]
        self.assertEqual(rows, [("Stratum of draws", "declared M6, includes at most the core only"),      # 8 strata
                                ("Stratum of order", "declared M1, includes at most the core only"),      # 3
                                ("Stratum of integer", "declared M2, includes at most M1")])              # 1


class Layout(Fixture):
    """The layout of the headers (design/decisions.md S62): rules 6 to 9."""

    CORE = [library("core", "L0", "none")]

    def test_quoted_include_refused(self):
        _, found = self.check(self.CORE, {"lever/notions/core/a.hpp": '#pragma once\n#include "b.hpp"\n',
                                          "lever/notions/core/b.hpp": "#pragma once\n"})
        self.assertEqual([(v.path, v.line, v.rule) for v in found], [("include/lever/notions/core/a.hpp", 2, 6)])

    def test_public_header_holds_only_includes(self):
        _, found = self.check(self.CORE, {"lever/core": "// -*- C++ -*-\n// Core.\n#pragma once\n\n#include <lever/notions/core/a.hpp>  // why\n"
                                                        "namespace lever {}\n",
                                          "lever/notions/core/a.hpp": "#pragma once\n"})
        self.assertEqual([(v.path, v.line, v.rule) for v in found], [("include/lever/core", 6, 7)])

    def test_every_notion_is_reached_except_details(self):
        headers = {"lever/core": includes("lever/notions/core/a.hpp"),
                   "lever/notions/core/a.hpp": includes("lever/notions/core/b.hpp"),
                   "lever/notions/core/b.hpp": "#pragma once\n",
                   "lever/notions/core/detail/private.hpp": "#pragma once\n"}
        self.assertEqual(self.rules(self.CORE, headers), [])
        headers["lever/notions/core/alone.hpp"] = "#pragma once\n"
        _, found = self.check(self.CORE, headers)
        self.assertEqual([(v.path, v.rule) for v in found], [("include/lever/notions/core/alone.hpp", 7)])

    def test_reserved_names_refused(self):
        for name in ("aux", "com1"):
            self.assertEqual(self.rules([library(name, "L0", "none")], {}), [8], name)
        self.assertIn("notions", RESERVED)      # the directory of the notions

    def test_examples_include_public_headers_only(self):
        libraries_file, root = self.tree(self.CORE, {"lever/notions/core/a.hpp": "#pragma once\n"})
        (root / "examples" / "core").mkdir(parents=True)
        (root / "examples" / "core" / "good.cpp").write_text("#include <lever/core>\n#include <vector>\nint main() {}\n")
        self.assertEqual(Checker(libraries_file, root).run(), [])
        (root / "examples" / "core" / "bad.cpp").write_text("#include <lever/core>\n#include <lever/notions/core/a.hpp>\nint main() {}\n")
        found = Checker(libraries_file, root).run()
        self.assertEqual([(v.path, v.line, v.rule) for v in found], [("examples/core/bad.cpp", 2, 9)])


class Indicators(Fixture):
    def test_depth_counts_libraries_on_the_longest_chain(self):
        self.assertEqual(depth({"a": {"b"}, "b": {"c"}, "c": set(), "d": {"c"}}), 3)
        self.assertEqual(depth({"a": {"b"}, "b": {"a"}}), 1)
        self.assertEqual(depth({}), 0)

    def test_header_cycle_is_refused(self):
        checker, found = self.check([library("core", "L0", "none")],
                                    {"lever/notions/core/a.hpp": includes("lever/notions/core/b.hpp"),
                                     "lever/notions/core/b.hpp": includes("lever/notions/core/a.hpp")})
        self.assertEqual([v.rule for v in found], [5])
        self.assertIn("include cycle: lever/notions/core/a.hpp → lever/notions/core/b.hpp", found[0].message)
        rows = dict(checker.indicators())
        self.assertEqual(rows["Strongly connected components of the header graph"], "2 for 3 headers")
        self.assertIn("lever/notions/core/a.hpp → lever/notions/core/b.hpp", rows["Header cycle"])

    def test_exit_status(self):
        libraries_file, root = self.tree([library("order", "L1", "M1"), library("integer", "L3", "M2")],
                                       {"lever/order": includes("lever/integer")})
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(main(["--libraries", str(libraries_file), "--root", str(root)]), 1)
        self.assertIn("include/lever/order:2: rule 1:", out.getvalue())


class Repository(Fixture):
    """The repository's own headers, with the libraries declared in its CMake files."""

    CALL = re.compile(r"lever_add_library\(\s*(\w+)\s+DOMAIN\s+\w+\s+LEVEL\s+(\w+)\s+STRATUM\s+(\w+)(?:\s+DEPENDS\s+([^)]*))?\)")

    def test_repository_passes(self):
        libraries = []
        for cmake in sorted((ROOT / "include" / "lever" / "notions").glob("*/CMakeLists.txt")):
            for name, level, stratum, depends in self.CALL.findall(cmake.read_text()):
                libraries.append({"name": name, "level": level, "stratum": stratum, "depends": depends.split(),
                                "declared": cmake.relative_to(ROOT).as_posix()})
        self.assertIn("core", [d["name"] for d in libraries])
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        libraries_file = Path(directory.name) / "lever-libraries.json"
        libraries_file.write_text(json.dumps({"libraries": libraries}))
        checker = Checker(libraries_file, ROOT)
        self.assertEqual([str(v) for v in checker.run()], [])
        self.assertGreater(len(checker.headers), 0)


if __name__ == "__main__":
    unittest.main()
