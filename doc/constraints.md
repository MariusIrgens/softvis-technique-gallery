# Constraints

Choose a mode for each rule in **Constraints**, then scan the version of
the project you want to check. Visual First remembers your selections
between launches and uses them for each project you open. On first use,
**Class ownership** starts in **Enforce**. **Unaccounted dependencies**
and **Missing QDoc** start in **Record**.

| Mode | Result |
| --- | --- |
| **Skip** | Run the scan with this check off. |
| **Record** | Collect findings for inspection. |
| **Enforce** | Collect findings and fail the check when any are present. Passing requires a complete audit with zero findings. |

## Unaccounted dependencies

This check looks for source references Clang reports that the viewer's
dependency model leaves unrepresented.

Start in **Record**. Use **Unacc. deps** in Source, Seesoft, or the Treemap's
**Color Mapping** menu to locate findings. A Visual First maintainer can
account for a relationship by visualizing it or adding an allowance to
the viewer's rules. Switch to **Enforce** and scan again when the project
is ready for the check.

The dependency reference lists the supported kinds, where to see them,
and how the audit handles generated and unresolved references.
[Accounted Dependencies](accounted-dependencies.md)

## Class ownership

Classes and structs own project-defined functions and data. The global
`main()` for each executable is the sole free-function exception. Use
namespaces to group types and ordinary local variables inside methods or
`main()`. A `.cpp` definition of a method or a static data member belongs
to the class named in its definition. External library calls and
declarations of library-owned symbols are allowed.

The check records free function definitions and global or namespace-scope
variable definitions, including constants. Move a helper needed by one
class to a private method. Make it static if it can run without an instance.
Keep constants shared by the class in static data members and values used
by one method as locals.

```cpp
class Renderer
{
private:
    static int chooseScale(int width);
    inline static constexpr int minimumScale = 1;
};
```

Turn on **Class ownership** in Source or Seesoft to see amber marks at the
definitions. Hover a mark in Source for its name and the reason it was
flagged. Work through the findings in **Record**, then select **Enforce**
and scan again.

### Enums

Nest an enum alongside its dedicated helper methods, constants, or presets
in a single class or struct. Prefer a `struct` when those members are public.
A standalone `enum class` suits a simple set of named values.

### Flags

Use `enum class` for individual flags and `Q_DECLARE_FLAGS` for the set
type. Initialize custom sets with braces and combine existing sets with
`|`. Declare shared presets as `static constexpr` members.
`Q_DECLARE_OPERATORS_FOR_FLAGS` generates free operators
that Class ownership reports. [Qt QFlags](https://doc.qt.io/qt-6/qflags.html)

```cpp
#include <QFlags>

struct Access
{
    enum class Mode { Read = 1, Write = 2 };
    Q_DECLARE_FLAGS(Modes, Mode)

    static constexpr Modes defaults{Mode::Read};
};
```

Inside a method, use `Access::Modes custom{Access::Mode::Read, Access::Mode::Write}`
to select flags or `auto defaults = Access::defaults` to copy a preset.

## Missing QDoc

This rule checks the same descriptions shown in the Treemap for indexed
project classes, structs, methods, and handwritten `main()` functions.
A non-empty brief satisfies the rule. Each overload needs a description.
Use the declaration's comment for a method with a header and the matching
class QDoc block or `.qdoc` file for a class. [QDoc comments](architecture.md#qdoc-comments)

Start in **Record** and scan. The Console reports the number of missing
descriptions. Run `visual-first snapshot missing-qdoc` for the symbol names and
source locations. Method findings point to the declaration when available.
Use **Missing QDoc** in Source or Seesoft to highlight those declarations
in violet. The Source minimap shows the same findings. [Source](visual-first.md#source)

Select **Enforce** and scan again to require complete coverage and zero findings.

## Check the result

Read the Console after scanning. A failed check still publishes its
findings. An incomplete audit with zero findings reports **Could not verify**.
A result covers the selected files and active build configuration. A
baseline result applies to its commit. To check saved edits, use the working
scan button or run `snapshot scan-changes` from the project folder. The
command refreshes the app and returns the result of the new scan.

```sh
visual-first snapshot scan-changes --json
visual-first snapshot constraints --json
visual-first snapshot unaccounted --json
visual-first snapshot ownership --json
visual-first snapshot missing-qdoc --json
```

Both commands exit nonzero if any rule in **Enforce** fails or cannot be
verified. Use `constraints` to read the latest published result. The report
checks that the indexed source, compiler inputs, and `.qdoc` files still
match before returning a working-tree pass. Scan again after edits.
[Snapshot Queries](snapshot-queries.md)

## Export results

After a scan, choose **Debug → Export Record Results**.
The viewer saves one timestamped JSON report in the open project's
`build/exports/` folder and posts its path in the Console. Share that file
when comparing results from another machine or asking a coding assistant
to investigate findings.

The report includes the OS and CPU architecture, scan time and scope,
baseline or working-tree source, and commit when available. Each check
shows the mode used for the published scan, its verdict and coverage,
and every finding with a project-relative location. Partial scans and
failed **Enforce** checks can be exported. For a skipped check, coverage
reads `not-checked` and the verdict reads `skipped`.

## Viewer policy and project tests

Visual First compiles the constraint rules from its own
`src/model/constraints/`. The viewer controls the selected mode and
provides read-only diagnostics to coding agents. Use a trusted build and
settings outside the agent's write access, including when the project open
in the viewer is Visual First itself.

The project's `tests/` folder is for behavior checks developers and agents
can write and run as the application evolves. [Tests](tests.md)
