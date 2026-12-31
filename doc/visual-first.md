# Visual First Workbench

Visual First opens a project folder and lets you browse its source, inspect
its C++ architecture, compare it with a local Git commit, and build the app.
Edit the project with your coding assistant in that folder. The generated
app starts with a blank canvas and a **Show example** button that draws
sample bars. The controls below belong to the Visual First workbench.
[Starter window](folder-structure.md#starter-window)

## Open and build a project

| Control | What it does |
| --- | --- |
| **File → New Project…** | Choose a parent folder, enter a new folder name, and click **Create Project Folder**. Visual First creates and opens a Qt Widgets starter with source, tests, guides, and qmake build targets. |
| **File → Open Folder…** | Open an existing project root. Visual First remembers the last folder for the next launch. |
| **File browser** | Select a file in the active tab. **Source** previews text files. Treemap, Seesoft, Graph, and History locate matching `.cpp` or `.h` files in their current drawings at the current zoom. The arrow above the browser hides or reveals the tree. Drag its divider to resize it. |
| **Console** | Read the latest 100 numbered messages, including scan timings, build progress, and Git errors. Drag the divider below it to resize it. |
| **Settings → Build Tools…** | Detect or choose a local Qt 6 kit and Make. Save the executable paths for the next build or scan, or copy the terminal status command. |
| **Build → Build & Run** | Run the open project's qmake build and launch the resulting app. |
| **Build → Package Release** | Run the project's release packaging target for this machine. The starter places packages in `build/packages/` and writes build logs to `build/logs/`. |
| **Debug → Export Compiler Commands** | Save the compiler arguments used by the published scan to `build/exports/`. The Console reports the saved path. |
| **Debug → Export Record Results** | Save the published results of all three constraint checks to `build/exports/`. |

The starter's `starter.pro` defines the build and packaging targets. Use the build
guide to run or customize the same commands from a terminal.
[Build and Package](build.md)

## Appearance

Open **Settings → Appearance…** to choose canvas and editor colors, text
and selection colors, interface and code fonts, and unfocused opacity.
The Treemap and Source samples update as you edit. **OK** applies and
saves the settings for future launches. **Cancel** discards the edits.
**Reset to Defaults** restores the built-in dark appearance in the preview.
Unfocused tiles and links start at **25%**. The Treemap's **Unfocused
links** slider shares the saved link opacity.
Changing appearance keeps the current scan, layout, and selection.

## Git/Snapshot

A snapshot is Visual First's index of the project's C++ classes, methods,
and relationships. Choose a scan to load the committed or working
architecture. The Treemap uses the published scan and the Graph lays it
out on demand. Check the Console for indexing errors or a request to scan
again when results look incomplete or stale.

| Control | What it does |
| --- | --- |
| **Scan Project** | Index the saved working files in a project that has no local commit yet. |
| **Scan Baseline** | Index and display the local commit. Source opened from its Treemap refers to that commit. |
| **Scan Changes** | Refresh the working index, reusing unaffected translation units when possible, and compare it with the local commit. Use it after saving edits. An agent can run the same scan with `visual-first snapshot scan-changes`. |
| **Folder Selection…** | Choose files and folders to scan during this session. A folder checkbox applies to its descendants. Scan again after changing the selection. Git tracks files according to the repository's rules. |
| **Max workers** | Set the maximum number of files Clang can parse concurrently on the next scan. |
| **Commit** | Review the files and enter a message to record the eligible project changes as a local commit and make it the new baseline. The first Commit can initialize Git. |
| **Push** | Send local commits on the current branch to a remote. Visual First asks for a remote URL when setting up the first push. |
| **Restore** | Review and confirm a return to the local commit. Visual First saves affected edits in a recovery stash. The dialog lets you include new untracked files. |
| **Changed-file count** | Open the changed files and their Git diffs, plus any removed symbols and dependencies from the architecture comparison. |

## Constraints

**Unaccounted dependencies** checks for source references left out of the
dependency model. **Class ownership** checks for project-defined free
functions and namespace-level variables. **Missing QDoc** checks for
classes and methods without a description. Each mode applies to the next
scan. **Skip** turns the check off, **Record** collects findings, and
**Enforce** requires a complete audit with zero findings. The Console
reports each outcome. [Constraints](constraints.md)

The [exported report](constraints.md#export-results) includes each check's
mode, verdict, coverage, and findings from the published scan.

## Source

**Source** is a read-only text viewer with C++ syntax highlighting. The
file browser opens the working copy while this tab is active. **Open Source**
in the Treemap opens the file and line from the scan. The gutter shows
the file's line numbers. In **Diff**, the left column shows baseline
line numbers and the right column shows working-copy line numbers.
Added lines have a working number, and removed lines have a baseline
number. Use the working number when referring to the checked-out file.
In **Source Font**, **A−** and **A+** adjust the code font size from the
base size set in **Appearance**. The minimap's outline marks the visible
lines. Click a minimap line to jump
there. In **Mini Seesoft**, use **Y Zoom** to fit or scale the minimap
vertically.

Open **Color Mapping** to combine the overlays. **Diff** shows
line additions in green and removals in red since the local commit.
**Int. Deps.** and **Ext. Deps.** color project and library references
using the dependency colors from the Treemap and Graph. After an audited
scan, **Unacc. deps** marks unaccounted references in red. Hover a
highlight for the dependency kind and target. Value references show the
access, macro uses show the definition location, and external highlights
name the library. **Class ownership** marks definitions in amber.
**Missing QDoc** marks declarations in violet. Hover a violet highlight
to see the symbol name. Each constraint overlay also marks its lines in
the minimap. With **Diff** on, the editor uses underlines and the minimap
places colored marks beside the audited lines.
Highlights apply to the source version that was scanned. [Snapshot Queries](snapshot-queries.md#inspect-unaccounted-references)

## Treemap

The Treemap nests methods inside classes and classes inside folders. Class
area follows the indexed method count. Select a method tile or a class
header to focus it, or a folder header to focus its contents. The sidebar
shows the selected class or method's QDoc description and metrics where
available, with a source preview and **Open Source**. Above the preview,
combine **Diff**, **Int. Deps.**, and **Ext. Deps.** to inspect changes and
dependency sites in the indexed file. Hover a highlight to see its
dependency type and target. With **Diff** on, underlines mark dependencies
over the diff backgrounds. Use **A−** and **A+** to resize the preview
font independently of the Source tab. Click a sidebar section header to
expand or collapse its controls.

Select a folder in the file browser to focus its Treemap header and contents.

Hover a tile or header to see its full name and folder relative to the opened
project. For a method or class, the folder follows its **Open Source** location.

A filled star marks an entry-point file such as `main.cpp`. At method
detail, select `main()` to inspect its dependencies and open its source.
At class detail, the file tile shows the entry point's dependencies together.
Application and test entry points appear in their own folders.

| Sidebar control | What it does |
| --- | --- |
| **Zoom** | **−** zooms out, **F** fits the treemap, and **+** zooms in. |
| **Detail level** | **Methods** shows individual methods and their links. **Classes** groups links by class. In Methods, the square in the class header marks the construction destination. |
| **Dependency types** | Choose which relationships participate in focus and dependency metrics. The default filters show calls, constructions, and Qt signal connections. You can also enable inheritance, friend classes, member, parameter, and return types, type uses, value references, function references, and macro uses, depending on detail level. Function references represent uses such as passing `&Editor::save` as a callback. |
| **Depth level** | Filter by **Within class**, **Same folder**, **Other folder crossings**, or **Model ↔ View** for crossings between `src/model/` and `src/view/`. **Tests** independently covers links originating under `tests/`. |
| **Follow incoming dependencies** | Focus on who depends on the selected item. The default follows its outgoing dependencies. Arrowheads continue to show the direction of each relationship. |
| **Reach depth** | With a method or class selected, step through the focused paths one hop at a time. The slider changes the displayed focus and links. Metrics still use the full graph allowed by the dependency filters. |
| **General / focused links** and **Unfocused links** | Change arrow visibility and opacity. The unfocused slider shares its value with **Settings → Appearance…**. The dependency filters govern reach and metrics. |
| **Link thickness** | **Scale with zoom** is the default and caps links at one physical screen pixel. **1 px** and **2 px (slower)** stay fixed at every zoom level. Wider links can reduce frame rate when the Treemap is dense. |
| **Bundling strength** | Curve links between classes along shared folder and class routes in **Methods** or **Classes**. **0.00** uses the original arrows, and **1.00** applies full bundling. The slider redraws links live using the existing Treemap layout. |
| **Link color** | **By type** uses the dependency colors from the legend. **Directional (slower)** colors links from green at the source to red at the destination. The gradient may reduce frame rate when many links are visible. |
| **Show changed links only** | With a comparison loaded, draw added links in blue, modified links in amber, and removed links in red. A modified link connects the same endpoints with different indexed relationships. Selecting **Changes since Commit** for tiles also activates this filter. |
| **Legend → Dependencies…** | See the dependency colors for **Methods** and **Classes**, with explanations and C++ examples below the overview. |

In **Classes**, use **Friend class** in the Treemap or Graph to see who
grants access to private and protected members. The arrow points to the
friend class. In Source, use **Int. Deps.** or **Ext. Deps.** to find the
declaration.

Use **Color Mapping** to color methods or classes by LOC, dependency counts
or presence, upstream or downstream reach, instability, Git history, or
changes. Instability divides outgoing neighbor count by the sum of incoming
and outgoing counts. Its scale runs from blue at 0 through white at 0.5 to
red at 1. **Low** and **High** set the gradient endpoints where those sliders
are shown. **Changes since Commit** marks new tiles green, tiles from changed
files amber, and activates the link comparison filter.

**External library dependency** colors methods and classes that use the
chosen library through calls, construction, Qt signal connections, declared
types, type uses, value references such as `std::nullopt`, function
references, and macro uses such as `QStringLiteral`. Member types and
inheritance count toward the class.
**External executable** colors users of the chosen program. With no tile
selected, enable **Follow incoming dependencies** to highlight indirect
users through project links.

**Unacc. deps** colors methods and classes by whether
they contain a finding from the reference audit. **Audit unavailable**
indicates that the scan could not establish a value for the symbol.

## Seesoft

Seesoft shows files under `src/` and `tests/` as columns of line-length
bars. Matching `.h` and `.cpp` files share a lane. **Diff** highlights
added and removed lines. **Zoom** has independent
**X** and **Y** controls, each with **−**, **F**, and **+**. Click a folder
header to fit its width and see aggregate file and line counts. Click a
file for its details and **Open Source**. Method counts appear when the
current architecture scan has data for those files. **Unacc. deps**
colors lines with unaccounted references red. **Class ownership** colors
lines with ownership findings amber, and **Missing QDoc** colors
declarations with missing descriptions violet. When any overlay is active,
files with a match in any enabled overlay stay at full opacity. The other
files' line bars fade to 25%. With **Diff** on, small marks at the left of
the line bar show the findings alongside the diff colors.

## Graph

Clear the node selection and click **Update Graph** to lay out the current
scan as a force-directed graph. Update after a new scan or after changing
**Detail level**, **Dependency types**, or **Node size**. The enabled dependency counts
affect the layout. **Node size → None** uses the default sizes.
**Color Mapping** and the **Links** controls change the drawing directly.
**Link color** and **Show changed links only** work as in the Treemap.
**Link thickness** offers **Auto** and fixed widths up to **4 px**.
**Width mapping** defaults to **Uniform** and can also size
arrows **By dependency count**. In **By type**, links with several dependency
types use a neutral color. Their tooltip lists the types and counts.
Selecting **Changes since Commit** for nodes activates the link comparison
filter. The current graph drives layout and focus while the filter limits
the links drawn. **Zoom** provides **−**, **Fit**, and **+**.

At class detail, the entry-point file has a star even when node names
are hidden. At method detail, the graph shows the `main()` function.

Select a node to focus the full downstream path in the current graph.
Under **Links**, **Follow incoming dependencies** traces back from
the selection. Unrelated nodes, arrows, and names fade. Click the graph
background to clear the focus. In comparison mode, a removed link can
highlight at a focused endpoint. Current links determine reach.

With one node selected, use **Focused layout → Radial** and click **Update
Graph** to arrange the reachable nodes in rings around it. Each ring is
one hop farther through the enabled dependencies. **Follow incoming
dependencies** sets the direction for the next update. Select another
node and update to move the center. Clear the selection and update to
return to the force-directed drawing.

**Node names** controls the screen-sized labels centered over the nodes.
Use **−** and **+** to change the font size, or **Filter by metric** to
show labels for values above a cutoff. A cutoff of 150 LOC shows names
for nodes with more than 150 lines of code. These measurements use the
snapshot and filters applied to the displayed graph. **None** shows all
node names. **Always show name of selected node** is on by default and
keeps selected labels visible through the metric filter.
**Show node names** toggles all labels.

## History

Open **History** and click **Update History** to read the current branch's
local Git commits. This works before the first architecture scan. The
update waits while a scan is running. When the viewer detects a newer tip,
**Update available** signals that another manual refresh is available.
Merges appear where their changes entered the current branch.

File rows are ordered by first appearance. A bar starts at the file's
introduction and ends at deletion or the latest commit. Detected renames
continue in the same row. All bars have the same thickness at the current
zoom level. Marks use **E** for edits, **R** for renames, **X** for
deletions, and **S** for files present at the start of a shallow history.
Compact marks use the same colors as the letters when space is tight. If
events share a pixel, the selected commit's event takes priority. Hover a
bar to see its path at that point in history, or click it to see file
details and the committed line count.

Select a file in the file browser to jump to the first loaded commit in
its row, including earlier names when Git detected a rename.

Click a tick in the time ruler to highlight the files changed in that
commit and read its full message. With the timeline focused, press **←**
or **→** to step through commits. From an unselected timeline, **←** starts
at the newest commit and **→** starts at the oldest. Select a file to
inspect the comparison with the parent commit. **Open Source** opens the
committed version, using the parent if the file was deleted. Dashed links indicate inferred
code moves for the selected commit. Click a link or its sidebar entry to
inspect matching lines from the old and new files. Right-click the
timeline to clear the selection. A two-finger tap or click works when
your trackpad sends a right-click.

The **X** and **Y** rows under **Zoom** each have **−**, **F**, and **+**.
**X** scales the timeline and **F** fits all commits. **Y** scales file
rows and bar thickness together and **F** fits the rows. Use **Commit
spacing** below **Zoom** to switch between **Equal spacing**, the default,
and **By date**, which spaces commits by elapsed time. The ruler shows
dates and commit subjects where they fit.

Use **File spacing** to switch between **Spaced**, the default with gaps
between file bars, and **Filled**, which uses the full height of each row.
Click **Legend…** below the spacing controls to see the symbols while
you explore the timeline.

## Ask your coding assistant about the project

Give your assistant this project folder and ask it to read `AGENTS.md`
and the guides it links to. For questions about particular classes,
dependencies, or metrics, open **Help → Snapshot
Queries…** and give the assistant the command for the open project if it
needs the executable path. These queries read the current scan from the
running viewer. [Snapshot Queries](snapshot-queries.md)

