"""The reach of the libraries (design/decisions.md S70): what a change adds to what a library reaches."""

import contextlib
import io
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "ci" / "project"))
from reach import changes, declared, main, reach  # noqa: E402

BASE = {"core": set(), "bigint": set(), "fpa": {"bigint"}, "algebra": set(), "integer": {"algebra", "bigint"},
        "rational": {"algebra", "integer"}, "linear": {"algebra"}}


class Declared(unittest.TestCase):
    def test_depends_of_every_form(self):
        texts = ["# a comment\nlever_add_library(integer DOMAIN numbers STRATUM M2 DEPENDS algebra bigint sets)\n",
                 "lever_add_library(linear DOMAIN linear_algebra STRATUM M3 GENERIC DEPENDS algebra)\n",
                 "lever_add_library(probability DOMAIN probability STRATUM M5\n    DEPENDS algebra bigint\n            special)\n",
                 "lever_add_library(core DOMAIN infrastructure STRATUM none)\n"]
        self.assertEqual(declared(texts), {"integer": {"algebra", "bigint", "sets"}, "linear": {"algebra"},
                                           "probability": {"algebra", "bigint", "special"}, "core": set()})


class Reach(unittest.TestCase):
    def test_through_the_dependencies_without_the_core(self):
        graph = dict(BASE, rational={"algebra", "integer", "core"})
        self.assertEqual(reach(graph)["rational"], {"algebra", "integer", "bigint"})
        self.assertEqual(reach(graph)["bigint"], set())

    def test_a_cycle_does_not_loop(self):
        self.assertEqual(reach({"a": {"b"}, "b": {"a"}}), {"a": {"b"}, "b": {"a"}})


class Changes(unittest.TestCase):
    def test_nothing_new(self):
        self.assertEqual(changes(BASE, BASE), [])
        self.assertEqual(changes(BASE, dict(BASE, rational={"integer"})), [])        # it still reaches algebra

    def test_gained_through_a_dependency(self):
        head = dict(BASE, integer={"algebra", "bigint", "fpa"})
        self.assertEqual(changes(BASE, head), ["integer now reaches fpa (directly)",
                                               "rational now reaches fpa (through integer)"])

    def test_gained_directly_and_a_new_library(self):
        head = dict(BASE, linear={"algebra", "rational"}, graphs=set(), meshes={"linear"})
        self.assertEqual(changes(BASE, head), ["graphs is new: it reaches nothing but the core",
                                               "linear now reaches bigint (through rational), integer (through rational), "
                                               "rational (directly)",
                                               "meshes is new: it reaches algebra, bigint, integer, linear, rational"])


class Repository(unittest.TestCase):
    def test_runs_and_never_blocks(self):
        with contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(main(["--root", str(ROOT), "--base", "HEAD"]), 0)
            self.assertEqual(main(["--root", str(ROOT), "--base", "no-such-commit"]), 0)
        self.assertIn("Reach of the libraries", out.getvalue())
        self.assertIn("not compared with no-such-commit", out.getvalue())


if __name__ == "__main__":
    unittest.main()
