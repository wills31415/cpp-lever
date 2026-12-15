#!/usr/bin/env python3
"""Every library has its documentation and an example (charter §4.9).

    documentation.py [--root ROOT]

A library is a directory include/lever/notions/<library>/ with a CMakeLists.txt. It needs:

- docs/<library>/README.md, linked from docs/README.md;
- docs/<library>/README.fr.md, its French translation (a translation-of marker naming the English
  file: ci/engine/translations.py reports it when it lags);
- at least one example, examples/<library>/<task>.cpp, built and run as a test.

And the tour: the code block of README.md and README.fr.md after the marker <!-- examples/tour.cpp -->
is, word for word, the block of examples/tour.cpp between `// tour: begin` and `// tour: end` (the
example is built and run as a test: the README cannot show code that fails).

docs/README.md and docs/README.fr.md are the index. A library not documented yet is listed in
ci/project/documentation_pending.txt; the check fails on a library neither documented nor pending, on
a pending library that is complete (remove it from the list), and on a directory of docs/ or
examples/ that names no library.

And the index by domain (design/decisions.md S61): each library names its domain, lever_add_library(
<name> DOMAIN <identifier> …), one of ci/project/domains.yml. The block of docs/README.md and of
docs/README.fr.md between <!-- index: begin --> and <!-- index: end --> is written from these
declarations: one table per domain, each library with its stratum, the generic mark and the title of its
page (the first line of docs/<library>/README.md, `# `<library>` — <what it gives>`).

    documentation.py --write-index     writes the two blocks; without it, a block that differs fails

And the headers that a page cites exist: `notions/<library>/<file>.hpp` is a file of
include/lever/, `<lever/<library>>` a public header. A renamed library or notion cannot leave its
old path in a page.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

PENDING = Path("ci/project/documentation_pending.txt")
MARKER = re.compile(r"<!--\s*translation-of:\s*(\S+)\s+sha256:[0-9a-f]+\s*-->")


def libraries(root: Path) -> list[str]:
    base = root / "include" / "lever" / "notions"
    return sorted(p.parent.name for p in base.glob("*/CMakeLists.txt"))


def pending(root: Path) -> list[str]:
    path = root / PENDING
    if not path.is_file():
        return []
    lines = (line.split("#", 1)[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return [line for line in lines if line]


def translates(path: Path, source: str) -> bool:
    match = MARKER.search(path.read_text(encoding="utf-8")) if path.is_file() else None
    return bool(match) and match.group(1) == source


def missing(root: Path, library: str) -> list[str]:
    """What the library lacks, empty when complete."""
    lacks = []
    readme = f"docs/{library}/README.md"
    if not (root / readme).is_file():
        lacks.append(readme)
    index = root / "docs" / "README.md"
    if not index.is_file() or f"({library}/README.md)" not in index.read_text(encoding="utf-8"):
        lacks.append(f"a link to {library}/README.md in docs/README.md")
    french = root / "docs" / library / "README.fr.md"
    if not translates(french, readme):
        lacks.append(f"docs/{library}/README.fr.md (translation-of: {readme})")
    examples = root / "examples" / library
    if not (examples.is_dir() and any(examples.glob("*.cpp"))):
        lacks.append(f"an example, examples/{library}/<task>.cpp")
    return lacks


def check(root: Path) -> list[str]:
    errors = []
    known = libraries(root)
    waiting = pending(root)
    for name in ("docs/README.md", "docs/README.fr.md"):
        if not (root / name).is_file():
            errors.append(f"{name} is missing (the index of the documentation)")
    if (root / "docs/README.fr.md").is_file() and not translates(root / "docs/README.fr.md", "docs/README.md"):
        errors.append("docs/README.fr.md declares no translation-of: docs/README.md")
    for name in waiting:
        if name not in known:
            errors.append(f"{PENDING}: {name} is no library")
    for library in known:
        lacks = missing(root, library)
        if lacks and library not in waiting:
            errors.append(f"library {library} lacks: " + "; ".join(lacks))
        if not lacks and library in waiting:
            errors.append(f"library {library} is documented: remove it from {PENDING}")
    for top in ("docs", "examples"):
        base = root / top
        for child in sorted(p for p in base.iterdir() if p.is_dir()) if base.is_dir() else []:
            if child.name not in known:
                errors.append(f"{top}/{child.name}/ names no library (include/lever/notions/{child.name}/)")
    return errors


DOMAINS = Path("ci/project/domains.yml")
INDEX_BEGIN, INDEX_END = "<!-- index: begin -->", "<!-- index: end -->"
STRATA = ["none", "substrate"] + [f"M{i}" for i in range(6)] + [f"P{i}" for i in range(4)]
INDEX_WORDS = {False: ("Library", "Stratum", "What it gives", "substrate", "README.md", "generic", "Alias"),
               True: ("Bibliothèque", "Strate", "Ce qu'elle apporte", "substrat", "README.fr.md", "générique", "Alias")}
# `namespace <alias> = lever::<library>;`: the alias a text gives to the namespace of a library.
ALIAS_USE = re.compile(r"\bnamespace\s+([A-Za-z_]\w*)\s*=\s*(?:::)?lever::([a-z][a-z0-9_]*)\s*;")
ALIAS_TREES = ("docs", "examples", "tests", "include")


def domains(root: Path) -> list[tuple[str, str, str]]:
    """The declared domains, in order: (identifier, English title, French title)."""
    path = root / DOMAINS
    found = []
    for line in path.read_text(encoding="utf-8").splitlines() if path.is_file() else []:
        line = line.split("#", 1)[0].strip()
        if line:
            identifier, _, titles = line.partition(":")
            english, _, french = titles.partition("|")
            found.append((identifier.strip(), english.strip(), french.strip()))
    return found


def declared(root: Path, library: str) -> dict[str, str]:
    """The DOMAIN and the STRATUM of a library, its ALIAS when it declares one, and `generic` when it
    bears the mark, from its lever_add_library(…)."""
    path = root / "include" / "lever" / "notions" / library / "CMakeLists.txt"
    call = re.search(rf"lever_add_library\(\s*{re.escape(library)}\b([^)]*)\)", path.read_text(encoding="utf-8"))
    words = call.group(1).split() if call else []
    data = {key.lower(): words[i + 1] for i, key in enumerate(words[:-1]) if key in ("DOMAIN", "STRATUM", "ALIAS")}
    return data | ({"generic": "yes"} if "GENERIC" in words else {})


def title(root: Path, library: str, french: bool) -> str | None:
    """What the page of a library says it gives: its first heading, `# `<library>` — <what it gives>`."""
    path = root / "docs" / library / INDEX_WORDS[french][4]
    for line in path.read_text(encoding="utf-8").splitlines() if path.is_file() else []:
        match = re.fullmatch(rf"# `{re.escape(library)}` — (.+)", line.strip())
        if match:
            return match.group(1)
    return None


def index(root: Path, french: bool) -> tuple[list[str], list[str]]:
    """The index by domain, as lines, and what prevents writing it."""
    name, coordinates, gives, substrate, readme, generic, alias = INDEX_WORDS[french]
    known, errors, by_domain = dict.fromkeys(d[0] for d in domains(root)), [], {}
    for library in libraries(root):
        data = declared(root, library)
        if data.get("domain") not in known:
            errors.append(f"library {library}: DOMAIN {data.get('domain', '(none)')} is not a domain of {DOMAINS}")
            continue
        by_domain.setdefault(data["domain"], []).append((library, data))
    lines = []
    for identifier, english, french_title in domains(root):
        rows = sorted(by_domain.get(identifier, []), key=lambda r: (STRATA.index(r[1].get("stratum", "none")), r[0]))
        if not rows:
            continue
        lines += [f"### {french_title if french else english}", "", f"| {name} | {coordinates} | {alias} | {gives} |",
                  "|---|---|---|---|"]
        for library, data in rows:
            stratum = {"none": "—", "substrate": substrate}.get(data.get("stratum", "none"), data.get("stratum"))
            stratum += f", {generic}" if "generic" in data else ""
            what = title(root, library, french)
            documented = (root / "docs" / library / readme).is_file()
            if documented and what is None:
                errors.append(f"docs/{library}/{readme}: the first heading must be `# `{library}` — <what it gives>`")
            link = f"[`{library}`]({library}/{readme})" if documented else f"`{library}`"
            short = f"`{data['alias']}`" if "alias" in data else "—"
            lines.append(f"| {link} | {stratum} | {short} | {what or '—'} |")
        lines.append("")
    return lines[:-1] if lines else lines, errors


def index_errors(root: Path, write: bool = False) -> list[str]:
    """The index blocks of docs/README.md and docs/README.fr.md against the declarations (or writes them)."""
    errors = []
    for french, name in ((False, "docs/README.md"), (True, "docs/README.fr.md")):
        path = root / name
        if not path.is_file():
            continue                                   # reported by check()
        expected, problems = index(root, french)
        errors += [problem for problem in problems if problem not in errors]   # a declaration: reported once
        text = path.read_text(encoding="utf-8").splitlines()
        if INDEX_BEGIN not in text or INDEX_END not in text or text.index(INDEX_BEGIN) > text.index(INDEX_END):
            errors.append(f"{name}: the markers {INDEX_BEGIN} and {INDEX_END} around the index are missing")
            continue
        begin, end = text.index(INDEX_BEGIN), text.index(INDEX_END)
        if text[begin + 1:end] == expected:
            continue
        if write and not problems:
            path.write_text("\n".join(text[:begin + 1] + expected + text[end:]) + "\n", encoding="utf-8")
        else:
            errors.append(f"{name}: the index differs from the libraries' declarations "
                          f"(run ci/project/documentation.py --write-index)")
    return errors


TOUR = "examples/tour.cpp"
TOUR_MARKER = "<!-- examples/tour.cpp -->"


def alias_errors(root: Path) -> list[str]:
    """One alias per namespace of a library (design/decisions.md S73): the one it declares (ALIAS), or
    its own name when it declares none; the documentation, the examples and the tests use no other. An
    alias is neither the name of a library nor the alias of another."""
    data = {library: declared(root, library) for library in libraries(root)}
    errors, owners = [], {}
    for library, values in data.items():
        if (alias := values.get("alias")) is None:
            continue
        if alias in data:
            errors.append(f"library {library}: its alias `{alias}` is the name of a library")
        if alias in owners:
            errors.append(f"library {library}: its alias `{alias}` is also the alias of {owners[alias]}")
        owners.setdefault(alias, library)
    for tree in ALIAS_TREES:
        for path in sorted(p for p in (root / tree).rglob("*") if p.is_file() and p.suffix in (".md", ".cpp", ".hpp", "")):
            try:
                text = path.read_text(encoding="utf-8")
            except UnicodeDecodeError:
                continue
            for number, line in enumerate(text.splitlines(), 1):
                for used, library in ALIAS_USE.findall(line):
                    expected = data.get(library, {}).get("alias", library)
                    if library in data and used != expected:
                        errors.append(f"{path.relative_to(root).as_posix()}:{number}: `namespace {used} = lever::{library};` — "
                                      f"the alias of {library} is `{expected}`")
    return errors


CITED_NOTION = re.compile(r"\bnotions/[a-z][a-z0-9_]*/[A-Za-z0-9_/]+\.hpp\b")
CITED_HEADER = re.compile(r"<lever/([a-z][a-z0-9_]*)>")
CITING = ("docs", "README.md", "README.fr.md")


def cited_errors(root: Path) -> list[str]:
    """The headers that the pages cite exist: a notion (`notions/<library>/<file>.hpp`) under
    include/lever/, a public header (`<lever/<library>>`) in include/lever/."""
    errors = []
    pages = [page for name in CITING for page in ([root / name] if name.endswith(".md") else sorted((root / name).rglob("*.md")))]
    for page in pages:
        if not page.is_file():
            continue
        for number, line in enumerate(page.read_text(encoding="utf-8").splitlines(), 1):
            where = f"{page.relative_to(root).as_posix()}:{number}"
            for notion in dict.fromkeys(CITED_NOTION.findall(line)):
                if not (root / "include" / "lever" / notion).is_file():
                    errors.append(f"{where}: cites `{notion}`, which is no file of include/lever/")
            for header in dict.fromkeys(CITED_HEADER.findall(line)):
                if not (root / "include" / "lever" / header).is_file():
                    errors.append(f"{where}: cites `<lever/{header}>`, which is no public header")
    return errors


def tour_errors(root: Path) -> list[str]:
    """The README's code block against the marked block of the tour example."""
    example = root / TOUR
    if not example.is_file():
        return [f"{TOUR} is missing"]
    lines = example.read_text(encoding="utf-8").splitlines()
    try:
        begin = next(i for i, l in enumerate(lines) if l.strip() == "// tour: begin")
        end = next(i for i, l in enumerate(lines) if l.strip() == "// tour: end")
    except StopIteration:
        return [f"{TOUR}: the markers // tour: begin and // tour: end are missing"]
    body = lines[begin + 1:end]
    indent = min((len(l) - len(l.lstrip()) for l in body if l.strip()), default=0)
    expected = [l[indent:] for l in body]
    errors = []
    for readme in ("README.md", "README.fr.md"):
        text = (root / readme).read_text(encoding="utf-8").splitlines() if (root / readme).is_file() else []
        if TOUR_MARKER not in text:
            errors.append(f"{readme}: the marker {TOUR_MARKER} before the tour's code block is missing")
            continue
        i = text.index(TOUR_MARKER) + 1
        if i >= len(text) or not text[i].startswith("```"):
            errors.append(f"{readme}: a code block must follow {TOUR_MARKER}")
            continue
        j = next((k for k in range(i + 1, len(text)) if text[k].startswith("```")), len(text))
        if text[i + 1:j] != expected:
            errors.append(f"{readme}: the tour's code block differs from {TOUR} (copy the block between its markers)")
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--write-index", action="store_true", help="write the index by domain of docs/README*.md")
    args = parser.parse_args(argv)
    written = index_errors(args.root, write=True) if args.write_index else []
    errors = (check(args.root) + tour_errors(args.root) + alias_errors(args.root) + cited_errors(args.root)
              + (written if args.write_index else index_errors(args.root)))
    known, waiting = libraries(args.root), pending(args.root)
    for error in errors:
        print(f"::error title=Documentation::{error}")
    print(f"Libraries documented: {len(known) - len(waiting)} of {len(known)}"
          + (f"; pending: {', '.join(waiting)}" if waiting else ""))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
