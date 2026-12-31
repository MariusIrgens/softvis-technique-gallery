# Project Architecture

Follow this guide when developing a visualization application for use with
Visual First. The same rules apply to developers and coding agents. A
consistent folder, class, and method hierarchy lets Visual First show how
the application is organized and how its parts depend on each other.

See the [Technique Gallery design](technique-gallery.md) for this project's
research workflow, classification rules and acceptance checks.

## Constraints

1. **Object-oriented development.** Give each class a clear responsibility.
   Put behavior in the class that owns it so the viewer can map each method
   to its class. Keep shared variables and constants on their owning class
   or struct. Use namespaces to organize types. The program's global `main()`
   is the entry-point exception. Keep it in `main.cpp` and put the application
   behavior in classes.
2. **C++ and Qt.** Follow Qt's coding style and conventions. Prefer Qt
   modules for functionality that the app needs on Linux and macOS.
   [Qt Coding Style](https://wiki.qt.io/Qt_Coding_Style) ·
   [Qt Coding Conventions](https://wiki.qt.io/Coding_Conventions) ·
   [Qt Setup and Modules](libraries.md)
3. **Template setup.** Use the supplied qmake project, folder structure,
   and test setup. [Folder Structure](folder-structure.md)
4. **Architecture rules.** Give each class its own file or matching
   `.h` and `.cpp` pair. Separate application data from presentation, using
   Qt's model/view framework as a guide.
   [Qt Model/View Programming](https://doc.qt.io/qt-6/model-view-programming.html)

Keep application data and domain logic in `src/model/` so they can be used
and tested without opening a window. Keep widgets, drawing, interaction,
layout algorithms, and layout library integrations in `src/view/`. Layouts
read model data and compute geometry for views to draw.

## Developing a change

`MainWindow` shares one `GalleryLibrary` between the gallery and detail
views. Save edits through the library so it can validate them before
writing the paper record. Group classes that change together. Keep
common storage and validation independent of import and sharing.
When adding or renaming application classes, update `SOURCES` and
`HEADERS` in [`src/gallery.pri`](../src/gallery.pri), which both
qmake projects include. Test classes belong in `tests/starter-checks.pro`.
[Gallery window](folder-structure.md#gallery-window)

Compile the app from the Build tab or use the terminal commands in the
build guide. [Build and Package](build.md)

Coding agents can add focused Qt Test checks in `tests/` when they help
verify a change, then build and run those checks from the terminal.
[Tests](tests.md)

## Inspecting dependencies

To scan the project and inspect it in the viewer, follow the workbench
guide. [Visual First Workbench](visual-first.md)

Use the live snapshot commands to check dependencies and metrics when
discussing a design change. The root `AGENTS.md` points coding agents to
the commands. [Snapshot Queries](snapshot-queries.md)

Use the viewer's **Constraints** tab to record or enforce **Class ownership**
and **Unaccounted dependencies** for a scan. [Constraints](constraints.md)

## Project checkpoints

Visual First commits the saved project as one checkpoint. Keep all files
in `src/` and `tests/` eligible for Git tracking so the committed
architecture can be reconstructed. Put generated build output in `build/`.

Store local credentials and private runtime configuration in the ignored
`secrets/` directory. Load those values at runtime and keep source and
tests in their tracked directories. [Folder Structure](folder-structure.md)

## QDoc comments

Visual First displays these descriptions when you select a class or method.
Add a concise `/*! ... */` comment above each method declaration, or above
the definition when it introduces the method.
[QDoc comment syntax](https://doc.qt.io/qt-6/qdoc-guide-writing.html#qdoc-comments)

Use **Constraints → Missing QDoc** to find symbols whose descriptions
are missing from the scan. [Missing QDoc](constraints.md#missing-qdoc)

```cpp
class ItemCollection
{
public:
    /*! Returns the number of stored items. */
    int itemCount() const;
};
```

Document each class and struct in its matching `.cpp` file, or in a
`.qdoc` file for a header-only type. Use `\class` with the qualified type
name, followed by a `\brief` summary and a short description.
[QDoc class command](https://doc.qt.io/qt-6/13-qdoc-commands-topics.html#class)

```cpp
/*!
    \class ItemCollection
    \brief The ItemCollection class stores items in display order.

    Views read the collection to compute layouts and display its items.
*/
```
