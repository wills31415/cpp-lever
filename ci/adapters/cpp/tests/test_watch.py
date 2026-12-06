"""The C++ adapter of the platform watch, without network (sources replaced by fixed answers)."""

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ADAPTER = Path(__file__).resolve().parents[1]
REPO = ADAPTER.parents[2]
sys.path.insert(0, str(ADAPTER))
import watch  # noqa: E402

DIGEST = "sha256:" + "ab" * 32
TABLE = (REPO / watch.TABLE).read_text(encoding="utf-8")


class Sources(unittest.TestCase):
    def test_gcc_releases(self):
        refs = ["refs/tags/releases/gcc-9.5.0", "refs/tags/releases/gcc-16.2.0", "refs/tags/releases/gcc-16.10.0",
                "refs/tags/releases/gcc-4.8", "refs/tags/releases/gcc-16.1.0-rc1"]
        releases = watch.gcc_releases(refs)
        self.assertEqual(releases, ["9.5.0", "16.2.0", "16.10.0"])
        self.assertEqual(watch.gcc_full("16", releases), "16.10.0")
        self.assertIsNone(watch.gcc_full("17", releases))

    def test_gcc_index_digest_needs_every_architecture(self):
        tag = {"digest": DIGEST, "images": [{"architecture": "amd64"}, {"architecture": "arm64"}]}
        self.assertEqual(watch.gcc_index_digest(tag), DIGEST)
        tag["images"].pop()
        self.assertIsNone(watch.gcc_index_digest(tag))
        self.assertIsNone(watch.gcc_index_digest(None))

    def test_llvm_major(self):
        self.assertEqual(watch.llvm_major("llvmorg-23.1.7"), "23")
        self.assertIsNone(watch.llvm_major("llvmorg-24-init"))

    def test_unknown_toolchain_has_no_latest(self):
        self.assertIsNone(watch.latest("msvc"))


class Table(unittest.TestCase):
    def test_containers(self):
        self.assertEqual(sorted(watch.containers(TABLE, "clang")), ["18", "23"])

    def test_new_latest_replaces_the_old_one(self):
        image = f"gcc:17.1.0@{DIGEST}"
        text, changes = watch.set_container(TABLE, "gcc", "17", image, "", {"14", "17"})
        self.assertEqual(watch.containers(text, "gcc"), {"14": watch.containers(TABLE, "gcc")["14"], "17": image})
        self.assertEqual(watch.containers(text, "clang"), watch.containers(TABLE, "clang"))
        old_line = next(line for line in TABLE.splitlines() if line.strip().startswith('"16"'))
        self.assertEqual(text, TABLE.replace(old_line, f'    "17": {image}'))
        self.assertEqual(len(changes), 2)

    def test_pin(self):
        root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, root)
        (root / watch.TABLE).parent.mkdir(parents=True)
        (root / watch.TABLE).write_text(TABLE, encoding="utf-8")
        with mock.patch.object(watch, "_gcc_releases", return_value=("16.2.0", "17.1.0")), \
             mock.patch.object(watch, "_gcc_image", side_effect=lambda full: f"gcc:{full}@{DIGEST}"):
            watch.pin("gcc", "17", root, ["14", "17"], today="2027-05-01")
        watch.pin("clang", "24", root, ["18", "24"])
        text = (root / watch.TABLE).read_text(encoding="utf-8")
        self.assertIn(f'    "17": gcc:17.1.0@{DIGEST}  # fetched 2027-05-01\n', text)
        self.assertEqual(sorted(watch.containers(text, "gcc")), ["14", "17"])
        clang = watch.containers(text, "clang")
        self.assertEqual(sorted(clang), ["18", "24"])
        self.assertEqual(clang["24"], clang["18"])


if __name__ == "__main__":
    unittest.main()
