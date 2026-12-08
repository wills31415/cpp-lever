"""The writes that must start workflows are the circuit writer's (ci/engine/circuit/README.md).

A write made with the workflow token starts no workflow: a pull request it opens gets no run, a
merge it makes emits no push and closes no issue, the end of a run it dispatches starts no
`workflow_run` (design/ci-incidents.md: release PR #12, #60, #85). The rule "use gh_write" was
written and still broken; this test reads the scripts and the workflows instead (charter §6):

- in the scripts, a `gh` command that starts something (TRIGGERING, or a REST write to one of
  TRIGGERING_API) goes through `gh_write`, a push through `git_push`, and a `gh` call names its
  command (no `gh(*args)` outside the helpers);
- in the workflows, no `run:` line writes with `gh` or `git push` itself.

An exception is declared below with its reason, and an exception no longer used fails too.
"""

import ast
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

# gh commands whose effect must start workflows (pull request runs, push, closing keywords,
# workflow_run of the run they start).
TRIGGERING = {("pr", "create"), ("pr", "merge"), ("workflow", "run"), ("run", "rerun"), ("release", "create")}

# REST endpoints, written to with -X, whose effect must start workflows.
TRIGGERING_API = re.compile(r"/(dispatches|rerun|rerun-failed-jobs|update-branch|merge|releases|git/refs)$")

# The helpers that pass their arguments through.
HELPERS = {Path("ci/engine/circuit/common.py"), Path("ci/engine/matrix_report.py")}

# (path, command) -> why the workflow token is right there, for now.
EXCEPTIONS = {
    (Path("ci/engine/circuit/automerge.py"), "pr merge"):
        "Circuit enables auto-merge from a pull_request job, which never holds the app's key",
    (Path("ci/engine/circuit/reconcile.py"), "pr merge"):
        "re-enables auto-merge like Circuit does, under the same rule",
    (Path("ci/engine/circuit/incidents.py"), "workflow run"):
        "dispatches the reconciliation, whose end nothing listens to",
    (Path(".github/workflows/circuit.yml"), "workflow run"):
        "a pull_request job, without the app's key, dispatches the reconciliation, whose end "
        "nothing listens to",
}

WORKFLOW_WRITE = re.compile(r"\bgh\s+(pr\s+create|pr\s+merge|workflow\s+run|run\s+rerun|release\s+create)\b"
                            r"|\bgit\s+push\b")


def constant(node) -> str | None:
    return node.value if isinstance(node, ast.Constant) and isinstance(node.value, str) else None


def name_of(call: ast.Call) -> str | None:
    f = call.func
    return f.id if isinstance(f, ast.Name) else f.attr if isinstance(f, ast.Attribute) else None


def script_findings(path: Path, tree: ast.AST) -> list[tuple[Path, str, int, str]]:
    """(path, command, line, what) for each write that is not the writer's."""
    out = []
    for call in (n for n in ast.walk(tree) if isinstance(n, ast.Call)):
        name, args = name_of(call), call.args
        if name in ("run",) and args and isinstance(args[0], ast.List):   # subprocess.run([...])
            name, args = constant(args[0].elts[0]) if args[0].elts else None, args[0].elts[1:]
        words = [constant(a) for a in args]
        if name in ("gh", "gh_json"):
            if not words or words[0] is None:
                if path not in HELPERS:
                    out.append((path, "?", call.lineno, f"{name}(...) without a written command"))
                continue
            command = " ".join(w or "?" for w in words[:2])
            if tuple(words[:2]) in TRIGGERING:
                out.append((path, command, call.lineno, f"{name}({command!r}, ...) is not the writer's"))
            elif words[0] == "api" and any(w in ("-X", "--method") for w in words):
                target = next((w for w in words[1:] if w and "/" in w), None)
                if target is None:
                    target = next((ast.unparse(a) for a in args[1:] if isinstance(a, ast.JoinedStr)), "")
                if TRIGGERING_API.search(target.rstrip("'\"")):
                    out.append((path, "api write", call.lineno, f"{name}('api', ..., {target}) is not the writer's"))
        elif name == "git" and "push" in words and path not in HELPERS:
            out.append((path, "git push", call.lineno, "git push outside git_push"))
    return out


def workflow_findings(path: Path, text: str) -> list[tuple[Path, str, int, str]]:
    out = []
    for i, line in enumerate(text.splitlines(), 1):
        if line.lstrip().startswith("#"):
            continue
        if m := WORKFLOW_WRITE.search(line):
            command = re.sub(r"\s+", " ", m.group(1) or "git push")
            out.append((path, command, i, f"`{m.group(0)}` in a workflow"))
    return out


def findings() -> list[tuple[Path, str, int, str]]:
    out = []
    for p in sorted((ROOT / "ci").rglob("*.py")):
        if "tests" not in p.parts:
            out += script_findings(p.relative_to(ROOT), ast.parse(p.read_text()))
    for p in sorted((ROOT / ".github/workflows").glob("*.yml")):
        out += workflow_findings(p.relative_to(ROOT), p.read_text())
    return out


class WriterGuard(unittest.TestCase):
    def test_every_triggering_write_is_the_writers(self):
        bad = [f"{p}:{line}: {what}" for p, command, line, what in findings() if (p, command) not in EXCEPTIONS]
        self.assertEqual(bad, [], "use gh_write / git_push, or declare an exception with its reason")

    def test_every_exception_is_used(self):
        used = {(p, command) for p, command, _, _ in findings()}
        self.assertEqual(sorted(str(k) for k in EXCEPTIONS if k not in used), [])


class Detection(unittest.TestCase):
    """The guard itself, on the mistakes it exists for."""

    def scan(self, source: str) -> list[str]:
        return [what for _, _, _, what in script_findings(Path("x.py"), ast.parse(source))]

    def test_dispatch_with_the_workflow_token(self):   # background.py before #86
        self.assertEqual(len(self.scan('gh("workflow", "run", "ci.yml", "--ref", "main")')), 1)

    def test_writer_dispatch(self):
        self.assertEqual(self.scan('gh_write("workflow", "run", "ci.yml")'), [])

    def test_auto_merge_and_rerun(self):
        self.assertEqual(len(self.scan('gh("pr", "merge", "3", "--auto")\ngh("run", "rerun", "1")')), 2)

    def test_reads_and_comments(self):
        self.assertEqual(self.scan('gh("pr", "view", "3")\ngh("issue", "comment", "3")\ngh("run", "cancel", "1")'), [])

    def test_rest_writes(self):
        found = self.scan('gh("api", "-X", "PUT", f"repos/{r}/pulls/{n}/update-branch")\n'
                          'gh("api", "-X", "POST", "repos/o/r/actions/workflows/ci.yml/dispatches")\n'
                          'gh("api", "-X", "DELETE", f"repos/{r}/git/refs/heads/{b}")\n'
                          'gh("api", f"repos/{r}/pulls/{n}/merge")')
        self.assertEqual(len(found), 2)   # a branch deletion and a read start nothing

    def test_subprocess_and_push(self):
        found = self.scan('subprocess.run(["gh", "pr", "create", "--fill"])\ngit("push", "origin", "b")')
        self.assertEqual(len(found), 2)

    def test_unknown_command(self):
        self.assertEqual(len(self.scan('gh(*args)')), 1)

    def test_workflow_line(self):
        text = "steps:\n  # gh workflow run x.yml in a comment\n  - run: gh workflow run x.yml --ref main\n"
        self.assertEqual([line for _, _, line, _ in workflow_findings(Path("w.yml"), text)], [3])


if __name__ == "__main__":
    unittest.main()
