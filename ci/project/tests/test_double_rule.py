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


def library(name, stratum, *depends, generic=False):
    return {"name": name, "stratum": stratum, "generic": generic, "depends": list(depends),
            "declared": f"include/lever/notions/{name}/CMakeLists.txt"}


def depending(libraries, **depends):
    """The libraries, with the DEPENDS given by name (`fpa="core base"`)."""
    return [dict(d, depends=depends[d["name"]].split()) if d["name"] in depends else d for d in libraries]


class Fixture(unittest.TestCase):
    """A temporary repository: libraries (JSON) and headers {logical path: text}."""

    def tree(self, libraries, headers, files=None):
        """`files`: other files of the repository {path: text}; a generic library gets its test with
        types of a user unless `files` says otherwise (None: no such test)."""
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
            depends = "".join(f" {word}" for word in ["DEPENDS", *d["depends"]] if d["depends"])
            generic = " GENERIC" if d["generic"] else ""
            cmake.write_text(f"# {d['name']}\nlever_add_library({d['name']} STRATUM {d['stratum']}{generic}{depends})\n")
        others = {f"tests/{d['name']}/foreign.cpp": '#include "../support/foreign.hpp"\n' for d in libraries if d["generic"]}
        others.update(files or {})
        for name, text in others.items():
            if text is not None:
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text)
        (root / "build").mkdir(exist_ok=True)
        libraries_file = root / "build" / "lever-libraries.json"
        libraries_file.write_text(json.dumps({"libraries": libraries}))
        return libraries_file, root

    def check(self, libraries, headers, files=None):
        checker = Checker(*self.tree(libraries, headers, files))
        return checker, checker.run()

    def rules(self, libraries, headers, files=None):
        return sorted({v.rule for v in self.check(libraries, headers, files)[1]})


def includes(*targets, comment=""):
    return "#pragma once\n" + "".join(f"#include <{t}>{comment}\n" for t in targets)


class Strata(Fixture):
    def test_lower_stratum_allowed(self):
        self.assertEqual(self.rules([library("order", "M1", generic=True), library("integer", "M2", "order")],
                                    {"lever/integer": includes("lever/order")}), [])

    def test_higher_stratum_refused(self):
        _, found = self.check([library("order", "M1", generic=True), library("integer", "M2", generic=True)],
                              {"lever/notions/order/lattice.hpp": "#pragma once\n\n#include <lever/integer>\n"})
        self.assertEqual([str(v) for v in found],
                         ["include/lever/notions/order/lattice.hpp:3: rule 1: order (M1) includes integer of the "
                          "higher stratum M2",
                          "include/lever/notions/order/lattice.hpp:3: rule 10: order includes integer without "
                          "declaring it in DEPENDS (double_rule.py --write writes it)"])

    def test_metrology_is_above_every_mathematical_stratum(self):
        self.assertEqual(self.rules([library("random", "M5", "units", generic=True), library("units", "P0", generic=True)],
                                    {"lever/random": includes("lever/units")}), [1])

    def test_depends_on_higher_stratum_refused(self):
        _, found = self.check([library("order", "M1", "integer", generic=True), library("integer", "M2", generic=True)],
                              {"lever/order": includes("lever/integer")})
        self.assertEqual([(v.path, v.line, v.rule) for v in found],            # the declaration, and the include
                         [("include/lever/notions/order/CMakeLists.txt", 2, 1), ("include/lever/order", 2, 1)])

    def test_relative_include_belongs_to_the_included_library(self):
        self.assertEqual(self.rules([library("order", "M1", "integer", generic=True), library("integer", "M2", generic=True)],
                                    {"lever/notions/order/a.hpp": '#include "../integer/b.hpp"\n',
                                     "lever/notions/integer/b.hpp": "#pragma once\n"}), [1, 6])   # and quotes: rule 6


class OutsideStrata(Fixture):
    LIBRARIES = [library("core", "none"), library("base", "none"), library("fpa", "substrate"),
               library("mdarray", "substrate"), library("tensor", "M3", generic=True)]

    def test_anyone_includes_core_and_substrate(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, tensor="fpa"),
                                    {"lever/tensor": includes("lever/core", "lever/fpa"),
                                     "lever/fpa": includes("lever/core")}), [])

    def test_core_includes_no_substrate_and_no_stratum(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, core="fpa"), {"lever/core": includes("lever/fpa")}), [1])
        self.assertEqual(self.rules(depending(self.LIBRARIES, core="tensor"), {"lever/core": includes("lever/tensor")}), [1])

    def test_substrate_includes_no_stratum(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, fpa="tensor"), {"lever/fpa": includes("lever/tensor")}), [1])

    def test_same_class_allowed_when_declared(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, mdarray="fpa", core="base"),
                                    {"lever/mdarray": includes("lever/fpa"), "lever/core": includes("lever/base")}), [])

    def test_generic_is_for_the_strata(self):
        self.assertEqual(self.rules([library("core", "none", generic=True)], {}), [3])
        self.assertEqual(self.rules([library("fpa", "substrate", generic=True)], {}), [3])
        self.assertEqual(self.rules([library("fpa", "substrate"), library("order", "M1", generic=True)], {}), [])


class Generic(Fixture):
    """The base of the order (rule 1; design/decisions.md S69) and the generic mark (rule 3; S66)."""

    LIBRARIES = [library("core", "none"), library("fpa", "substrate"), library("logic", "M0", generic=True),
                 library("order", "M1", generic=True), library("real", "M2"), library("ring", "M3", generic=True),
                 library("analysis", "M4", generic=True), library("functions", "M4")]

    def test_theories_and_substrate_ignore_each_other(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, order="fpa"), {"lever/order": includes("lever/fpa")}), [1])
        self.assertEqual(self.rules(depending(self.LIBRARIES, logic="fpa"), {"lever/logic": includes("lever/fpa")}), [1])
        self.assertEqual(self.rules(depending(self.LIBRARIES, fpa="logic"), {"lever/fpa": includes("lever/logic")}), [1])
        _, found = self.check(depending(self.LIBRARIES, order="fpa"), {"lever/order": includes("lever/fpa")})
        self.assertIn("the theories and the substrate ignore each other", found[-1].message)

    def test_above_the_theories_anyone_includes_the_substrate(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, real="fpa order", ring="fpa"),
                                    {"lever/real": includes("lever/fpa", "lever/order"),
                                     "lever/ring": includes("lever/fpa")}), [])

    def test_generic_includes_no_concrete_library(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, analysis="real"), {"lever/analysis": includes("lever/real")}), [3])
        self.assertEqual(self.rules(depending(self.LIBRARIES, ring="real"), {"lever/ring": includes("lever/real")}), [3])
        self.assertEqual(self.rules(depending(self.LIBRARIES, analysis="functions"),       # of its own stratum too
                                    {"lever/analysis": includes("lever/functions")}), [3])

    def test_generic_includes_generic_and_concrete_includes_both(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, analysis="ring order", functions="analysis real"),
                                    {"lever/analysis": includes("lever/ring", "lever/order"),
                                     "lever/functions": includes("lever/analysis", "lever/real")}), [])

    def test_named_specialization_allowed(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, analysis="real"), {
            "lever/notions/analysis/real.hpp": includes("lever/real", comment="  // lever: specialization")}), [])

    def test_specialization_does_not_lift_the_strata(self):
        self.assertEqual(self.rules([library("order", "M1", "real", generic=True), library("real", "M2")], {
            "lever/order": includes("lever/real", comment="  // lever: specialization")}), [1])


class ForeignTests(Fixture):
    """Rule 11 (design/decisions.md S67): a generic library is tested with types of a user."""

    LIBRARIES = [library("core", "none"), library("logic", "M0", generic=True), library("real", "M2"),
                 library("ring", "M3", generic=True)]
    TEST, EXCEPTIONS = "tests/ring/foreign.cpp", "ci/project/foreign_test_exceptions.txt"
    FOREIGN = '#include <lever/ring>\n\n#include "../support/foreign.hpp"\n'

    def found(self, files, libraries=None):
        _, found = self.check(libraries or self.LIBRARIES, {}, files)
        return [(v.path, v.line, v.rule) for v in found]

    def test_a_generic_library_has_its_test(self):
        self.assertEqual(self.found({self.TEST: self.FOREIGN}), [])
        self.assertEqual(self.found({self.TEST: None}), [("include/lever/notions/ring/CMakeLists.txt", 2, 11)])
        self.assertEqual(self.found({}, [library("core", "none"), library("real", "M2")]), [])       # concrete: none asked

    def test_the_test_uses_the_types_of_a_user_and_no_concrete_library(self):
        self.assertEqual(self.found({self.TEST: "#include <lever/ring>\n"}), [(self.TEST, 1, 11)])
        leaning = self.FOREIGN + "#include <lever/logic>\n#include <lever/core>\n#include <lever/notions/real/a.hpp>\n"
        self.assertEqual(self.found({self.TEST: leaning}), [(self.TEST, 6, 11)])                       # real only

    def test_exceptions_are_declared_with_a_reason_and_stay_true(self):
        no_test = {"tests/logic/foreign.cpp": None}
        self.assertEqual(self.found(no_test | {self.EXCEPTIONS: "# why\nlogic: no type parameter\n"}), [])
        self.assertEqual(self.found(no_test | {self.EXCEPTIONS: "logic\n"}), [(self.EXCEPTIONS, 1, 11)])       # no reason
        self.assertEqual(self.found({self.EXCEPTIONS: "logic: no type parameter\n"}), [(self.EXCEPTIONS, 1, 11)])   # it has one
        self.assertEqual(self.found({self.EXCEPTIONS: "real: concrete\n\nghost: gone\n"}),
                         [(self.EXCEPTIONS, 1, 11), (self.EXCEPTIONS, 3, 11)])


class Declarations(Fixture):
    """Rule 10 (design/decisions.md S64): every dependency is declared, every declaration is used."""

    LIBRARIES = [library("core", "none"), library("order", "M1", generic=True), library("group", "M1", generic=True),
                 library("integer", "M2")]

    def test_every_include_is_declared_whatever_the_stratum(self):
        same = {"lever/group": includes("lever/order")}
        self.assertEqual(self.rules(self.LIBRARIES, same), [10])
        self.assertEqual(self.rules(depending(self.LIBRARIES, group="order"), same), [])
        lower = {"lever/integer": includes("lever/order")}
        self.assertEqual(self.rules(self.LIBRARIES, lower), [10])
        self.assertEqual(self.rules(depending(self.LIBRARIES, integer="order"), lower), [])

    def test_the_core_is_implicit(self):
        headers = {"lever/integer": includes("lever/core")}
        self.assertEqual(self.rules(self.LIBRARIES, headers), [])
        _, found = self.check(depending(self.LIBRARIES, integer="core"), headers)
        self.assertEqual([(v.path, v.line, v.rule) for v in found], [("include/lever/notions/integer/CMakeLists.txt", 2, 10)])
        self.assertIn("none declares it", found[0].message)

    def test_a_declaration_is_used(self):
        _, found = self.check(depending(self.LIBRARIES, integer="order"), {})
        self.assertEqual([(v.path, v.line, v.rule) for v in found], [("include/lever/notions/integer/CMakeLists.txt", 2, 10)])
        self.assertIn("includes none of its headers", found[0].message)

    def test_unknown_library_refused(self):
        self.assertEqual(self.rules(depending(self.LIBRARIES, order="ghost"), {}), [10])

    def test_cycle_refused(self):
        _, found = self.check(depending(self.LIBRARIES, group="order", order="group"),
                              {"lever/notions/group/a.hpp": includes("lever/notions/order/b.hpp"),
                               "lever/notions/order/b.hpp": "#pragma once\n",
                               "lever/notions/order/c.hpp": includes("lever/notions/group/d.hpp"),
                               "lever/notions/group/d.hpp": "#pragma once\n"})     # no cycle of headers
        self.assertEqual(len(found), 1)
        self.assertIn("cycle: group → order → group", found[0].message)
        self.assertEqual((found[0].path, found[0].line, found[0].rule), ("include/lever/notions/group/CMakeLists.txt", 2, 10))

    def test_write(self):
        libraries = self.LIBRARIES + [library(name, "M2") for name in
                                      ("a_long_library_name", "another_long_library_name", "a_third_long_library_name",
                                       "yet_another_long_library_name")]
        libraries_file, root = self.tree(depending(libraries, order="group"), {
            "lever/integer": includes("lever/core", "lever/order", "lever/group"),
            "lever/group": includes("lever/order", "lever/a_long_library_name", "lever/another_long_library_name",
                                    "lever/a_third_long_library_name", "lever/yet_another_long_library_name",
                                    "lever/integer")})
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(main(["--libraries", str(libraries_file), "--root", str(root), "--write"]), 0)
        self.assertIn("3 declaration(s) written; configure again", out.getvalue())

        def declaration(name):
            return (root / "include" / "lever" / "notions" / name / "CMakeLists.txt").read_text()
        self.assertEqual(declaration("integer"), "# integer\nlever_add_library(integer STRATUM M2 DEPENDS group order)\n")
        self.assertEqual(declaration("order"), "# order\nlever_add_library(order STRATUM M1 GENERIC)\n")       # removed
        self.assertEqual(declaration("core"), "# core\nlever_add_library(core STRATUM none)\n")                # untouched
        self.assertEqual(declaration("group"), "# group\nlever_add_library(group STRATUM M1 GENERIC\n"
                                               "    DEPENDS a_long_library_name a_third_long_library_name another_long_library_name "
                                               "integer order\n"
                                               "            yet_another_long_library_name)\n")
        with contextlib.redirect_stdout(io.StringIO()) as out:        # written once: nothing more to write
            self.assertEqual(main(["--libraries", str(libraries_file), "--root", str(root), "--write"]), 0)
        self.assertIn("0 declaration(s) written.", out.getvalue())


class Ownership(Fixture):
    def test_unowned_header_refused(self):
        _, found = self.check([library("core", "none")], {"lever/core": "", "lever/notions/stray/x.hpp": ""})
        self.assertEqual([(v.path, v.rule) for v in found], [("include/lever/notions/stray/x.hpp", 4)])

    def test_include_of_an_undeclared_library_refused(self):
        self.assertEqual(self.rules([library("core", "none")], {"lever/core": includes("lever/ghost")}), [4])


class StrataIndicators(Fixture):
    """Non-blocking: the declared stratum beside the highest included (charter §5.2 item 7)."""

    def test_gaps_widest_first(self):
        libraries = [library("core", "none"), library("order", "M1", generic=True), library("integer", "M2", "order"),
                     library("draws", "M5"), library("laws", "M5", "draws", "integer")]
        checker, found = self.check(libraries, {"lever/notions/integer/a.hpp": includes("lever/order"),
                                                "lever/notions/draws/a.hpp": includes("lever/core"),
                                                "lever/notions/laws/a.hpp": includes("lever/draws", "lever/integer")})
        self.assertEqual(found, [])
        rows = [row for row in checker.indicators() if row[0].startswith("Stratum of")]
        self.assertEqual(rows, [("Stratum of draws", "declared M5, includes at most the core only"),      # 7 strata
                                ("Stratum of order", "declared M1, includes at most the core only"),      # 3
                                ("Stratum of integer", "declared M2, includes at most M1")])              # 1


class Layout(Fixture):
    """The layout of the headers (design/decisions.md S62): rules 6 to 9."""

    CORE = [library("core", "none")]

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
            self.assertEqual(self.rules([library(name, "none")], {}), [8], name)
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
        checker, found = self.check([library("core", "none")],
                                    {"lever/notions/core/a.hpp": includes("lever/notions/core/b.hpp"),
                                     "lever/notions/core/b.hpp": includes("lever/notions/core/a.hpp")})
        self.assertEqual([v.rule for v in found], [5])
        self.assertIn("include cycle: lever/notions/core/a.hpp → lever/notions/core/b.hpp", found[0].message)
        rows = dict(checker.indicators())
        self.assertEqual(rows["Strongly connected components of the header graph"], "2 for 3 headers")
        self.assertIn("lever/notions/core/a.hpp → lever/notions/core/b.hpp", rows["Header cycle"])

    def test_exit_status(self):
        libraries_file, root = self.tree([library("order", "M1", generic=True), library("integer", "M2")],
                                       {"lever/order": includes("lever/integer")})
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(main(["--libraries", str(libraries_file), "--root", str(root)]), 1)
        self.assertIn("include/lever/order:2: rule 1:", out.getvalue())


class Repository(Fixture):
    """The repository's own headers, with the libraries declared in its CMake files."""

    CALL = re.compile(r"lever_add_library\(\s*(\w+)\s+DOMAIN\s+\w+\s+STRATUM\s+(\w+)(\s+GENERIC)?(?:\s+ALIAS\s+\w+)?(?:\s+DEPENDS\s+([^)]*))?\)")

    def test_repository_passes(self):
        libraries = []
        for cmake in sorted((ROOT / "include" / "lever" / "notions").glob("*/CMakeLists.txt")):
            for name, stratum, generic, depends in self.CALL.findall(cmake.read_text()):
                libraries.append({"name": name, "stratum": stratum, "generic": bool(generic), "depends": depends.split(),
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
