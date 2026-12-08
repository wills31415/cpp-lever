"""Tests of the platform watch, with fake adapters and a fake forge (no network, no git)."""

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

import yaml

ENGINE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ENGINE))

import inventory  # noqa: E402
import watch  # noqa: E402

PROJECT = """\
# The promise. Comments and layout must survive an update.
adapter: demo
platforms:
  - name: p1
    os: o1
    arch: a1
    toolchains:
      - {name: t1, versions: ["1", "2", "3"]}   # oldest first, latest last
      - {name: t2, versions: ['7']}
  - name: p2
    os: o2
    arch: a2
    toolchains:
      - name: t1
        versions:
          - "2"
          - "3"       # block style
      - {name: t3, versions: [image]}
  - name: p3
    os: o1
    arch: a1
    toolchains:
      - {name: t1, versions: ["1", "2"]}         # kept behind on purpose
      - name: t2
        versions:
          - 7
variants:
  - {name: r, display: R, when: always}
"""

FILES = {
    "ci/adapters/demo/adapter.yml": "tables: {toolchain: tc.yml}\njobs: jobs.yml\nwatch: fake_watch.py\n",
    "ci/adapters/demo/tc.yml": "t1: {display: T1}\nt2: {display: T2}\nt3: {display: T3}\n",
    "ci/adapters/demo/jobs.yml": "plain: {display: Plain, requires: [], run: ci/adapters/demo/plain.sh}\n",
    "ci/adapters/demo/plain.sh": "",
    "ci/adapters/demo/fake_watch.py": (
        "def latest(toolchain):\n    return {'t1': '4'}.get(toolchain)\n\n"
        "def pin(toolchain, version, root, promised):\n    return []\n"),
    "ci/platform.yml": yaml.safe_dump({
        "runners": [{"os": "o1", "arch": "a1", "label": "r1", "pool": "all", "containers": False},
                    {"os": "o2", "arch": "a2", "label": "r2", "pool": "all", "containers": False}],
        "pools": {"all": {"capacity": 9}}}),
    "ci/circuit.yml": "",
}


def make_root() -> Path:
    root = Path(tempfile.mkdtemp())
    for rel, text in {"project.yml": PROJECT, **FILES}.items():
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        (root / rel).write_text(text, encoding="utf-8")
    (root / inventory.REFERENCE).write_text(
        inventory.reference_text(inventory.compute(inventory.load(root))), encoding="utf-8")
    return root


class FakeAdapter:
    def __init__(self, latest: dict):
        self.versions, self.asked, self.pinned = latest, [], []

    def latest(self, toolchain):
        self.asked.append(toolchain)
        value = self.versions.get(toolchain)
        if isinstance(value, Exception):
            raise value
        return value

    def pin(self, toolchain, version, root, promised):
        self.pinned.append((toolchain, version, list(promised)))
        return [f"pinned {toolchain} {version}"]


def quiet(_msg):
    pass


class Plan(unittest.TestCase):
    def setUp(self):
        self.root = make_root()
        self.addCleanup(shutil.rmtree, self.root)

    def test_nothing_to_update(self):
        adapter = FakeAdapter({"t1": "3", "t2": "7"})
        self.assertEqual(watch.plan(self.root, adapter, quiet), ([], 0))

    def test_newer_version_is_proposed(self):
        updates, failed = watch.plan(self.root, FakeAdapter({"t1": "4", "t2": "6"}), quiet)
        self.assertEqual(updates, [watch.Update("t1", "T1", "3", "4")])
        self.assertEqual(failed, 0)

    def test_image_toolchains_are_ignored(self):
        adapter = FakeAdapter({"t3": "99"})
        watch.plan(self.root, adapter, quiet)
        self.assertNotIn("t3", adapter.asked)
        self.assertEqual(adapter.asked, ["t1", "t2"])

    def test_failing_source_is_counted(self):
        updates, failed = watch.plan(self.root, FakeAdapter({"t1": RuntimeError("down"), "t2": "8"}), quiet)
        self.assertEqual([u.toolchain for u in updates], ["t2"])
        self.assertEqual(failed, 1)

    def test_adapter_declared_in_adapter_yml(self):
        adapter = watch.load_adapter(self.root)
        self.assertEqual(adapter.latest("t1"), "4")


class Edit(unittest.TestCase):
    def test_minimal_text_edit(self):
        text, platforms = watch.edit_project(PROJECT, "t1", "3", "4")
        self.assertEqual(platforms, ["p1", "p2"])
        expected = PROJECT.replace('versions: ["1", "2", "3"]', 'versions: ["1", "2", "4"]') \
                          .replace('"3"       # block style', '"4"       # block style')
        self.assertEqual(text, expected)

    def test_single_version_keeps_the_oldest(self):
        text, platforms = watch.edit_project(PROJECT, "t2", "7", "8")
        self.assertEqual(platforms, ["p1", "p3"])
        expected = PROJECT.replace("versions: ['7']}", "versions: ['7', '8']}") \
                          .replace("          - 7\n", "          - 7\n          - 8\n")
        self.assertEqual(text, expected)

    def test_apply_moves_only_the_latest(self):
        root = make_root()
        self.addCleanup(shutil.rmtree, root)
        adapter = FakeAdapter({})
        changes = watch.apply_update(root, adapter, watch.Update("t1", "T1", "3", "4"))
        project = yaml.safe_load((root / "project.yml").read_text())
        t1 = [t["versions"] for p in project["platforms"] for t in p["toolchains"] if t["name"] == "t1"]
        self.assertEqual(t1, [["1", "2", "4"], ["2", "4"], ["1", "2"]])
        self.assertEqual(adapter.pinned, [("t1", "4", ["1", "2", "4"])])
        self.assertIn("pinned t1 4", changes)
        reference = (root / inventory.REFERENCE).read_text()
        self.assertEqual(reference, inventory.reference_text(inventory.compute(inventory.load(root))))
        self.assertIn("R · T1 4 · p1", reference)
        self.assertNotIn("R · T1 3 ·", reference)


class FakeForge:
    def __init__(self, source: Path, prs: dict, open_watch=()):
        self.source, self.branch_prs, self.open_watch = source, prs, list(open_watch)
        self.proposed, self.closed = [], []

    def prs(self, branch):
        return self.branch_prs.get(branch, [])

    def open_watch_prs(self):
        return self.open_watch

    def snapshot(self, dest):
        watch.copy_tree(self.source, dest)

    def propose(self, branch, title, body, message, writes):
        self.proposed.append((branch, title, body, writes))
        return f"https://example.invalid/pull/{len(self.proposed)}"

    def close(self, number, comment):
        self.closed.append(number)


CFG = SimpleNamespace(watch_branch="watch/", watch_label="watch", watch_kind="feature", fragments="changelog.d")
UPDATE = watch.Update("t1", "T1", "3", "4")


class Propose(unittest.TestCase):
    def setUp(self):
        self.root = make_root()
        self.addCleanup(shutil.rmtree, self.root)

    def test_already_open_does_nothing(self):
        forge = FakeForge(self.root, {"watch/t1-4": [{"number": 5, "state": "OPEN", "headRefName": "watch/t1-4"}]})
        self.assertEqual(watch.propose_all(CFG, forge, FakeAdapter({}), [UPDATE], quiet), 0)
        self.assertEqual(forge.proposed, [])

    def test_declined_is_not_proposed_again(self):
        forge = FakeForge(self.root, {"watch/t1-4": [{"number": 5, "state": "CLOSED", "headRefName": "watch/t1-4"}]})
        watch.propose_all(CFG, forge, FakeAdapter({}), [UPDATE], quiet)
        self.assertEqual(forge.proposed, [])

    def test_proposal_and_supersession(self):
        older = [{"number": 3, "headRefName": "watch/t1-3x"}, {"number": 4, "headRefName": "watch/t1-35"},
                 {"number": 6, "headRefName": "watch/t2-8"}]
        forge = FakeForge(self.root, {}, older)
        self.assertEqual(watch.propose_all(CFG, forge, FakeAdapter({}), [UPDATE], quiet), 0)
        (branch, title, body, writes), = forge.proposed
        self.assertEqual(branch, "watch/t1-4")
        self.assertEqual(title, "Promise T1 4")
        self.assertIn("user's decision", body)
        self.assertEqual(sorted(writes), ["changelog.d/watch-t1-4.feature.md", "ci/inventory.txt", "project.yml"])
        self.assertIn('versions: ["1", "2", "4"]', writes["project.yml"])
        self.assertEqual(forge.closed, [4])          # same toolchain, older version only
        self.assertIn('versions: ["1", "2", "3"]', (self.root / "project.yml").read_text())  # source untouched


if __name__ == "__main__":
    unittest.main()
