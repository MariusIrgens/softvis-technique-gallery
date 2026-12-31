# Accounted Dependencies

Visual First records dependencies from C++ source during a scan. Use this
reference to identify a relationship, interpret a source highlight, or
check whether an unaccounted reference needs a scanner rule.

## Dependency kinds

The names below match the dependency legend. Pass the keys as a
comma-separated list, as in `visual-first snapshot deps --types call,construction`.

| Kind | Query key | What it covers |
| --- | --- | --- |
| Function call | `call` | A resolved invocation, such as `record.save()` or a call to an overloaded operator. The relationship points from the caller to the callee. |
| Construction call | `construction` | Creation of a class object through a variable initializer, temporary, `new`, list initialization, or a resolved implicit constructor call. The Methods view points to the constructor box. The Classes view points to the class. |
| Qt Signal connection | `signal` | A typed `QObject::connect` with a resolved signal, a receiver or context object, and a resolved method or inline lambda as receiver. The link points from signal to receiver. The `connect` invocation is itself a Qt library call. |
| Inheritance | `base-class` | A class names a base class. The relationship points from derived to base. `using Base::Base` counts when it names the constructors of a direct base. |
| Friend class | `friend-class` | A declaration such as `friend class Reader` grants a class or struct access to the declaring class. The link points from the granting class to the friend. Resolved aliases and friend class templates are covered. |
| Member type | `member-type` | A field or static data member uses a named type, as in `Record *current` in `Editor`. The link points from `Editor` to `Record`. |
| Parameter type | `parameter-type` | A named type in a parameter, such as `Record` in `void inspect(const Record &record)`. |
| Return type | `return-type` | A named type in a result, such as `Record` in `Record load()`. |
| Type use | `type-use` | Other explicit uses of a named type, as in a local declaration, cast, `sizeof(Record)`, or `using Entry = Record`. This includes resolved type names in class template specializations and `extern` variable declarations. |
| Value reference | `value-reference` | A use of a field, static member, enum constant, or named value at file or namespace scope. The site reports `read`, `write`, `read and write`, or `reference`, and links to the value's owner when indexed. |
| Function reference | `function-reference` | A resolved function used as a value, as in `schedule(&Editor::save)` or a named function assigned to a pointer. A resolved template callback can retain its specialization at the source site. |
| Macro use | `macro-use` | A written invocation with the macro name and definition location. A project macro links to the class in its defining file when the file has exactly one indexed class. |

## How references map to the views

- Calls and constructions can originate in `main()`, methods, lambdas,
  default arguments, and initializers. A class-owned initializer can
  contribute a class relationship. Call sites can identify a lambda or mark
  a virtual call to its statically resolved target.
- Type dependencies can resolve through pointers, references, arrays,
  aliases, and template arguments. A member-pointer declaration such as
  `QColor AppTheme::*` can record both the field type and its owning class.
  Explicit lambda parameter and return types use the same signature kinds.
  A standalone `enum class` can be a class-level target. A nested enum can
  link to its containing class.
- Inheritance, member types, and friend classes have link filters at class
  detail. Internal links use indexed endpoints. Source highlights and
  direct queries can also expose some references without a link, such as a
  project macro in a file with no indexed class.
- Repeated uses can share one relationship, with source sites available in
  queries. Dependency type filters can hide a recorded link. In Source,
  turn on **Int. Deps.** or **Ext. Deps.** and hover a highlight for its kind
  and target. [Visual First Workbench](visual-first.md)

## External libraries and executables

Library declarations outside the project source inventory use the same
dependency kinds. Library results report the target, its declaration and
the site that uses it. Visual First groups them by header location under
names such as **Qt**, **C++ standard library**, **Graphviz**, and **libclang**.
Other header paths can appear under **Unidentified external**. For example,
`std::optional<int>` as a return type and `std::nullopt` as a value
reference belong to the C++ standard library. `QStringLiteral` is a Qt
macro use.

Executable launches have their own records. The scanner recognizes Qt
`QProcess` launch APIs such as `start`, `startDetached`, `startCommand`, and
`execute`. It can infer the program from literals and some statically
traceable values, including a preceding `setProgram` on the same process in
the same block. Unresolved program names appear as **Unknown executable**.
Use `visual-first snapshot external` to discover libraries and executables.
[Snapshot Queries](snapshot-queries.md#inspect-external-usage)

## When an existing rule covers a reference

- **Construction and its type name.** In `QFileInfo(path).fileName()`, the
  construction accounts for its matching type name. A recorded conversion
  can account for the implicit constructor at the same expression. One
  expression can still have separate sites for distinct constructor calls.
- **Qualifiers.** An owner name such as `Editor` in `Editor::save` can be
  covered by the same call or function reference. The qualifier in an
  out-of-line definition identifies the class that owns the definition.
- **Macro output.** The audit can cover a generated reference through its
  recorded call or construction, or when Clang's locations tie it to a
  known library macro expansion. A type name written as a macro argument
  can retain its own site, such as `Mode` in `QFETCH(Modes::Mode, mode)`.
  Qt-generated `QPrivateSignal` tags are excluded as class and construction
  targets. Project-defined classes with that name use the usual rules.
- **Instantiated templates.** When Clang supplies compiled template bodies,
  a generic call site can record the concrete targets. Proven built-in
  operators can be covered at that site. Unresolved overloads can produce
  one finding that lists their candidate declarations.

## Investigate an unaccounted reference

The audit checks authored symbol references Clang reports in the selected
files and active compiler configuration. Ordinary local variable and
parameter accesses, namespace qualifiers, and implicit index events are
outside that set. Include directives supply compiler inputs. Coverage is
limited to the code that Clang parses and the references it can report.
Targets chosen at runtime, such as a pointer's eventual callee or a
string-based Qt connection, can remain unknown. A resolved call to a
project free function can be a finding because the model uses class-owned
methods and `main()` as callable nodes. Class ownership checks free-function
definitions separately. [Constraints](constraints.md#class-ownership)

1. Scan with **Unaccounted dependencies** set to **Record** or **Enforce**.
   Check the source version, scope, and `dependency_audit` in
   `visual-first snapshot status --json`. A `partial` result calls for checking
   the compiler inputs first. [Compiler settings for scans](build.md#compiler-settings-for-scans)
2. Hover the **Unacc. deps** mark in Source or run
   `visual-first snapshot unaccounted --json`. Match the file, range, target, and
   reference role to the expression. For a known relationship, inspect the
   matching `snapshot deps --types` or `snapshot external` results.
3. Use the exact expression and compiler context when reporting a gap.
   A maintainer can extend an existing kind, add a new kind, or account
   for a generated or duplicate reference through an existing site.
   Use project code changes for patterns the project intends to restrict.
   [Constraints](constraints.md)
