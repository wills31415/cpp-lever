"""Pure functions of the circuit: fragment names, version bumps, changelog sections.

No I/O here: everything is unit-tested in tests/test_fragments.py.
"""

import re
import textwrap
from dataclasses import dataclass

LEVELS = ("none", "patch", "minor", "major")  # increasing order
SLUG = r"[a-z0-9][a-z0-9-]*"


@dataclass(frozen=True)
class Fragment:
    slug: str
    kind: str
    text: str


def parse_fragment_name(filename: str, kinds) -> tuple[str, str] | None:
    """`<slug>.<kind>.md` -> (slug, kind), or None if the name is not a valid fragment name."""
    m = re.fullmatch(rf"({SLUG})\.([a-z0-9-]+)\.md", filename)
    if not m or m[2] not in kinds:
        return None
    return m[1], m[2]


def parse_version(text: str) -> tuple[int, int, int]:
    m = re.fullmatch(r"(\d+)\.(\d+)\.(\d+)", text.strip())
    if not m:
        raise ValueError(f"not a version X.Y.Z: {text.strip()!r}")
    return int(m[1]), int(m[2]), int(m[3])


def format_version(version: tuple[int, int, int]) -> str:
    return ".".join(map(str, version))


def render_version(template: str, version: tuple[int, int, int]) -> str:
    """A file written from the version: @VERSION@, @MAJOR@, @MINOR@ and @PATCH@ replaced in its template."""
    major, minor, patch = version
    for key, value in (("@VERSION@", format_version(version)), ("@MAJOR@", major), ("@MINOR@", minor), ("@PATCH@", patch)):
        template = template.replace(key, str(value))
    return template


def release_level(levels) -> str:
    """Highest level among `levels` ("none" when empty)."""
    return max(levels, key=LEVELS.index, default="none")


def bump(version: tuple[int, int, int], level: str) -> tuple[int, int, int]:
    """Next semantic version. Before 1.0.0, a major change bumps the minor number."""
    major, minor, patch = version
    if level == "major" and major == 0:
        level = "minor"
    if level == "major":
        return major + 1, 0, 0
    if level == "minor":
        return major, minor + 1, 0
    if level == "patch":
        return major, minor, patch + 1
    if level == "none":
        return version
    raise ValueError(f"unknown level: {level!r}")


def format_entry(text: str) -> str:
    """A fragment as one Markdown list item (continuation lines indented)."""
    lines = text.strip().splitlines()
    first = re.sub(r"^[-*]\s+", "", lines[0])
    rest = [("  " + line) if line.strip() else "" for line in textwrap.dedent("\n".join(lines[1:])).splitlines()]
    return "\n".join([f"- {first}", *rest])


def assemble_section(version: str, date: str, fragments, kinds) -> str:
    """Changelog section for `version`; `kinds` is [(name, title)] in changelog order."""
    parts = [f"## [{version}] — {date}"]
    for name, title in kinds:
        entries = [format_entry(f.text) for f in sorted(fragments, key=lambda f: f.slug) if f.kind == name]
        if entries:
            parts.append(f"### {title}\n\n" + "\n".join(entries))
    return "\n\n".join(parts) + "\n"


def insert_section(changelog: str, section: str, header: str) -> str:
    """Insert `section` before the first existing section (or create the file from `header`)."""
    if not changelog.strip():
        return f"{header.rstrip()}\n\n{section}"
    lines = changelog.splitlines(keepends=True)
    for i, line in enumerate(lines):
        if line.startswith("## "):
            return "".join(lines[:i]) + section + "\n" + "".join(lines[i:])
    return changelog.rstrip() + "\n\n" + section


def extract_section(changelog: str, version: str) -> str | None:
    """The section of `version` (heading included), or None."""
    out = None
    for line in changelog.splitlines():
        if line.startswith("## "):
            if out is not None:
                break
            if line.startswith(f"## [{version}]"):
                out = []
        if out is not None:
            out.append(line)
    return "\n".join(out).strip() + "\n" if out else None
