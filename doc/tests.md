# Tests

Use `tests/` for focused checks of application behavior. Developers and
coding agents can add a check when a new feature needs verification or
when a bug can be reproduced in a test. Start with a small input and an
expected result, such as the model values a layout receives.

Visual First runs its own architecture constraint checks on audited source
scans. [Constraints](constraints.md)

## Run the checks

The project includes a Qt Test executable defined in
`tests/starter-checks.pro`. Use the same Qt 6 kit as the application and
run this from the project root. [Build and Package](build.md)

```sh
mkdir -p build/checks
(
    cd build/checks &&
    qmake6 ../../tests/starter-checks.pro &&
    make &&
    ./app/starter-checks
)
```

The [test runner](../tests/main.cpp) runs four Qt Test classes. Use
`-functions` to list the methods. Pass one or more names to run just those
checks, including methods from different suites in a single command.

| Suite | Responsibility |
| --- | --- |
| [LibraryChecks](../tests/librarychecks.cpp) | Storage, vocabulary and tag queries |
| [GalleryChecks](../tests/gallerychecks.cpp) | Browsing, editing, widget appearance and PDF navigation |
| [ImportChecks](../tests/importchecks.cpp) | Extraction, simulated Codex, parallel reviewers and recovery |
| [SharingChecks](../tests/sharingchecks.cpp) | Shared records, consent, CLI, MCP and connection lifetime |

Each suite prints its own totals. When several suites run, `-o report.xml,xml`
writes one file per suite, such as `report.LibraryChecks.xml`. A single
suite keeps the requested filename.

```sh
./build/checks/app/starter-checks browseSample
./build/checks/app/starter-checks validateTags
./build/checks/app/starter-checks automaticVocabulary lightDropdowns
./build/checks/app/starter-checks exploreTags browseTags
./build/checks/app/starter-checks emptyAndLegacyLibraries authorPublications browseAuthors
./build/checks/app/starter-checks portableLibrary
./build/checks/app/starter-checks checkContract
./build/checks/app/starter-checks extractPaper
./build/checks/app/starter-checks reviewerSettings parallelReviewers reviewerControls reviewerLimits
./build/checks/app/starter-checks retryFailedImports
./build/checks/app/starter-checks removeFromQueue restoreRemovedPaper
./build/checks/app/starter-checks pdfProcessingAndNavigation
```

The gallery checks use temporary preferences and libraries.

- `browseSample` opens the single card, checks its summaries, sets a new
  cover, edits tags and notes, then recreates the window and library to
  verify the saved changes. [Manual walkthrough](technique-gallery.md#try-stage-1)
- `validateTags` checks required categories, invalid and legacy terms,
  exclusive **None** values and invalid cover IDs.
- `automaticVocabulary` checks category-specific labels, equivalent terms,
  protected edits, evidence, backups, conflicting writes, interrupted
  updates and repeated opens of a temporary library.
- `lightDropdowns` applies a dark palette, opens fixed and editable selectors
  and an action menu, and checks the popup colors and rendered background.
- `emptyAndLegacyLibraries` verifies that fresh libraries start empty and
  existing imports survive when the retired example is omitted.
- `authorPublications` checks coauthors, spelling variants, blank bylines,
  year order and counts for papers with hidden or no cards.
- `browseAuthors` searches the directory, opens a PDF without a card,
  applies an author filter and follows a byline link from a technique.
- `exploreTags` checks a PDF-free library, hidden cards,
  multiple tags, same-card intersections, exclusions, unknown versus None,
  author, venue and year, distinct papers, pagination and an edit after publication.
- `browseTags` switches the sidebar and matrix, swaps axes, selects a
  count, visits a card and verifies that the search and filters survive.
- `portableLibrary` checks locking, folder moves, failed switches, previous
  versions, invalid figure paths and protection against conflicting edits.
- `checkContract` covers incomplete responses, broken references, invalid
  crops and a valid zero-result paper.
- `reviewPaper` checks the read-only projections, separate counts, private
  fields, revision-specific handles and evidence request validation.
- `extractPaper` uses a temporary simulated CLI and a four-page vector PDF.
  It checks page order, privacy, deduplication, cancellation, incomplete
  turns, offline save retries across vocabulary revisions, new terms in
  the next queued request, dropped-file consent, both panel colors,
  a saved correction and navigation to the selected page.
- `reviewerSettings` checks the default, range, invalid preferences,
  saving and cancelling changes in the Codex settings dialog.
- `parallelReviewers` holds three simulated requests open and releases
  them out of order. It checks progress, slot reuse, deduplication,
  vocabulary snapshots and merging concurrent term proposals.
- `reviewerControls` checks the single-reviewer setting, stopping active
  and queued papers, and reducing concurrency after a simulated HTTP 429.
- `reviewerLimits` distinguishes rate limiting from an oversized request.
- `removeFromQueue` removes a waiting paper and interrupts a single
  reviewer while two other papers finish. It also checks idle restoration.
- `restoreRemovedPaper` checks persistent removal, duplicate imports,
  stale retry selections and an offline save after restoration.
- `retryFailedImports` selects a completed paper and retries all failures
  from the dialog. It checks cancellation, one confirmation per batch,
  local reuse of a saved reply, legacy failures and separate resume actions.

The PDF check creates a temporary two-page document, reads its title
and page text, renders a vector figure and checks the displayed colors
before and after jumping to page two in `QPdfView`. It requires no papers
or Codex account. To run the suite without a desktop session, use
`QT_QPA_PLATFORM=offscreen ./build/checks/app/starter-checks`.

## Local review check

Build the application and the test executable first. Run the following
from the project root on macOS. On Linux use the absolute path of the
Linux application executable for `GALLERY_TEST_HELPER`.

```sh
GALLERY_TEST_HELPER="$PWD/build/app/Technique Gallery.app/Contents/MacOS/technique-gallery" \
    ./build/checks/app/starter-checks galleryCommands reviewPaper reviewConnection reviewRevocation
```

`galleryCommands` launches the executable separately for each command.
It checks chat isolation, pairing, a terminal session, tag counts and filters,
one-paper evidence, navigation and revocation without registering an MCP server.

`reviewConnection` needs permission to use local sockets. It skips when
the helper is unspecified or an existing review is advertised. It launches
two copies of the supplied executable with `--mcp` and uses a temporary
window, test library and generated PDF. It checks discovery while closed,
denial, matching codes, competing helpers, stale revisions, selection,
PNG results, PDF text, cropping, stop, a new scope and disconnect. It
also exercises all three tag tools, verifies that one-paper approval
cannot query the library, and checks that tag approval cannot fetch a
paper or evidence. It checks opt-in navigation, blocked dialogs, temporary
recommendations and Back. Search text and personal notes remain local.
`reviewRevocation` checks a second window and an out-of-scope selection.
It delays a PDF render until after stopping and pairing again, then
verifies that neither connection receives the old page.
The test uses a local client and never registers a server in Codex.
Repeat with the executable inside the installed application to check
interoperability. For the optional manual chat, follow the
[Growing Squares walkthrough](codex-review.md#review-growing-squares).

## Live Stage 2 check

The automated tests never call a live model. Follow the
[Stage 2 walkthrough](technique-gallery.md#try-stage-2) separately with
an approved paper and a disposable library. Verify the image connection
test first. Compare vector line work and panel boundaries to the original
pages and check that extraction notes and automatic tags are saved.
Check that the packaged app can read
the development build's edits and that adding a note in the package makes
it visible after a development restart. Keep actual papers, replies and
CLI preferences out of the repository.

## Add a check

1. Choose the suite for the behavior. Add a uniquely named method under
   `private slots:` in its header and implement it in the matching
   `.cpp` file. Use assertions such as
   `QCOMPARE` to compare a result with its expected value.
2. For a new suite, add its source and header to `tests/starter-checks.pro`
   and an instance to the suite list in `tests/main.cpp`. Add application
   classes to `src/gallery.pri` for both targets. Rerun qmake after
   changing either file list.
3. Run the relevant check while developing and run the test executable
   again after the change. Report the commands run and their results when
   handing off the work.

The runner uses one `QApplication` and calls `QTest::qExec` for each suite.
[Qt Test](https://doc.qt.io/qt-6/qttest-index.html)

Keep the test sources and project file in `tests/` and let qmake and Make
write their output to `build/checks/`. [Folder Structure](folder-structure.md)
