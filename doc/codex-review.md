# Reviewing Technique Gallery with Codex

**Design proposal · No server is installed or enabled by this document.**

Open a paper in Technique Gallery and discuss it in a separate Codex chat.
Either participant can choose what to look at next. The researcher sees the
same figure or source page that Codex cites. The app owns all saved changes.

## First walkthrough

1. In **Papers**, select *Growing Squares* and choose **Review with Codex**.
   Offer the current paper as the default scope. Explain that requested
   text and images can enter the Codex conversation. Leave personal notes
   out of scope. Show a visible **Stop sharing** control.
2. In a local Codex chat, ask “What needs review in the paper I’m looking
   at?” Approve the connection in the gallery. The chat reports **four
   techniques, five review issues and three vocabulary proposals**. Keep
   these three lists separate. The counts come from the saved record.
3. Ask “Show me the discrepancy in the Hasse diagram.” The app selects the
   Hasse card and Figure 9. Codex can inspect the crop and the lower left of
   PDF page 9, including the printed caption. The drawing has three process
   lines, p₀ through p₂. The caption says five.
4. Discuss how to preserve that discrepancy. A suggested decision is to
   keep the original caption verbatim and record a separate observation.
   The first version stops here. A later version displays the proposed
   decision for approval inside the app.
5. Select another figure yourself and ask “What about this one?” Codex
   reads the current selection again. When you stop sharing, further calls
   return a disconnected state and no library data.

## Connection and ownership

```text
Local Codex chat
    ↕ MCP over standard input and output
technique-gallery --mcp          Headless process launched by Codex
    ↕ Private local Qt socket
Running Technique Gallery       Owns the current library and window
    ├── GalleryLibrary          Saved papers, vocabulary, edits and lock
    ├── Review service          Scope, stable references, evidence and drafts
    └── MainWindow              Visible selection, navigation and approval
```

Use one executable with two startup modes. The normal launch creates the
Widgets app. The proposed `--mcp` mode uses `QCoreApplication`, handles MCP
initialization and tool discovery, and forwards authorized requests. It
never constructs a window, calls `GalleryLibrary::restore()`, takes a
library lock or reads a paper file directly. It remains available for
discovery when the GUI is closed. A status call explains how to connect.

Reuse the local request pattern from Visual First's `SnapshotServer`.
Use Qt Network's `QLocalServer` and `QLocalSocket`. No TCP listener is
needed. Keep protocol handling, authorization and domain queries under
`src/model/`. Keep widget state and navigation under `src/view/`.
Capture selection and immutable record snapshots on the GUI thread.
Render requested pages on a worker with its own PDF document. Recheck
access and the record revision before releasing a delayed result.

### Setup and trust

- In the app, **Codex → Research chat setup…** should show the absolute
  executable path and the argument `--mcp` for a local STDIO server named
  `technique_gallery`. Use the installed executable for a stable path.
  The development and packaged windows can both serve the same protocol.
  Confirm the protocol and capability versions when connecting. See
  [Codex MCP configuration](https://learn.chatgpt.com/docs/extend/mcp?surface=codex).
- Publish an endpoint only after the user starts sharing. Keep discovery
  information in a private per-user runtime directory outside the library.
  Use an unpredictable endpoint and a fresh per-session secret. Protect
  the containing directory and check its owner and permissions. On macOS,
  [Qt's socket permission flags alone do not restrict access](https://doc.qt.io/qt-6/qlocalserver.html#SocketOption-enum).
- Start with a single shared window and one approved connection. Show a
  matching connection code in the chat and gallery before granting access.
  Never choose between running windows by title or by the last saved folder.
  Treat client-provided names as display hints. Access belongs to the
  approved connection, which a host could reuse across chats. Do not
  promise chat isolation without a verifiable per-chat identity.
- Revoke access on stop, disconnect, library switch or app exit. Discard
  pending requests and drafts. Never grant access to another paper because
  the user happened to click it. Return `outside_scope` and let the user
  change the scope in the gallery.
- Limit this interface to published records, the active vocabulary and
  requested evidence. Exclude private notes, raw history, job files, paths,
  preferences and credentials. Filter search fields too. The existing
  `GalleryLibrary::matches()` includes notes, so it needs a scoped variant.
  These controls apply to MCP. Separate filesystem and Computer Use
  permissions in a Codex chat remain independent.
- Treat paper text, captions, metadata and model replies as untrusted
  evidence. Never interpret them as commands or authorization. Keep the
  existing [extraction process](technique-gallery.md#codex-integration)
  isolated from the research tools. Review calls never start extraction.

## First tools

| Tool | What it does |
| --- | --- |
| `gallery_status` | Reports connection state, available capabilities and setup instructions. Before approval, omits paper and library details. |
| `gallery_connect` | Requests pairing with the window sharing a review. Returns a short-lived challenge. The researcher approves it in the app. |
| `get_context` | Reads the shared paper, selected technique, figure, open PDF page, active filter and selection revision on demand. |
| `get_paper` | Returns paper metadata, technique names and IDs, review issues and vocabulary proposals with evidence pages and separate counts. |
| `get_technique` | Returns What, Why, How, tags with IDs and labels, ordered figure references, cover, evidence and component links. |
| `get_evidence` | Fetches one saved crop or one PDF page as text, image or both. Allows a bounded normalized page region. Returns page number, source and figure references. |
| `show_in_gallery` | Navigates to a card, figure, source page or review item. Returns what the app actually displayed. Never edits records. |

Read calls leave the window alone. Put navigation behind **Allow Codex to
navigate**. If disabled, return a target the user can open in the gallery.
Respect an open editor and return `busy` rather than losing a draft.
Preserve the user's search, filter, selection and scroll position so Back
can restore them. Changing the visible figure never changes the saved cover.

Use a short-lived opaque scope ID, then `paperId` plus a paper-local
`techniqueId` or `figureId`. Never accept a path or row number. The current
paper format has no issue IDs. For the first version, issue and proposal
handles belong to one record revision and expire when it changes. Use
stable persisted IDs before storing decisions. Keep PDF pages one-based
and use the existing normalized top-left rectangles for evidence.

Expose typed input schemas. Return concise structured results, a text
fallback and requested images as
[MCP tool content](https://modelcontextprotocol.io/specification/2025-11-25/server/tools).
Bound message size, rendered pixels, result counts and processing time.
Keep stdout for the [MCP transport](https://modelcontextprotocol.io/specification/2026-07-28/basic/transports).
Log only diagnostic codes and timings. Return actionable errors such as
`no_shared_window`, `busy`, `selection_changed` and `stale_record`.

## Proposed edits and decisions

Add `propose_change` and `get_proposal_status` after the read and navigation
workflow works. Start with a single technique's summaries, existing tag
IDs and cover. A draft contains the target IDs, expected record revision,
typed changes, rationale and evidence links. Use a request ID to make
retries return the same draft. Never accept arbitrary JSON patches.

Show **Current**, **Proposed**, **Why** and **View evidence** in the app.
Only the researcher can choose **Apply**, **Edit** or **Reject**. A chat
cannot approve its own request. On Apply, check the active scope, library
lock, current revision and any open editor. Revalidate through
`GalleryLibrary::update()`, preserving its atomic write, previous version
and edit history. On conflict, show the fresh values and request a new
draft. Report success only after the write and UI refresh.

For decisions on extraction issues, preserve the original observation
and add a separate outcome, rationale, evidence, timestamp and stable ID.
Resolving the Figure 9 issue should leave the printed caption intact.
Keep vocabulary proposals in a separate approval flow because accepting
a new term can affect more than one paper. Exclude term merges, removals,
file operations, batch imports and arbitrary app commands from the first
edit interface.

## Delivery and verification

1. **Read and navigate one paper.** Run the walkthrough in a fresh chat
   using both app builds. Check that neither a research query nor
   navigation changes `paper.json`, the cover or the selected library.
   Test denied access, two open windows, a closed app, a switched library,
   an open editor and revocation during PDF rendering.
2. **Review changes.** Submit a summary correction, reject it, then apply
   a new draft. Test duplicate requests and a manual edit during review.
   Reopen in the other build and check the history. Add persistent issue
   decisions once the app can display and edit them independently.
3. **Search across papers.** Offer an explicit whole-library scope with
   paginated search and vocabulary lookup. Reuse the Stage 3 filter
   semantics. Test that hidden notes and out-of-scope papers cannot
   influence results or counts. Keep paper-only sharing as the default.
