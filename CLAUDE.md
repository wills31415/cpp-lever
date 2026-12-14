# C++ LEVER

**Library for Exact, Verified and Elegant Reasoning**: a universal C++23 library for mathematics
and physics (horizon: all of mathematics and all of physics, physics last). This repository is a
refoundation of `wills31415/cpp-libraries` (frozen at its last tag): the architecture is designed
from scratch, proven algorithms are transplanted one by one, each reviewed.

The design charter is `design/charter.md` (English, the reference and source). Every design
decision follows it. `design/charter.fr.md` is its French translation.

## Language and names

- **English everywhere in the repository**: code, comments, messages, documentation, commit
  messages, PR titles and bodies. French is only the first translation of the documentation.
  Conversation with the user: French.
- Names: namespace `lever`; includes `<lever/<library>>`, one public header per library, without
  extension (its notions, `include/lever/notions/<library>/`, are never included by a user); CMake package
  `find_package(lever)`, targets `lever::<library>` and `lever::lever`; macros `LEVER_…`. In prose,
  always **LEVER** (an acronym), **C++ LEVER** in titles, never "Lever".

## Rules

- **Public repository: nothing personal.** No absolute home paths, no personal details, never name
  a school, a training programme or teachers; cite only published works. Never share the user's
  email anywhere.
- **Publish or tag only on the user's explicit request.**
- Never use `--no-verify`. Delete merged branches with `git branch -d`, never `-D`.
- Operating systems, compiler versions and platforms are the user's decision alone.
- Design discussions: one question at a time, with many examples, a recommendation each time.
- No caution about breaking changes before v1: choose the best design.
- Follow mathematical definitions.
- **Automate rather than write rules** (charter §6): any recurring step becomes a script, hook or
  workflow; a written rule is a last resort and signals an automation to do.
- **Fluidity** (charter §6): each check runs once, where it is cheapest; prepare the next step
  while CI runs.
- Every defect of the CI or of the circuit themselves (not a failure of the code) becomes a
  `ci-anomaly` issue as soon as it is noticed: the detector opens most of them, the others are opened
  by hand from the issue template; Cause and Action are written in the issue before it is closed; a
  release waits while one is open, and archives the closed ones in `design/ci-incidents.md`.

## Documentation and examples (charter §4.9)

- `docs/<library>/README.md` (English) and `README.fr.md` (its translation, stamped with
  `ci/engine/translations.py stamp`), linked from `docs/README.md`; at least one example,
  `examples/<library>/<task>.cpp`, built and run as a test (it returns nonzero when a result differs).
  `ci/project/documentation.py` checks it; undocumented libraries wait in
  `ci/project/documentation_pending.txt`.
- A pull request that changes what a library offers updates its documentation and examples.

## Circuit (charter §7.2)

- One PR open towards `main` at a time; branch per step; PR labelled `breaking`, `feature`, `fix` or
  `internal`; merge commit, merged automatically when `Summary` is green; branch must be up to date.
- Changelog as fragments in `changelog.d/` (one file per change), assembled at release.

## CI layout (charter §7, with a strict boundary for later extraction)

- `project.yml`: the Project file, the only configuration (platforms, compilers and versions,
  variants). Written by the user.
- `ci/engine/`: generic engine. **Never mentions LEVER, C++ or any compiler.** Reads configuration.
- `ci/adapters/cpp/`: C++ adapter (test selection by include graph, variants, compiler capabilities).
- `ci/project/`: checks specific to LEVER.
- `ci/platform.yml`: provider facts (dated, sourced, read-only).
- The job inventory is a deterministic function of the Project file and declared tables (charter
  §7.8); a reference inventory is versioned and tested.

## Local tools

- Compiler: `/usr/bin/clang++` (another toolchain may come first in `PATH`).
- Docker runs with 2 CPUs and 2 GB: build in containers with `-j2`.
