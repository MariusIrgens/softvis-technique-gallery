# Working on this project

Start here when asked to read the project documentation.

- Before editing, read the Qt conventions, project constraints, and QDoc
  rules. Keep application logic in `src/model/` and presentation in
  `src/view/`. [Project Architecture](doc/architecture.md)
- Identify how the starter window connects the sample model and canvas,
  and where to put source, tests, and local configuration.
  [Folder Structure](doc/folder-structure.md)
- Use the terminal instructions to compile and verify changes. The build
  guide also explains how the Build tab uses `starter.pro`. If a tool is
  missing, run `visual-first build-tools status --json` to see which tool
  needs attention. Use the executable path from
  **Settings → Build Tools… → Copy Status Command** when needed. Follow the
  guide to save a validated path or help the user install the missing tool.
  [Build and Package](doc/build.md) · [Tests](doc/tests.md)
- Check how Visual First records and enforces architecture constraints, and
  which source relationships its dependency audit covers.
  [Constraints](doc/constraints.md) · [Accounted Dependencies](doc/accounted-dependencies.md)
- Use the Qt guide to identify the project's kit and the modules it can use.
  [Qt Setup and Modules](doc/libraries.md)
- When the user asks what a menu, button, or view does, use the workbench
  guide. It explains the app that opens this project and which controls
  affect saved files, scans, or the display. [Visual First Workbench](doc/visual-first.md)

## Qt dependencies

Prefer Qt modules that meet the project's needs on Linux and macOS. Use the
Qt installation selected for this project. If a needed module is missing,
identify the package or installer component and
get the user's approval before downloading or installing it.
Discuss alternatives with the user before choosing a platform-specific API
or another library. [Qt Setup and Modules](doc/libraries.md)

## Architecture queries

After saving C++ or QDoc edits, run `visual-first snapshot scan-changes --json`
while the project is open in Visual First. It refreshes the app and returns
the constraint report for the new snapshot. Read the report even when the
command exits nonzero, then query the findings for their source locations.

When the user asks about dependencies or architecture metrics, start
with `visual-first snapshot status --json` to check the live Visual First scan.
If the user refers to a selected tile, use `visual-first snapshot selection` and
`visual-first snapshot deps --selection` or `visual-first snapshot metrics --selection`.
Use `snapshot find` to disambiguate names.

- Use `snapshot deps` for relationships and their source sites. Add
  `--direction incoming --transitive --max-hops 2` to trace dependents
  up to two hops away.
- Use `snapshot metrics` for LOC, dependency counts, instability, reach
  and depth in both directions, and Git history metrics.
- Use `snapshot external` to discover libraries and executables. Query a
  target with `--library` or `--executable` and add `--transitive` to find
  indirect users.
- Use `snapshot changes` for symbols and dependency links changed since
  the indexed commit. Check whether the comparison is available or partial.
- Use `snapshot constraints --json` for the viewer's constraint results.
  Use `snapshot unaccounted`, `snapshot ownership`, and `snapshot missing-qdoc`
  for finding locations.

Run the commands from this project folder. If `visual-first` is unavailable on
your PATH, use the command under **Help → Snapshot Queries** in Visual First.
Check the scan source, revision, timestamp, scope and Treemap filters
when discussing results. Refresh the working snapshot if the answer depends
on newer edits. Inspect the reported source locations before proposing an
edit. Use `--json` for structured results and `--limit` and `--offset` to
page through them.

See [Snapshot Queries](doc/snapshot-queries.md) for commands and examples.
