"""Conflicts of names (design/decisions.md S52): hiding of a namespace's variable by a local, two
kinds under one name, public or not; the declared conflicts. The syntax tree itself needs libclang
(the Names job); these tests exercise the rules on declarations."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from names import Declaration, conflicts  # noqa: E402


def d(namespace, name, kind, where="x.hpp:1"):
    return Declaration(tuple(namespace.split("::")) if namespace else (), name, kind, where)


class Hiding(unittest.TestCase):
    def test_a_local_hides_a_variable_of_an_enclosing_namespace(self):
        found = conflicts([d("lever", "all", "variable")], [(d("lever::detail::md", "all", "variable", "v.hpp:9"), "variable")])
        self.assertEqual(len(found), 1)
        self.assertIn("rename the variable", found[0][1])
        self.assertIn("v.hpp:9", found[0][1])

    def test_a_local_in_another_namespace_hides_nothing(self):
        self.assertEqual(conflicts([d("lever::si", "one", "variable")], [(d("lever", "one", "variable"), "variable")]), [])

    def test_a_local_that_hides_a_type_is_not_reported(self):
        self.assertEqual(conflicts([d("lever", "magnitude", "type")], [(d("lever", "magnitude", "variable"), "variable")]), [])

    def test_parameters_count(self):
        found = conflicts([d("lever", "one", "variable")], [(d("lever", "one", "parameter"), "parameter")])
        self.assertIn("rename the parameter", found[0][1])


class Kinds(unittest.TestCase):
    def test_two_public_kinds_are_a_question_for_the_user(self):
        found = conflicts([d("lever", "real", "type"), d("lever", "real", "function")], [])
        self.assertEqual(found[0][0], "kinds lever::real")
        self.assertIn("a question of design for the user", found[0][1])

    def test_an_internal_one_is_renamed(self):
        found = conflicts([d("lever::detail", "x", "type"), d("lever::detail", "x", "variable")], [])
        self.assertIn("rename the internal one", found[0][1])

    def test_overloads_are_no_conflict(self):
        self.assertEqual(conflicts([d("lever", "exp", "function"), d("lever", "exp", "function", "y.hpp:2")], []), [])


if __name__ == "__main__":
    unittest.main()
