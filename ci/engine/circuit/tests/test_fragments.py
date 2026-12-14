"""Unit tests of the pure functions of the circuit (no network, no git)."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from fragments import (Fragment, assemble_section, bump, extract_section, format_entry,  # noqa: E402
                       insert_section, parse_fragment_name, parse_version, release_level, render_version)

KINDS = ["breaking", "feature", "fix", "internal"]
TITLES = [("breaking", "Breaking changes"), ("feature", "Features"), ("fix", "Fixes"), ("internal", "Internal")]
HEADER = "# Changelog\n\nIntro.\n"


class FragmentNames(unittest.TestCase):
    def test_valid(self):
        self.assertEqual(parse_fragment_name("ci-circuit.internal.md", KINDS), ("ci-circuit", "internal"))
        self.assertEqual(parse_fragment_name("r2.fix.md", KINDS), ("r2", "fix"))

    def test_invalid(self):
        for name in ["README.md", "x.md", "x.unknown.md", "Upper.fix.md", "-x.fix.md", "x.fix.txt",
                     "a.b.fix.md", ".fix.md"]:
            self.assertIsNone(parse_fragment_name(name, KINDS), name)


class Versions(unittest.TestCase):
    def test_render(self):
        template = "#define V @VERSION@\n#define A @MAJOR@\n#define B @MINOR@\n#define C @PATCH@\n"
        self.assertEqual(render_version(template, (1, 20, 3)), "#define V 1.20.3\n#define A 1\n#define B 20\n#define C 3\n")

    def test_stale_version_files(self):
        import tempfile
        from version_files import stale
        with tempfile.TemporaryDirectory() as directory:
            top = Path(directory)
            (top / "VERSION").write_text("0.5.0\n")
            (top / "t.in").write_text("v@VERSION@ @MINOR@\n")
            templates = (("out/v.txt", "t.in"),)
            self.assertEqual(stale(top, "VERSION", templates), {"out/v.txt": "v0.5.0 5\n"})
            (top / "out").mkdir()
            (top / "out/v.txt").write_text("v0.5.0 5\n")
            self.assertEqual(stale(top, "VERSION", templates), {})
            (top / "VERSION").write_text("0.6.0\n")
            self.assertEqual(list(stale(top, "VERSION", templates)), ["out/v.txt"])

    def test_parse(self):
        self.assertEqual(parse_version("1.2.3\n"), (1, 2, 3))
        for bad in ["1.2", "v1.2.3", "1.2.3-rc1", ""]:
            with self.assertRaises(ValueError):
                parse_version(bad)

    def test_level(self):
        self.assertEqual(release_level([]), "none")
        self.assertEqual(release_level(["none", "patch"]), "patch")
        self.assertEqual(release_level(["patch", "major", "minor"]), "major")

    def test_before_one(self):
        self.assertEqual(bump((0, 0, 0), "major"), (0, 1, 0))
        self.assertEqual(bump((0, 3, 4), "major"), (0, 4, 0))
        self.assertEqual(bump((0, 3, 4), "minor"), (0, 4, 0))
        self.assertEqual(bump((0, 3, 4), "patch"), (0, 3, 5))
        self.assertEqual(bump((0, 3, 4), "none"), (0, 3, 4))

    def test_from_one(self):
        self.assertEqual(bump((1, 2, 3), "major"), (2, 0, 0))
        self.assertEqual(bump((1, 2, 3), "minor"), (1, 3, 0))
        self.assertEqual(bump((1, 2, 3), "patch"), (1, 2, 4))
        with self.assertRaises(ValueError):
            bump((1, 2, 3), "huge")


class Sections(unittest.TestCase):
    def test_entry(self):
        self.assertEqual(format_entry("One line.\n"), "- One line.")
        self.assertEqual(format_entry("- Already a bullet\nmore\n\nend"), "- Already a bullet\n  more\n\n  end")
        self.assertEqual(format_entry("- Item\n  continued\n    - nested"), "- Item\n  continued\n    - nested")

    def test_assemble_groups_in_kind_order(self):
        frags = [Fragment("b", "fix", "Fix b."), Fragment("a", "feature", "Add a."),
                 Fragment("a", "fix", "Fix a."), Fragment("c", "internal", "CI.")]
        self.assertEqual(assemble_section("0.1.0", "2026-12-06", frags, TITLES),
                         "## [0.1.0] — 2026-12-06\n\n### Features\n\n- Add a.\n\n"
                         "### Fixes\n\n- Fix a.\n- Fix b.\n\n### Internal\n\n- CI.\n")

    def test_insert_into_empty(self):
        self.assertEqual(insert_section("", "## [0.1.0] — d\n", HEADER), "# Changelog\n\nIntro.\n\n## [0.1.0] — d\n")

    def test_insert_before_previous(self):
        old = "# Changelog\n\nIntro.\n\n## [0.1.0] — d\n\n- x\n"
        new = insert_section(old, "## [0.2.0] — e\n\n- y\n", HEADER)
        self.assertEqual(new, "# Changelog\n\nIntro.\n\n## [0.2.0] — e\n\n- y\n\n## [0.1.0] — d\n\n- x\n")

    def test_insert_without_sections(self):
        self.assertEqual(insert_section("# Changelog\n", "## [1.0.0] — d\n", HEADER), "# Changelog\n\n## [1.0.0] — d\n")

    def test_extract(self):
        text = "# C\n\n## [0.2.0] — e\n\n### Fixes\n\n- y\n\n## [0.1.0] — d\n\n- x\n"
        self.assertEqual(extract_section(text, "0.2.0"), "## [0.2.0] — e\n\n### Fixes\n\n- y\n")
        self.assertEqual(extract_section(text, "0.1.0"), "## [0.1.0] — d\n\n- x\n")
        self.assertIsNone(extract_section(text, "0.3.0"))
        self.assertIsNone(extract_section(text, "0.1"))  # no prefix match: "[0.1]" is not "[0.1.0]"

    def test_round_trip(self):
        section = assemble_section("0.1.0", "2026-12-06", [Fragment("a", "feature", "Add a.")], TITLES)
        self.assertEqual(extract_section(insert_section("", section, HEADER), "0.1.0"), section)


if __name__ == "__main__":
    unittest.main()
