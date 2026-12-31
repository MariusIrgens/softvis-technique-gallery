# Snapshot Queries

With the project open in Visual First, use its executable from a terminal
to scan saved working files and inspect the same architecture displayed in
the app. Use **Scan Baseline** in the app to inspect the committed version.

## Run a query

Open **Help → Snapshot Queries** in Visual First and copy the command for
the open project. The command uses the installed viewer executable. On
Linux this can be the AppImage or the development executable at
`build/app/visual-first` in the Visual First checkout. On macOS use the
executable inside the bundle, such as
`/Applications/Visual First.app/Contents/MacOS/visual-first`.

Use your executable's path in place of `visual-first` below if it is absent
from your PATH. Quote paths containing spaces. Run from the project
directory or a subfolder, or pass `--project "/path/to/project"`.

```sh
visual-first snapshot status
visual-first snapshot selection
visual-first snapshot --help
```

`status` reports the project, scan source and timestamp, revision,
associated commit, scan scope, and indexing errors. It also shows whether
a commit comparison is available. Queries read the latest published scan
in the running viewer. Check `out_of_date`, `indexed_at`, and
`files_with_errors` in the JSON when a result depends on recent edits or
complete coverage. Select a Treemap method, class, or folder to query it
with `--selection`.

## Scan saved changes

```sh
visual-first snapshot scan-changes --json
```

This runs the same working-tree scan as **Scan Changes**, or **Scan Project**
on a project without a local commit. It uses the open project's folder
selection, worker limit, and constraint modes. The command waits for the
app to publish the new snapshot and returns its revision, audit coverage,
and constraint results. The app displays findings from that revision.

**Enforce** gives a nonzero exit code when a check fails or cannot be
verified. **Record** reports findings in the output. Use the existing
constraint queries to inspect source locations. [Constraints](constraints.md#check-the-result)

If the project is busy, retry after the current operation finishes. The
terminal client waits up to ten minutes for the result. A running scan
can finish in the app after the client disconnects.

## Inspect dependencies

```sh
visual-first snapshot find 'Editor::save'
visual-first snapshot deps --method 'Editor::save()' --to-class Record
visual-first snapshot deps --class Record --direction incoming
visual-first snapshot deps --folder src/view --level classes --cross-boundary
visual-first snapshot deps --selection --transitive
visual-first snapshot deps --class Record --direction incoming --transitive --max-hops 2
```

Use the symbol ID shown by `find` if a name has several matches, such as
overloads or classes in different namespaces. `--direction` accepts
`outgoing`, `incoming`, or `both`. Each direct relationship groups its
indexed source locations by source, destination, and type.
`--types base-class` includes inheritance declarations such as `using Base::Base`.
`--types construction` shows sites where source creates objects.
`--types friend-class` at class detail shows grants of access to private and
protected members. The link runs from the declaring class to the friend and
reports the declaration's location. Use `--direction incoming` on the friend
class to find who grants it access.
`Scan Baseline` locations refer to the reported commit. `Scan Changes`
locations refer to the working tree at the time of the scan.
`--to-class` narrows destinations to the named class, including its
methods. `--cross-boundary` limits direct relationships to edges entering
or leaving the subject.

Use `visual-first snapshot find main.cpp` to find an entry-point file and its
global `main()` function. Use the reported file path or copy the symbol ID
to tell application and test entry points apart. Pass the file group's ID
to `--class` or the function's ID to `--method`. JSON symbol rows mark both
with `"entry_point": true`, and status counts entry-point files in
`entry_points`.

`--transitive` reports distinct reachable symbols with their shortest
distance in `hops`, with the subject as the starting point. Use
`--direction incoming` to find the callers and other dependents of a
subject, or `--direction outgoing` to find its destinations. Outgoing is
the default. Use a single direction per transitive query. At method
detail, outgoing results can also include class destinations of
construction, type, and value dependencies. `--max-hops` limits the rows shown.
`max_reach_depth` reports the full traversal depth for the query before
applying that limit.

Queries start with the Treemap dependency filters for the requested detail
level, including when the Graph tab is open. `--method` defaults to methods
and `--class` defaults to classes. Other scopes default to the active
Treemap level. Use `--level methods` or `--level classes` to choose a level.

Use `--types`, `--depths`, or `--tests yes|no` to override filters for one
command. `--depths` selects folder crossing categories. `--tests` controls
links originating in the top-level `tests/` folder independently of those
categories. The dependency reference lists the `--types` values and
the source patterns they cover. [Accounted Dependencies](accounted-dependencies.md)

This command looks at calls crossing between model and view with test
links excluded.

```sh
visual-first snapshot deps --folder src --level classes --types call --depths model-view --tests no
```

Use `--types type-use` to find explicit type names in method bodies and type
aliases, such as `Record` in `sizeof(Record)` or `using Entry = Record`.
The result groups sites by their owning method or class and referenced type.
Library type uses appear as `type-use` sites in `snapshot external --library` results.

```sh
visual-first snapshot deps --method 'Editor::inspect()' --types type-use
visual-first snapshot external --library Qt
```

Friend declarations that name a library class appear as `friend-class`
sites in the external library results.

Use `--types value-reference` to inspect reads, writes, and other references to
class fields, static members, and named values at namespace or file scope.
Each site reports its named target and `access`, which can be `read`,
`write`, `read and write`, or `reference` when Clang supplies neither access
flag. When the declaring class is indexed, the relationship points to that
class. Direct outgoing queries also report project values without a class
endpoint by their declared name.

```sh
visual-first snapshot deps --method 'Editor::save()' --types value-reference
```

Use `--types function-reference` to find resolved functions used as values,
such as passing `&Editor::save` as a callback or assigning a named function to
a pointer. Method results point to the referenced method when it is indexed.
Class results group references by declaring class. Use `--types call` for
invocations and `--types signal` for recognized Qt signal connections.
For an explicit template callback, the source site's `target_id` identifies
the specialization. Use `--depths within-class` on a class query to inspect
calls and function references from its initializers back into the same class.

```sh
visual-first snapshot deps --class Editor --types function-reference
visual-first snapshot deps --method 'Editor::save()' --direction incoming --types function-reference
```

Use `--types macro-use` to inspect project macro uses. Each site gives the
written macro name and its `declaration_file` and `declaration_line`. The
relationship points to the defining file's class when the file maps to
one indexed class. Direct folder queries can also report file-scope uses.

```sh
visual-first snapshot deps --folder src --types macro-use
```

## Inspect metrics

```sh
visual-first snapshot metrics --class Editor
visual-first snapshot metrics --selection --json
```

Metrics use the same definitions as the Treemap. They include indexed
definition LOC, distinct incoming and outgoing neighbors, presence of
incoming and outgoing dependencies, instability, and reach in both directions.
Downstream reach counts the distinct symbols the subject can reach.
Upstream reach counts the distinct symbols that can reach the subject.
Both counts exclude the subject and use the enabled dependency filters.
JSON reports `downstream_reach` and `upstream_reach`.
`downstream_max_hops` and `upstream_max_hops` give the Treemap's maximum
reach depth in each direction. The depth is the last step at which a
distinct relationship is first visited. A class destination or a link
back into a cycle can extend this depth.
For folder subjects, metrics are reported per method or class in the folder.

**Code age** and **Last changed** use the oldest and newest surviving
code lines attributed by Git. Both are measured in whole days relative
to the baseline commit. For classes they include the class definition
and its indexed method definitions. A rewrite can make the age more recent,
and an edit that only deletes lines can leave Last changed unchanged.
Working-tree scans use the same committed history for matching symbols.
New working-tree symbols without a committed definition show **Uncommitted**.

JSON reports `code_age_days`, `last_changed_days`, and `history_status`.
The day values are null when history is unavailable.

**Change count** measures how many distinct commits edited a symbol's
indexed code after its confirmed introduction. It traces the definition
ranges through Git history, including edits that only delete lines. A
commit touching several parts of a class counts once for that class.
Working-tree scans use the count from the baseline for matching symbols.

JSON reports `change_count` and `change_count_partial`. A partial count
describes the edits visible in the available history, such as when a
shallow clone cuts off the history. Both fields are null when the count
is unavailable.

## Inspect external usage

```sh
visual-first snapshot external
visual-first snapshot external --library Qt --level classes
visual-first snapshot external --executable git --transitive --max-hops 2
visual-first snapshot external --selection --json
```

`external` lists the library and executable names detected in the current
scan and the number of direct users of each. Pass one target with
`--library` or `--executable` to list the methods or classes that use it.
Library sites report the dependency kind, target declaration, and
location. They include calls, construction, resolved Qt signal
connections, declared types, value references, function references, and macro
uses. Value sites report `access`. Macro sites report the definition line.
Direct library queries list file-scope macro uses, type uses, and function
references by file. Use class detail to include member and base types.
JSON reports each site's `type` and `target`. Lines and UTF-16
columns are one-based, with an exclusive end position when a source
range is available. Executable sites name the inferred program.
Use the exact `key` from the JSON catalog. For detected launches with an
unknown program, the display name is **Unknown executable** and the command
is `visual-first snapshot external --executable ""`.

Add `--transitive` to also find indirect users. The walk starts at the
direct users (hop zero) and follows incoming project dependencies using
the enabled dependency filters. JSON marks direct users with `direct`
and reports `hops` and `sites` for each row. Use `--method`, `--class`,
`--folder`, or `--selection` to narrow the results. That scope applies to
the reported symbols and the traversal can pass through other folders.

## Inspect unaccounted references

Select **Record** or **Enforce** under **Constraints → Unaccounted
dependencies**, then scan the version of the project you want to inspect.
Use **Unacc. deps** in Source or Seesoft to see the findings from that scan.

```sh
visual-first snapshot constraints --json
```

The `unaccounted_dependencies`, `class_ownership`, and `missing_qdoc` objects
give the selected mode, result, and finding count for each rule. Check `source`, `revision`,
and `scan_scope` to identify the audited snapshot. A failing or unverifiable
rule in **Enforce** produces a nonzero exit. Before a working-tree pass, the viewer
checks the inputs against the published scan. After saving edits, run
`snapshot scan-changes` to publish a new result. [Constraints](constraints.md)

```sh
visual-first snapshot unaccounted
visual-first snapshot unaccounted --class Editor --json
visual-first snapshot unaccounted --method 'Editor::save()'
visual-first snapshot unaccounted --folder src/view
visual-first snapshot unaccounted --selection
```

Each result includes the source file, line, highlighted range, target
symbol, and how the source refers to it. JSON uses one-based lines and
columns, with columns and lengths measured in UTF-16 code units to match
the Source view. An unresolved overload lists candidate declarations at one
source location. Where Clang supplies a compiled template body, the viewer
can record concrete call targets and account for built-in operators at that
site. Use `--limit` and `--offset` to page through results.

`dependency_audit` reports `not-checked`, `partial`, or `complete` for
the published scan. A complete audit covers authored symbol references
reported by Clang for the files and compiler settings in the scan.
Ordinary local variable accesses and namespace qualifiers are excluded.
Clang references generated by a known macro can be covered by its recorded
macro use. Type names written in macro arguments retain their own source
sites. Inspect the findings to decide which relationships to visualize or
restrict.

## Inspect class ownership findings

Select **Record** or **Enforce** under **Constraints → Class ownership**,
then run a scan. Use the **Class ownership** overlay in Source or Seesoft
to find the flagged definitions.

```sh
visual-first snapshot ownership
visual-first snapshot ownership --json --limit 20 --offset 0
```

Each item gives the definition's `name`, `kind`, project-relative `file`,
one-based `line` and `column`, and highlighted `length`. The kinds are
`free-function` and `namespace-variable`. `class_ownership_audit` reports
`not-checked`, `partial`, or `complete` for the published scan. The
findings reflect the selected scope and active build configuration.
[Class ownership](constraints.md#class-ownership)

## Inspect missing QDoc

Select **Record** or **Enforce** under **Constraints → Missing QDoc**, then
scan the version you want to inspect.

```sh
visual-first snapshot missing-qdoc
visual-first snapshot missing-qdoc --json --limit 20 --offset 0
```

Each item gives the symbol `id`, qualified `name`, `kind`, project-relative
`file`, and one-based `line`. When available, a method's location points to
its declaration. Check `missing_qdoc_audit` for `not-checked`, `partial`,
or `complete`. Run **Scan Changes** or **Scan Project** after editing a
comment or a `.qdoc` file. [Missing QDoc](constraints.md#missing-qdoc)

## Inspect compiler commands

Run a scan in the viewer, then query the commands it used. This helps an
agent investigate include errors or check which compiler settings apply
to an app or test source file.

```sh
visual-first snapshot compile-commands
visual-first snapshot compile-commands --file src/view/main.cpp --json
visual-first snapshot compile-commands --output build/exports/compiler-commands.json
```

The report gives the scan revision, source version, Qt kit, and one item
per translation unit. Each item includes a project-relative `file`, the
`working_directory`, the compiler `arguments`, and their `settings`
source. Check `inferred`, `reused`, and `diagnostic` when investigating
partial results. Baseline arguments can include temporary checkout paths.

Use `--limit` and `--offset` to browse the results in the terminal.
`--output` saves every matching item from the same scan, and a relative
output path starts at the project root. **Debug → Export Compiler Commands**
saves the full report with a timestamp under `build/exports/`.

## Inspect changes since the commit

```sh
visual-first snapshot changes --level classes --json
visual-first snapshot changes --folder src/view --level methods
visual-first snapshot changes --selection --types call
```

Run **Scan Changes** or `snapshot scan-changes` on a project with a local
commit to load this comparison. The query reports added, modified, and
removed symbols, plus added and removed dependencies. Modification follows
the Treemap's file-based marking.
Removed symbols and dependencies use source locations from the reported
baseline commit. A scoped query includes dependency changes with at least
one endpoint in its scope. The dependency filters apply to those edges.

In JSON, `items` contains symbols and `dependencies` contains edges. Each
row has a `change` field. `--limit` and `--offset` page through the combined
list, with symbols first. Check `comparison_available` to distinguish
an empty comparison from an unavailable one. `comparison_partial` marks
incomplete index coverage. Removals are omitted in that case. The
historical **Change count** metric separately counts edits across commits.

## Use the results with a coding agent

Ask a question such as “Why does `Editor::save()` depend on `Record`, and
how can we reduce that coupling?” The agent can query the methods and
inspect the reported source locations from its terminal. The project’s
`AGENTS.md` tells it when to use these commands.

Results go to standard output as text by default. Pass `--json` for
structured output. The command reads from the viewer over a private local
connection and needs no snapshot file. Large results can be paged with
`--limit` and `--offset`. Errors are written to standard error.

If an agent's terminal restricts local sockets, allow the query through
its normal permission prompt or paste the terminal output into the
conversation.
