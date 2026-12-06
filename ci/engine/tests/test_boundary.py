"""The engine stays generic: no file under ci/engine/ names the project, its language, a
toolchain, a platform property or an operating system (so it can be extracted as is)."""

import re
import subprocess
import unittest
from pathlib import Path

ENGINE = Path(__file__).resolve().parents[1]

# Written reversed so that this file does not match itself.
FORBIDDEN = [w[::-1] for w in (
    "revel", "++c", "ppc", "xxc", "ccg", "gnalc", "mvvl", "cvsm", "wgnim", "elppa", "edocx",
    "rezitinas", "srezitinas", "nasa", "nasbu", "nast", "nasm", "nasl", "amf",
    "xunil", "socam", "xso", "swodniw", "utnubu", "naibed", "nwrad", "dsbeerf", "soi", "diordna",
)]
PATTERN = re.compile(
    r"(?<![a-z0-9])(" + "|".join(re.escape(w) for w in FORBIDDEN) + r")(?![a-z0-9])",
    re.IGNORECASE)


class Boundary(unittest.TestCase):
    def test_no_forbidden_word(self):
        found = []
        # The files git would extract (tracked or new, not ignored): no editor swap file, no cache.
        listed = subprocess.run(["git", "ls-files", "--cached", "--others", "--exclude-standard", "."],
                                cwd=ENGINE, check=True, capture_output=True, text=True).stdout.split("\n")
        for path in sorted(ENGINE / name for name in listed if name):
            if not path.is_file():
                continue
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                for match in PATTERN.finditer(line):
                    found.append(f"{path.relative_to(ENGINE)}:{number}: {match.group(0)}")
        self.assertEqual(found, [], "forbidden words in the generic engine:\n" + "\n".join(found))

    def test_pattern_matches(self):
        sample = "x " + "Li" + "nux y"
        self.assertTrue(PATTERN.search(sample))


if __name__ == "__main__":
    unittest.main()
