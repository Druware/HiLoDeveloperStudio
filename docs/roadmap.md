# HaikuCode roadmap

Milestones are ordered; each lists the work needed to call it done. Checked items are complete. Everything else is unchecked, including items that are in progress. Current honest state (2026-11-02): the first drop builds and runs on one real Haiku machine (R1/beta6 hrev60299, x86_64, gcc 13.3.0) and the core's unit tests pass on macOS and on Haiku (201 tests on both), all 66 sources (64 C++ and the 2 C files of the vendored md4c) build on Haiku with zero warnings, and unit-test targets with a Tests navigator work on Haiku (M7). The M2 editor features were verified on Haiku by screenshot except where marked. Markdown tabs with a live preview (M7) and the Debug area's icon buttons (M6) were verified on Haiku by screenshot on the same day, except where marked. Several UI paths are still unverified on Haiku; they are listed unchecked below.

| Milestone | Theme | State |
|---|---|---|
| M0 | Skeleton | Done (verified on Haiku) |
| M1 | Build and Run loop | Done (verified on Haiku) |
| M2 | Source editor | Done (verified on Haiku, except the dark palette) |
| M3 | Project management | Done (verified on Haiku, except Add Files / Remove / Delete Group) |
| M4 | Debugging | Done (verified on Haiku) |
| M5 | Find, Symbols, Source Control | Done (verified on Haiku, except where marked) |
| M6 | Polish and distribution | In progress: UI polish verified on Haiku except where marked; localisation, packaging, documentation and the Help menu planned in `docs/m6-plan.md` |
| M7 | Tests and Markdown | Done (unit-test targets and Markdown tabs verified on Haiku, except where marked) |

## M0 Skeleton (done, verified on Haiku)

- [x] Repository layout (`src/core`, `src/app`, `src/ui`, `tests`, `examples`, `docs`, `resources`)
- [x] Portable core with unit tests passing on macOS (`make -f Makefile.host test`): 201 tests now, 0 failed, Apple clang with `-Wall -Wextra -Werror` (152 when M0 was done); the same 201 tests also pass on Haiku with g++ 13.3.0
- [x] Haiku app skeleton with the four-pane layout, menus and toolbar
- [x] Settings persistence (`B_USER_SETTINGS_DIRECTORY`/`HaikuCode/settings`)
- [x] Open a text file in the editor
- [x] Haiku-API sources syntax-checked against Haiku headers on macOS (`make -f Makefile.host syntax-check HAIKU_HEADERS=...`): all `.cpp` files pass (22 at the time, 64 now, including the vendored Markdown kit and preview)
- Verified on Haiku (2026-11-02): `make` builds the app with zero warnings, the app launches and shows the full window. Other M0 items such as opening a file in the editor are checked because the code exists and syntax-checks; opening and atomically saving a source file in the editor were later exercised on Haiku (see M1).

## M1 Build and Run loop

- [x] Set up a way to build on real Haiku: not a VM; the user has a Haiku machine reachable over SSH (R1/beta6 hrev60299)
- [x] First compile of the app on a real Haiku install: all sources compile with zero warnings (24 object files at the time, 66 sources in the current tree) and the app links, runs and exercises the build loop
- [x] Real-build finding: `-llocale` does not exist (the Locale Kit is in libbe), and `BFilePanel` needs `-ltracker`; link is `-lbe -llocalestub -ltracker -lstdc++ -lsupc++`
- [x] Real-run finding: the window was sized by its content; fixed with explicit minimum and maximum sizes on the panes, text views, lists, selector buttons and the scheme field
- [x] Open a `.hcproj` and show the project navigator tree
- [x] Scheme pop-up in the toolbar
- [x] Product > Build, Clean, Run, Stop through the generated Makefile and `make`
- [x] Console streaming of build and run output (`BuildRunner`, `kMsgBuildOutput`, `kMsgBuildFinished`)
- [x] Issues navigator filled from `DiagnosticParser`
- [x] Click an issue to open the file at the line (verified on Haiku: the file opens and that line becomes the current line)
- [x] Activity text ("Ready", "Building ...", "Build Succeeded", "Build Failed (N errors)")
- [x] `HaikuCode.hcproj` dogfooding: HaikuCode builds itself from its own project file (verified on Haiku: all 28 sources built with g++ in about 25 seconds, resources attached, and the self-built binary launched and ran as the IDE; the round-trip, validation and drift tests also pass)
- [x] Build and run `examples/HelloHaiku` end to end
- [x] Verify on Haiku: saving a file from the editor, pane toggles, Find placeholder, window-size persistence, drag and drop (all verified by screenshot; the drop was a `B_SIMPLE_DATA` message with an `entry_ref`, not a real Tracker drag)
- [x] SIGKILL escalation when a stopped process ignores SIGTERM (verified on Haiku: after 3 seconds the IDE logs "Process ignored SIGTERM; killed."; `ProcessRunner::KillHard()` has two unit tests; quitting also escalates, not separately exercised)
- [x] Atomic save in the editor: temporary file in the same directory, permissions and all BFS attributes copied, then rename (verified on Haiku: `BEOS:TYPE` survived, no temporary file left)

## M2 Source editor (done, verified on Haiku except the dark palette)

- [x] Gutter with right-aligned line numbers (verified on Haiku: stays aligned, widens from 3 to 4 digits at 1000 lines). Done as a `GutterView` beside the `BTextView`, not as a fully custom editor view
- [x] Current-line highlight (verified on Haiku: translucent tint follows the caret)
- [x] C/C++ syntax highlighting (verified on Haiku): portable scanner `SyntaxHighlighter` in `src/core`, colours in `SyntaxTheme`, applied as `BTextView` style runs and updated incrementally on edits
- [x] Dark-theme palette, chosen when the document background is dark (implemented, **unverified on Haiku**: the machine uses the light theme)
- [x] Raw string literals in the highlighter (unit-tested; not exercised on Haiku)
- [x] Inline issue annotations, as in Xcode (verified on Haiku for errors; warning and note colours not seen)
- [x] Multiple editor tabs (verified on Haiku; the modified marker in tab labels is implemented but not exercised)
- [x] Jump bar with symbols via the portable `SymbolScanner` (verified on Haiku; best-effort heuristic, known gaps listed in `README.md`)
- [x] Find in file: Find bar with Find Next/Previous, Use Selection for Find, Match case, wrap-around (verified on Haiku with a single match; multi-match Next/Previous not exercised)

## M3 Project management (done, verified on Haiku except where marked)

- [x] New Project assistant with templates: Haiku Application, Command-Line Tool, Shared Library, Static Library (File > New Project..., Shift+Cmd+N; verified on Haiku: created `Dem`, built and ran it. Templates are in the portable core, `CreateProjectFromTemplate`; host tests create every kind, validate it, dry-run its Makefile, and build and run the tool and build the static library)
- [x] Add and remove files and groups: New Group and New File verified on Haiku (group "Extras" and `src/Extra.cpp` added to the project file and target, saved canonically, opened in a tab). Add Files to Project (inside the project directory only), Remove from Project (reference only) and Delete Group (empty groups only) are implemented on the same path but **not exercised on Haiku**. Core helpers are in `ProjectEdit`
- [x] Target membership in the Inspector (verified on Haiku: a checkbox per target; toggling off removed the `source` line and toggling on restored it, exercised through the checkbox's message)
- [x] Build Settings editor, Xcode-style, per configuration (verified on Haiku: `setting Debug OPTIMIZE 1` and `setting DEFINES DEMO=1` written into the target block, editor refreshed)
- [x] `.rdef` editing: opens in a tab with syntax highlighting (`SourceLanguage::Rdef`); verified on Haiku
- [x] Vector icon for HaikuCode itself (`resources/HaikuCode.rdef`): HVIF produced by `HvifWriter`/`HaikuCodeIcon` (Haiku-style toolbox icon with gradients, curves, strokes and LOD; 652 bytes), regenerated with `make -f Makefile.host icon`; `rc` accepted it and the icon shows in Tracker and Icon-O-Matic
- [x] Run generated builds with `make -j<cores>` (implemented with `sysconf(_SC_NPROCESSORS_ONLN)`; the speed-up was not measured)

## M4 Debugging (done, verified on Haiku)

The backend is gdb 17.2 (HaikuPorts, `pkgman install gdb`) driven through its machine interface (`gdb --interpreter=mi2 -q --args <product> <args>`, synchronous mode), not Haiku's own Debugger application as first planned. Portable pieces: `GdbMi` (parser), `DebugSession` (backend-agnostic session model), and `ProcessRunner` stdin pipe plus `Interrupt()`/`InterruptChild(pid)`. Cmd+6 and Cmd+7 below are the shortcuts of the day M4 was verified; the Tests navigator has since taken Cmd+6, so Debug is Cmd+7 and Breakpoints Cmd+8 (see M5 and M7).

- [x] Run under the debugger (Product > Debug, Opt+Cmd+R; builds, launches gdb, sets stored breakpoints, runs; verified on Haiku). Backend is gdb rather than Haiku's Debugger
- [x] Breakpoints navigator (Cmd+7 then, Cmd+8 now) plus gutter breakpoint tags, persisted in settings across relaunch (verified on Haiku)
- [x] Variables view in the debug area, with Debug navigator stack frames (Cmd+6 then, Cmd+7 now); frame selection reloads variables and opens the line (verified on Haiku). The Variables pane is a flat list
- [x] Console input: a ">" field sends a line to the program's stdin, for Run and during debugging (verified on Haiku)
- [x] Stepping (Over, Into, Out), Continue and Pause (SIGINT to the inferior pid only; a process-group SIGINT crashed gdb on Haiku), Stop Debugging (verified on Haiku)
- [ ] Expandable variables (structs, pointers)
- [ ] Watchpoints, conditional breakpoints, register and memory views
- [ ] Update a breakpoint moved by editing while a session is running (currently applies from the next session)

## M5 Find, Symbols, Source Control (done, verified on Haiku except where marked)

Verified on Haiku on 2026-11-02 (R1/beta6 hrev60299, by screenshot and command output; `make -j4` built everything with zero warnings). The core gained `ProjectSearch` (7 tests), `SymbolIndex` (13 tests, including real Universal Ctags 6.1 lines) and `GitStatus` (24 tests); 152 tests, 0 failed, on macOS and on Haiku (201 now, with M6 and M7), and all `.cpp` files under `src/` pass the clang syntax check against the Haiku headers.

- [x] Navigators follow Xcode's order and shortcuts: Project (Cmd+1), Source Control (Cmd+2), Symbols (Cmd+3), Find (Cmd+4), Issues (Cmd+5), Tests (Cmd+6), Debug (Cmd+7), Breakpoints (Cmd+8). M5 was done and verified with seven navigators, Debug at Cmd+6 and Breakpoints at Cmd+7; the Tests navigator (M7) was inserted at Cmd+6 later the same day, which moved the other two. The row of selector buttons was first replaced by a `BMenuField` pop-up at the top of the navigator pane, because seven labels do not fit the roughly 200 px pane of the default 1000 px window; on the same day (2026-11-02) the pop-up was replaced by a `BTabView` of seven icon tabs with the navigator's name as tooltip (a click posts the same `kMsgShowNavigator` message as View > Navigators). Verified on Haiku by screenshot: a zero-warning build; at the saved frame and at the default 1000 x 650 frame the seven icons at equal width with Project selected, nothing clipped and the pane no wider than before; scripted switches to Source Control, Symbols, Find and Breakpoints showed the matching tab selected; with the pop-up, the Issues, Breakpoints and Debug navigators were seen to still work after the reorder. **Not exercised:** a real mouse click on a tab, the tooltips, the keyboard focus mark, selecting the Issues and Debug tabs by script (their icons were seen), the Cmd+1 to Cmd+8 keystrokes themselves (the messages they send were exercised), the eight-icon strip at the default frame (the checks above were made with seven tabs), the Debug navigator with a live session
- [x] Find navigator: project-wide find and replace (`ProjectSearch` in the core): plain text, no regular expressions; "Match case" off folds ASCII letters only, so results agree with the editor's Replace All; files open in the editor are searched from the editor's text, so unsaved edits are found; results are grouped per file with "line: excerpt" children, and selecting a match opens the file with exactly the match selected. Find > Find in Project... (Shift+Cmd+F) shows the navigator and seeds the field from a single-line selection. Verified on Haiku: "7 matches in 4 files" for the same query as grep, per-file counts, ascending line order, selecting a match opens the file with the match selected, and Find in Project is in the Find menu. **Not exercised:** Match case on, the Shift+Cmd+F keystroke, opening the Find menu by mouse
- [x] Replace All: re-searches, then the window opens each affected file in a tab and replaces there, so the edits stay unsaved until Save or Save All. Verified on Haiku on a copy of `examples/HelloHaiku` ("Hello" to "Howdy": "Replaced 3 occurrences in 1 files.", the file opened as a modified tab, Save All wrote it, grep confirmed)
- [x] Symbols navigator: project-wide index from `ctags -n --fields=+nK --sort=no -f - <C/C++ files>` run on a worker thread and parsed by `SymbolIndex`; scoped names, a Filter field, selecting a symbol opens its line; rebuilt on project open, after every successful save and after every project edit. Without ctags (exit code 127) it falls back to the built-in `SymbolScanner` outline, says so in the view and logs the `pkgman install ctags` hint once per project. Verified on Haiku: the fallback and the hint, and with ctags 6.1.0 from HaikuPorts (Universal Ctags; 1856 symbols for HaikuCode's own project, names such as `MainWindow::_Log — function, MainWindow.cpp:880`, filtering, selecting a symbol opens the line). The anonymous-entry fix (ctags' `__anon...` enums, structs, unions and lambdas are dropped) was found and verified there. **Not exercised:** ctags failing with an exit code other than 127. The availability question this item used to carry is settled: HaikuPorts ships `ctags` 6.1.0; libclang was not tried
- [x] Source Control navigator (git through the command line, `GitStatus` in the core): branch, changed files with badges, commit of the selected files. Verified on Haiku on a scratch repository: "Branch: master", `M  src/app/main.cpp` and `?  m5-notes.txt`; Commit of both with a message put git's output in the console, emptied the list, cleared the field, and `git show --stat HEAD` listed both files; the list's invocation path opened a file; a non-repository project shows "Not a git repository". **Not exercised:** a physical double-click, commit failure paths (missing `user.name`, a commit of only deleted files)
- [ ] Find: regular expressions and a whole-word option
- [ ] Find: replace a subset of the matches (Replace All replaces every match)
- [ ] Symbols: update the index without rescanning the whole project on every save, and list prototypes and declarations (ctags' default kinds omit them)
- [ ] Source Control: a diff view, and pull, push, branch and discard
- [x] Project navigator order: files and subgroups of each group used to be listed in reverse order (`BOutlineListView::AddUnder` inserts right after the superitem; a pre-existing issue noticed during M5). `ProjectNavigatorView::_AddGroup` now adds the subgroups and then the files, last to first, so every group shows its files in project order followed by its subgroups in project order. Verified on Haiku (2026-11-02, by screenshot) with `HaikuCode.hcproj`: the groups read App, Core, UI, Resources, Tests, Documentation, the files inside App and Core follow the `.hcproj` order, Documentation lists architecture.md, project-file-format.md, roadmap.md, LICENSE, and invoking the `Messages.h` item still opened that file

## M6 Polish and distribution

State on 2026-11-02: the UI polish items below were checked on Haiku (R1/beta6 hrev60299) by screenshot and pixel measurement except where marked; localisation, the HaikuPorts recipe, user documentation and the Help menu have not been started; they are planned in `docs/m6-plan.md`.

- [x] Icon tab strip for the navigator pane: seven flat HVIF glyphs built with `HvifWriter` in the `NavigatorIcons` module (`src/core/NavigatorIcons.{h,cpp}`), round-trip tested on the host (`tests/test_NavigatorIcons.cpp`), previews written by `make -f Makefile.host icon` to `build/host/navigator-<name>.svg`; the icons were seen on Haiku by screenshot, the tooltips and real tab clicks were not exercised. An eighth glyph (Tests) was added with the Tests navigator (M7)
- [x] Editor tab close boxes: a small "x" at the right end of every editor tab and of the project editor tab, dimmer on inactive tabs; a click closes the tab like File > Close File, saving a modified document first (`DocumentTab` in `src/ui`). Verified on Haiku by screenshot and with the close message; a physical click was not exercised
- [x] Tracker file icons in the Project and Find navigators (`FileIcons`): by MIME type, cached once per type; groups show the folder icon and the root the `.hcproj` file's icon; on Haiku headers and sources share one type and so one icon; the icons do not overlap the outline latches. Verified on Haiku by screenshot
- [x] Toolbar icon buttons: Run, Stop and a new Debug button as square icon buttons as tall as the scheme pop-up (24 px at 12 pt), and Navigator, Debug Area and Inspector as icon toggle buttons drawn pressed for the visible panes (`src/core/ToolBarIcons`, `src/ui/IconButtons`). Verified on Haiku by screenshot and pixel measurement; `BSplitView::IsItemCollapsed()` answers from the last layout pass, so the window reads the layout item's visibility instead (found and fixed during the check). **Not exercised:** the tooltips, a real mouse click
- [ ] Toolbar: resync a pane button when a pane is collapsed by dragging its splitter (it resyncs only at the next toggle) (plan: a `BSplitView` subclass that reports `MouseUp`; `docs/m6-plan.md`, P1)
- [x] Editor and console left edge: text sat 3 px left of the view and clipped its first character until a GoToLine, and the console hopped 3 px after appends; fixed (`ScrollTo(B_ORIGIN)` after `SetWordWrap(false)`, explicit two-step `SetInsets`) and verified on Haiku by pixel measurement: column 0 sits 3 px inside the view in both, after selections, builds, Clear and resizes
- [x] Debug area icon buttons: Continue, Pause, Step Over, Step Into, Step Out and Clear as icon buttons with tooltips, the toolbar's height (shared `IconButtons` helpers, six new glyphs in `ToolBarIcons`, round-trip tested on the host). Verified on Haiku by screenshot and `hey`: Run, Clear and an enabled Continue measure 26 x 26 px (24 px frame plus bevel) at the default frame, the same as the toolbar's buttons; the order is Continue, Pause, Step Over, Step Into, Step Out, then Clear at the right; idle, only Clear is enabled; while a program runs only Pause and Clear; after Pause Continue and the steps are enabled and Pause disabled; Clear emptied a 30 KB console (sent as its own message); Stop Debugging returned to Ready with no gdb or inferior left. **Not exercised:** the tooltips, physical clicks, stepping or continuing from the row
- [ ] Localisation: fix `APP_MIME_SIG` in the `Makefile` to the bare `x-vnd.Druware-HaikuCode` form the makefile-engine's catalog targets expect, then generate and commit `locales/en.catkeys` with `make catkeys` on Haiku (`docs/m6-plan.md`, L)
- [ ] Localisation: a host test that fails when `locales/en.catkeys` and the `B_TRANSLATE*` calls in `src/` disagree (`docs/m6-plan.md`, L)
- [ ] Localisation: a second language catalog as proof, loaded on Haiku through `make bindcatalogs` or `catalogsinstall` (`docs/m6-plan.md`, L)
- [ ] Plural strings: replace "%count% ... files" style messages (the "1 files" cases) with `BStringFormat` plural patterns or reworded messages (`docs/m6-plan.md`, P8)
- [ ] HaikuPorts recipe: `haikucode-<version>.recipe` with the licence names, a release build (`make DEBUGGER= OPTIMIZE=FULL`, the `Makefile` builds `-O0 -g` by default), `make bindcatalogs`, `addAppDeskbarSymlink`, installed licence files; built locally with `haikuporter` and installed from the `.hpkg` (blocked by the licence, signature, version and public-repository decisions; `docs/m6-plan.md`, R)
- [ ] User documentation: `docs/user-guide.md` by task (project, edit, build and run, debug, find, symbols, source control, tests, Markdown) with figures from `docs/screenshots/` and four more to capture (`docs/m6-plan.md`, G)
- [ ] Help menu content: enable "HaikuCode Help" and open the installed user guide in a Markdown tab; update the About text for the licence decision (`docs/m6-plan.md`, H)
- [ ] Verify on Haiku by real pointer: tooltips and clicks on the toolbar, Debug area, navigator tabs and tab close boxes (`docs/m6-plan.md`, P2)
- [ ] Editor: reload files changed on disk and warn before overwriting one, starting with a modification-time check on window activation (`docs/m6-plan.md`, P3; the M7 item below is the same work)
- [ ] Markdown: preview-only mode and scroll sync (`docs/m6-plan.md`, P4 and P5; the M7 item below is the same work), setext headings in the colouring and jump bar (P6), the vendored table padding (P7, needs the decision below)
- [ ] Tests: verify the ERROR path with a crashing test, a target that fails to build, queued targets, the Release configuration and the SIGKILL escalation on Haiku, with an example project (`docs/m6-plan.md`, P9; the M7 item below is the same work)
- [ ] Verify on Haiku the unexercised Project navigator and Find paths (Add Files, Remove from Project, Delete Group, Match case on, multi-match Next/Previous, the Shift+Cmd+F keystroke) (`docs/m6-plan.md`, P10)
- [ ] Verify the dark palette on Haiku, including the icons on a dark panel (`docs/m6-plan.md`, P11)
- [ ] One consolidated Haiku verification session with the release build before packaging (`docs/m6-plan.md`, V)

Detail, sizes (about 10 to 14 focused days in all), risks, the order of work and the decisions only the user can make are in `docs/m6-plan.md`.

## M7 Tests and Markdown

Kept apart from M6 because these are features, not polish: unit-test targets and the Tests navigator are done and verified on Haiku except where marked, and Markdown support is verified on Haiku by screenshot except where marked. Both were built on 2026-11-02.

- [x] `unit-test` target type: a command-line tool linked with cppunit (HaikuPorts `cppunit_devel`, 1.14.0 on the box), documented in `docs/project-file-format.md`, treated like a tool by the Makefile generator, offered in the project editor's Type pop-up
- [x] File > New Unit Test Target... (`CreateUnitTestTarget` in `ProjectTemplates`): writes `tests/<Name>/<Name>Test.h`, `<Name>Test.cpp` and a HaikuCode-generated `TestRunner.cpp`, adds the target with `library cppunit` and a Tests group. In the style of Haiku's own unit tests (`TestCase` subclasses with `suite()` and `addonTestFunc()`). The generated target built and ran at the first try on Haiku
- [x] Runner protocol and `TestOutput` parser in the core: `--list`, run by full name or suite prefix, `<name>: OK|FAILED|ERROR (<n> us)`, `  file:line: message` details, `Ran N tests, P passed, F failed, E errors`, exit 0/1/2; 9 host tests on fixed samples
- [x] Tests navigator (eighth, Cmd+6, diamond-with-check glyph): target, suites, tests with status marks (grey ring, amber, green, red), failure lines that open the file at the line on double-click, a status line and a Run button (selected target, suite or test, or all). Verified on Haiku: discovery, passing and failing runs, suite and single-test runs, the double-click opening the failing assertion (`KitTestsTest.cpp:36`), Stop during the build and during the run, closing the project during a run
- [x] Product > Test (Cmd+U): builds each unit-test target through the normal build path with a transient scheme and the active scheme's configuration, runs it on the navigator's own worker, logs failures and the summary to the console, activity text "Tests Passed" or "Tests Failed (N)". A run whose name matched no test used to be reported as passed (the runner exits 2 after a clean summary); it now requires exit code 0 (found and fixed on Haiku)
- [x] Markdown kit and preview from Markedly, vendored byte for byte under `third_party/markedly` with Markedly's licence (GPLv3 or commercial; `docs/licensing.md`, `third_party/markedly/PROVENANCE.md`): CommonMark 0.31.2 plus GFM tables, strikethrough, task lists and autolinks through md4c 0.6.0 (no footnotes, front matter or math), 16 conformance fixtures and 24 ported tests on the host. Builds on Haiku with zero warnings, vendored C and C++ included
- [x] Markdown editing (verified on Haiku by screenshot): `SourceLanguage::Markdown` colouring (headings, markers, emphasis, code spans and fenced blocks that span lines, links), headings in the jump bar, `.md` and `.markdown` tabs that show the wrapping editor (no gutter) beside the live preview (re-rendered 400 ms after typing pauses), View > Hide/Show Markdown Preview (Shift+Cmd+P) remembered in the settings, `MarkdownPreviewView` (BOM and CR normalisation, the previous preview kept on a parse failure, a placeholder over 2 MB), wrap-safe line navigation for all tabs (`OffsetOfLine`, `LogicalLineAt`). Verified on Haiku with `README.md` and `main.cpp`: the wrapped editor beside the preview (no gutter, no horizontal scroll bar), the colouring, heading sizes H1 to H4, lists, code, links, tables as monospace text and a block-quote bar in the preview; an inserted `# Inserted heading` marked the tab modified and the preview showed the new H1 about 1.5 s later; Hide/Show Markdown Preview (sent as its message) hid and re-rendered the preview and the setting persisted across quit and relaunch; `main.cpp` unchanged (gutter, no wrap, C++ colours); the 3 px fix holds in both kinds of tab; Find in Project selected exactly the matched bytes inside a long wrapped line; the symbol pop-up listed all 10 `README.md` headings, indented by level, and followed the caret after GoToLine. Also checked on the host by unit tests. **Not exercised:** tooltips, physical clicks, the Shift+Cmd+P keystroke, the dark theme, a file over 2 MB (the placeholder), link clicks in the preview
- [ ] Markdown: the vendored preview pads each table column to its widest cell, so a table with very long cells renders as many wrapped rule lines before the text (nothing is lost); this is Markedly's code and is left unchanged
- [ ] Markdown: the current-line tint of a wrapped line covers only the visual row with the caret, not the whole logical line
- [ ] Editor: reload files changed on disk (a known gap)
- [ ] Markdown: a preview-only mode, and scroll sync between editor and preview
- [ ] Markdown: setext headings in the colouring and the jump bar (they are not coloured or listed; the preview renders them)
- [ ] Markdown: load images in the preview (they show as `[Image: alt]`); open links other than http, https and mailto; a code-block background and inline images would need more than a styled `BTextView`
- [ ] Tests: verify a crashing test (the ERROR path), a target that fails to build, several unit-test targets queued, the Release configuration and the SIGKILL escalation on Haiku
- [ ] Tests: run several unit-test targets or runner processes concurrently (one runner process runs at a time)
- [ ] Licensing: decide the licence of HaikuCode and Markedly, or how the combined binary is to be distributed (see Open decisions)

## Open decisions

| Decision | Current choice | Status |
|---|---|---|
| License | MIT (`LICENSE`) for HaikuCode's own sources | Provisional |
| Licence of the vendored Markedly code and of binaries that contain it | `third_party/markedly` keeps Markedly's licence (GPLv3 or commercial, Druware Software Designs) and was not relabelled, because the long-term licensing of the two Druware projects is undecided; a binary built from the tree combines MIT and GPLv3-or-commercial code and cannot be distributed under MIT terms alone | Open; see `docs/licensing.md`; the options (GPLv3 for the binary, relicensing either project, shipping without the preview, a commercial agreement) are in `docs/m6-plan.md` D1; blocks the recipe and any distributed binary |
| Application signature vendor prefix | `application/x-vnd.Druware-HaikuCode`, the `x-vnd.<author>-<project>` form the makefile-engine documentation recommends (replaces the earlier `application/x-vnd.HaikuCode`). It must not change after the first release (`docs/m6-plan.md` D2); chosen before the catalogs are generated. The change was verified on Haiku on 2026-11-02: `make -j4` builds with zero warnings and `rc` accepts the rdef, `catattr BEOS:APP_SIG` on the binary prints `application/x-vnd.Druware-HaikuCode`, the app launches with the dogfood project, `roster` lists it with the new signature, `hey HaikuCode` (by name) and `hey application/x-vnd.Druware-HaikuCode` (by signature) both answer, and the saved settings (stored under the directory name `HaikuCode`, which the signature does not affect) load; `listres`, the Deskbar icon and the catalogs (none exist yet) were not re-checked | Chosen (2026-11-02) |
| Adopt `BToolBar` / `BColumnListView` from private headers | Avoided in v0.1 (public API only) | Open |
| Editor engine | Own `BView` versus a Scintilla port | Open (M2) |
| Jam versus make for generated builds | make | Chosen; revisit only if Jam support is requested |
| Version number of the first release | `app_version` in `resources/HaikuCode.rdef` is 0.1.0 with `B_APPV_DEVELOPMENT`; the recipe version and the rdef must agree (`docs/m6-plan.md` D3) | Open |
| Public or private repository | Private (`Druware/HaikuCode`); HaikuPorts needs a public source archive (`docs/m6-plan.md` D4) | Open; blocks the recipe |
| Name of the first release | Unnamed (`docs/m6-plan.md` D5) | Open |
| Package scope of the first recipe | `x86_64` only; `gdb`, `ctags` and `git` as `RECOMMENDS`, `make`/`gcc`/`g++`/`ar` as `REQUIRES`; which languages besides English (`docs/m6-plan.md` D6) | Open |
| Which M6 items must be in the first release | Proposed must-haves: localisation, user guide, Help menu, recipe; the editor reload, Markdown preview-only and scroll sync, and the vendored table fix may follow (`docs/m6-plan.md` D7) | Open |
| The vendored preview's table padding | Left as is; options: fix it in Markedly and re-vendor, or a recorded local edit in `PROVENANCE.md` (`docs/m6-plan.md` D8) | Open |
