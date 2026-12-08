"""Tests of the inventory rules, on synthetic inputs and on the real repository files."""

import copy
import sys
import tempfile
import unittest
from collections import Counter
from pathlib import Path

import yaml

ENGINE = Path(__file__).resolve().parents[1]
REPO = ENGINE.parents[1]
sys.path.insert(0, str(ENGINE))

import inventory as inv  # noqa: E402

BASE = {
    "project.yml": {
        "adapter": "demo",
        "platforms": [
            {"name": "p1", "os": "o1", "arch": "a1",
             "toolchains": [{"name": "t1", "versions": ["1", "2", "3"]},
                            {"name": "t2", "versions": ["7"]}]},
            {"name": "p2", "os": "o2", "arch": "a2",
             "toolchains": [{"name": "t2", "versions": ["image"]}]},
        ],
        "variants": [{"name": "r", "display": "R", "when": "always"}],
    },
    "ci/adapters/demo/adapter.yml": {"tables": {"toolchain": "tc.yml", "arch": "arch.yml"},
                                     "jobs": "jobs.yml"},
    "ci/adapters/demo/tc.yml": {
        "t1": {"display": "T1", "capabilities": ["x"], "slow": False,
               "containers": {"1": "img:1@sha256:aa"}},
        "t2": {"display": "T2", "capabilities": ["x", "y"], "slow": True},
    },
    "ci/adapters/demo/arch.yml": {"a1": {"wide": False}, "a2": {"wide": True}},
    "ci/adapters/demo/jobs.yml": {"plain": {"display": "Plain", "requires": [], "run": "ci/adapters/demo/plain.sh"},
                                  "needs-y": {"display": "Needs Y", "requires": ["y"], "run": "ci/adapters/demo/y.sh",
                                              "host": True, "selective": True}},
    "ci/adapters/demo/plain.sh": "",
    "ci/adapters/demo/y.sh": "",
    "ci/platform.yml": {
        "runners": [
            {"os": "o1", "arch": "a1", "label": "r1", "pool": "small", "containers": True},
            {"os": "o2", "arch": "a2", "label": "r2", "pool": "big", "containers": False},
        ],
        "pools": {"big": {"capacity": 3}, "small": {"capacity": 2, "parent": "big"}},
    },
}


def make_root(files: dict) -> Path:
    root = Path(tempfile.mkdtemp())
    for rel, data in files.items():
        (root / rel).parent.mkdir(parents=True, exist_ok=True)
        (root / rel).write_text(yaml.safe_dump(data, sort_keys=False), encoding="utf-8")
    return root


def compute(files: dict) -> inv.Inventory:
    return inv.compute(inv.load(make_root(files)))


def with_variants(*variants) -> dict:
    files = copy.deepcopy(BASE)
    files["project.yml"]["variants"] = list(variants)
    return files


def ids(result: inv.Inventory) -> list:
    return [j["id"] for j in result.configs]


class Rules(unittest.TestCase):
    def test_always(self):
        self.assertEqual(ids(compute(BASE)),
                         ["r-t1-1-p1", "r-t1-2-p1", "r-t1-3-p1", "r-t2-7-p1", "r-t2-image-p2"])

    def test_latest_and_oldest(self):
        files = with_variants({"name": "new", "display": "N", "when": "latest"},
                              {"name": "old", "display": "O", "when": "oldest"})
        self.assertEqual(ids(compute(files)),
                         ["old-t1-1-p1", "new-t1-3-p1", "new-t2-7-p1", "old-t2-7-p1",
                          "new-t2-image-p2", "old-t2-image-p2"])

    def test_single_version_is_oldest_and_latest(self):
        job = compute(BASE).configs[3]
        self.assertTrue(job["oldest"] and job["latest"])

    def test_unless_and_if(self):
        files = with_variants({"name": "n", "display": "N", "when": "latest", "unless": "arch.wide"},
                              {"name": "s", "display": "S", "when": "always", "if": "toolchain.slow"})
        self.assertEqual(ids(compute(files)),
                         ["n-t1-3-p1", "n-t2-7-p1", "s-t2-7-p1", "s-t2-image-p2"])

    def test_names_and_containers(self):
        jobs = compute(BASE).configs
        self.assertEqual(jobs[0]["name"], "R · T1 1 · p1")
        self.assertEqual(jobs[0]["container"], "img:1@sha256:aa")
        self.assertEqual(jobs[1]["container"], "")             # no image declared
        self.assertEqual(jobs[4]["name"], "R · T2 · p2")         # provider image version
        self.assertEqual(jobs[4]["runner"], "r2")

    def test_unique_placement(self):
        unique = compute(BASE).unique
        self.assertEqual(unique["plain"]["platform"], "p1")
        self.assertEqual((unique["plain"]["toolchain"], unique["plain"]["version"]), ("t1", "1"))
        self.assertEqual((unique["needs-y"]["toolchain"], unique["needs-y"]["version"]), ("t2", "7"))
        self.assertEqual(unique["needs-y"]["name"], "Needs Y")
        self.assertNotIn("variant", unique["needs-y"])
        # The script of each job; a job on the runner itself has no container.
        self.assertEqual(unique["plain"]["run"], "ci/adapters/demo/plain.sh")
        self.assertEqual((unique["plain"]["host"], unique["plain"]["selective"]), (False, False))
        self.assertEqual(unique["plain"]["container"], "img:1@sha256:aa")
        self.assertEqual((unique["needs-y"]["host"], unique["needs-y"]["selective"]), (True, True))
        self.assertEqual(unique["needs-y"]["container"], "")

    def test_total_and_demand(self):
        result = compute(BASE)
        self.assertEqual(result.total, 5 + 2 + 1)
        _, peak = inv.demand(result)
        self.assertEqual(peak, {"big": 7, "small": 6})
        self.assertIn("WARNING: pool 'big'", inv.show_text(result, False))


class Errors(unittest.TestCase):
    def assertError(self, files, *fragments):
        with self.assertRaises(inv.InventoryError) as ctx:
            compute(files)
        for fragment in fragments:
            self.assertIn(fragment, str(ctx.exception))

    def test_unknown_table(self):
        self.assertError(with_variants({"name": "v", "display": "V", "when": "always",
                                        "if": "nope.wide"}), "project.yml", "unknown table 'nope'")

    def test_unknown_property(self):
        self.assertError(with_variants({"name": "v", "display": "V", "when": "always",
                                        "if": "arch.tall"}), "arch.yml", "unknown property 'tall'")

    def test_unknown_when(self):
        self.assertError(with_variants({"name": "v", "display": "V", "when": "never"}),
                         "project.yml: variants.v", "unknown 'when: never'")

    def test_unknown_toolchain(self):
        files = copy.deepcopy(BASE)
        files["project.yml"]["platforms"][0]["toolchains"][0]["name"] = "t9"
        self.assertError(files, "project.yml: platforms.p1.toolchains.t9", "unknown toolchain")

    def test_unknown_arch(self):
        files = copy.deepcopy(BASE)
        files["ci/platform.yml"]["runners"].append(
            {"os": "o1", "arch": "a9", "label": "r9", "pool": "big"})
        files["project.yml"]["platforms"][0]["arch"] = "a9"
        self.assertError(files, "arch.yml", "no entry for 'a9'")

    def test_unknown_runner(self):
        files = copy.deepcopy(BASE)
        files["project.yml"]["platforms"][1]["os"] = "o9"
        self.assertError(files, "ci/platform.yml", "no runner for os 'o9'")

    def test_unknown_pool(self):
        files = copy.deepcopy(BASE)
        files["ci/platform.yml"]["runners"][0]["pool"] = "huge"
        self.assertError(files, "ci/platform.yml", "unknown pool 'huge'")

    def test_duplicate_version(self):
        files = copy.deepcopy(BASE)
        files["project.yml"]["platforms"][0]["toolchains"][0]["versions"] = ["1", "1"]
        self.assertError(files, "platforms.p1.toolchains.t1.versions", "duplicate '1'")

    def test_incapable_unique_job(self):
        files = copy.deepcopy(BASE)
        files["ci/adapters/demo/jobs.yml"]["needs-z"] = {"display": "Z", "requires": ["z"], "run": "ci/adapters/demo/y.sh"}
        self.assertError(files, "jobs.yml: needs-z", "no configuration has capabilities")

    def test_unique_job_without_its_script(self):
        files = copy.deepcopy(BASE)
        files["ci/adapters/demo/jobs.yml"]["plain"]["run"] = "ci/adapters/demo/missing.sh"
        self.assertError(files, "jobs.yml: plain", "missing.sh: file not found")
        del files["ci/adapters/demo/jobs.yml"]["plain"]["run"]
        self.assertError(files, "jobs.yml: plain", "run")


class Repository(unittest.TestCase):
    """The real Project file, adapter tables and platform facts."""

    def setUp(self):
        self.result = inv.compute(inv.load(REPO))

    def test_25_jobs(self):
        self.assertEqual(len(self.result.configs), 20)
        self.assertEqual(len(self.result.unique), 4)
        self.assertEqual(self.result.total, 25)
        per_platform = Counter(j["platform"] for j in self.result.configs)
        self.assertEqual(list(per_platform.values()), [8, 6, 3, 3])

    def test_matrix_timeouts(self):
        # Timeouts are content: every job gets one, by name or the default; the inventory is unchanged.
        name = self.result.configs[0]["name"]
        m = inv.matrix(self.result, {"default": 33, "jobs": {name: 12, "Architecture": 11}})
        timeouts = [j["timeout"] for j in m["config"]["include"]]
        self.assertEqual(timeouts, [12] + [33] * (len(timeouts) - 1))
        unique = {j["id"]: j for j in m["unique"]["include"]}
        self.assertEqual(unique["architecture"]["timeout"], 11)
        self.assertEqual({j["timeout"] for jid, j in unique.items() if jid != "architecture"}, {33})
        self.assertNotIn("timeout", self.result.configs[0])
        self.assertTrue(inv.check(self.result, REPO)[0])

    def test_load_timeouts_errors(self):
        path = Path(tempfile.mkdtemp()) / "t.json"
        for bad in ('{"jobs": {}}', '{"default": 0}', '{"default": 5, "jobs": {"a": "x"}}', "not json"):
            path.write_text(bad)
            with self.assertRaises(inv.InventoryError, msg=bad):
                inv.load_timeouts(path)

    def test_reference_is_up_to_date(self):
        ok, message = inv.check(self.result, REPO)
        self.assertTrue(ok, message)

    def test_check_detects_a_change(self):
        files = {rel: yaml.safe_load((REPO / rel).read_text(encoding="utf-8"))
                 for rel in ("project.yml", "ci/platform.yml")}
        root = make_root(files)
        for rel in ("ci/adapters", "ci/inventory.txt"):
            src, dst = REPO / rel, root / rel
            for path in ([src] if src.is_file() else src.rglob("*.yml")):
                target = dst if src.is_file() else dst / path.relative_to(src)
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(path.read_bytes())
        for jobs in root.glob("ci/adapters/*/jobs.yml"):   # the scripts of the unique jobs
            for job in yaml.safe_load(jobs.read_text(encoding="utf-8")).values():
                (root / job["run"]).parent.mkdir(parents=True, exist_ok=True)
                (root / job["run"]).write_bytes((REPO / job["run"]).read_bytes())
        self.assertTrue(inv.check(inv.compute(inv.load(root)), root)[0])
        files["project.yml"]["platforms"][0]["toolchains"][0]["versions"].append("99")
        (root / "project.yml").write_text(yaml.safe_dump(files["project.yml"]), encoding="utf-8")
        ok, diff = inv.check(inv.compute(inv.load(root)), root)
        self.assertFalse(ok)
        self.assertIn("\n+Release ·", diff)        # the new version's jobs are added
        self.assertIn("\n+Verification ·", diff)
        self.assertIn("\n-Verification ·", diff)   # the former latest version loses its variants


if __name__ == "__main__":
    unittest.main()
