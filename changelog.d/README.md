# Changelog fragments

One Markdown file per change, assembled into `CHANGELOG.md` at release.

- Name: `<slug>.<kind>.md`, where `<slug>` matches `[a-z0-9][a-z0-9-]*` (for example the branch
  name) and `<kind>` is the label of the pull request: `breaking`, `feature`, `fix` or `internal`.
- Content: one non-empty entry, written for the reader of the changelog; it becomes one list item
  under the heading of its kind.
- Required for every pull request except `internal` ones; checked by the CI.
- The release pull request consumes the fragments: it bumps `VERSION` from their kinds, prepends
  the section to `CHANGELOG.md` and deletes them.
