#!/usr/bin/env python3
"""The files written from the version agree with it.

    version_files.py [--config ci/circuit.yml] [--write]

The circuit's configuration lists them, `version_templates: {<path>: <template>}`: each file is its
template with @VERSION@, @MAJOR@, @MINOR@ and @PATCH@ replaced by the version of the version file. The
release pull request writes them together with the version file (release.py); this check, in the plan
job, fails when one differs, so that a version edited by hand cannot leave a file behind. With
--write, the files are written instead.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from fragments import parse_version, render_version  # noqa: E402


def stale(root: Path, version_file: str, templates: tuple[tuple[str, str], ...]) -> dict[str, str]:
    """The files that differ from their template rendered with the version: path -> expected text."""
    version = parse_version((root / version_file).read_text(encoding="utf-8"))
    found = {}
    for path, template in templates:
        expected = render_version((root / template).read_text(encoding="utf-8"), version)
        target = root / path
        if not target.is_file() or target.read_text(encoding="utf-8") != expected:
            found[path] = expected
    return found


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--config", default="ci/circuit.yml")
    parser.add_argument("--write", action="store_true", help="write the files instead of checking them")
    args = parser.parse_args(argv)
    from common import load_config, root
    cfg, top = load_config(args.config), root()
    found = stale(top, cfg.version_file, cfg.version_templates)
    for path, expected in found.items():
        if args.write:
            (top / path).parent.mkdir(parents=True, exist_ok=True)
            (top / path).write_text(expected, encoding="utf-8")
            print(f"wrote {path}")
        else:
            print(f"::error title=Version files::{path} differs from its template at the version of "
                  f"{cfg.version_file} (run ci/engine/circuit/version_files.py --write)")
    if not found:
        print(f"Version files up to date: {len(cfg.version_templates)}.")
    return 1 if found and not args.write else 0


if __name__ == "__main__":
    sys.exit(main())
