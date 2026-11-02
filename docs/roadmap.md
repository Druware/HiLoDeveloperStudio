# HaikuCode roadmap

Milestones are ordered; each lists the work needed to call it done. Checked items are complete. Everything else is unchecked, including items that are in progress. Current honest state (2026-11-02): the first drop builds and runs on one real Haiku machine (R1/beta6 hrev60299, x86_64, gcc 13.3.0) and the core's unit tests pass on macOS and on Haiku (152 tests on both). The M2 editor features were verified on Haiku by screenshot except where marked. Several UI paths are still unverified on Haiku; they are listed unchecked below.

| Milestone | Theme | State |
|---|---|---|
| M0 | Skeleton | Done (verified on Haiku) |
| M1 | Build and Run loop | Done (verified on Haiku) |
| M2 | Source editor | Done (verified on Haiku, except the dark palette) |
| M3 | Project management | Done (verified on Haiku, except Add Files / Remove / Delete Group) |
| M4 | Debugging | Done (verified on Haiku) |
| M5 | Find, Symbols, Source Control | Done (verified on Haiku, except where marked) |
| M6 | Polish and distribution | Planned |

## M0 Skeleton (done, verified on Haiku)

- [x] Repository layout (`src/core`, `src/app`, `src/ui`, `tests`, `examples`, `docs`, `resources`)
- [x] Portable core with unit tests passing on macOS (`make -f Makefile.host test`): 152 tests, 0 failed, Apple clang with `-Wall -Wextra -Werror`; the same 152 tests also pass on Haiku with g++ 13.3.0
- [x] Haiku app skeleton with the four-pane layout, menus and toolbar
- [x] Settings persistence (`B_USER_SETTINGS_DIRECTORY`/`HaikuCode/settings`)
- [x] Open a text file in the editor
- [x] Haiku-API sources syntax-checked against Haiku headers on macOS (`make -f Makefile.host syntax-check HAIKU_HEADERS=...`): all `.cpp` files pass (22 at the time, 46 now)
- Verified on Haiku (2026-11-02): `make` builds the app with zero warnings, the app launches and shows the full window. Other M0 items such as opening a file in the editor are checked because the code exists and syntax-checks; opening and atomically saving a source file in the editor were later exercised on Haiku (see M1).

## M1 Build and Run loop

- [x] Set up a way to build on real Haiku: not a VM; the user has a Haiku machine reachable over SSH (R1/beta6 hrev60299)
- [x] First compile of the app on a real Haiku install: all sources compile with zero warnings (24 object files at the time, 46 in the current tree) and the app links, runs and exercises the build loop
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

The backend is gdb 17.2 (HaikuPorts, `pkgman install gdb`) driven through its machine interface (`gdb --interpreter=mi2 -q --args <product> <args>`, synchronous mode), not Haiku's own Debugger application as first planned. Portable pieces: `GdbMi` (parser), `DebugSession` (backend-agnostic session model), and `ProcessRunner` stdin pipe plus `Interrupt()`/`InterruptChild(pid)`.

- [x] Run under the debugger (Product > Debug, Opt+Cmd+R; builds, launches gdb, sets stored breakpoints, runs; verified on Haiku). Backend is gdb rather than Haiku's Debugger
- [x] Breakpoints navigator (Cmd+7) plus gutter breakpoint tags, persisted in settings across relaunch (verified on Haiku)
- [x] Variables view in the debug area, with Debug navigator stack frames (Cmd+6); frame selection reloads variables and opens the line (verified on Haiku). The Variables pane is a flat list
- [x] Console input: a ">" field sends a line to the program's stdin, for Run and during debugging (verified on Haiku)
- [x] Stepping (Over, Into, Out), Continue and Pause (SIGINT to the inferior pid only; a process-group SIGINT crashed gdb on Haiku), Stop Debugging (verified on Haiku)
- [ ] Expandable variables (structs, pointers)
- [ ] Watchpoints, conditional breakpoints, register and memory views
- [ ] Update a breakpoint moved by editing while a session is running (currently applies from the next session)

## M5 Find, Symbols, Source Control (done, verified on Haiku except where marked)

Verified on Haiku on 2026-11-02 (R1/beta6 hrev60299, by screenshot and command output; `make -j4` built everything with zero warnings). The core gained `ProjectSearch` (7 tests), `SymbolIndex` (13 tests, including real Universal Ctags 6.1 lines) and `GitStatus` (24 tests); 152 tests, 0 failed, on macOS and on Haiku, and all 46 `.cpp` files under `src/` pass the clang syntax check against the Haiku headers.

- [x] Navigators follow Xcode's order and shortcuts: Project (Cmd+1), Source Control (Cmd+2), Symbols (Cmd+3), Find (Cmd+4), Issues (Cmd+5), Debug (Cmd+6), Breakpoints (Cmd+7). The row of selector buttons was first replaced by a `BMenuField` pop-up at the top of the navigator pane, because seven labels do not fit the roughly 200 px pane of the default 1000 px window; on the same day (2026-11-02) the pop-up was replaced by a `BTabView` of seven icon tabs with the navigator's name as tooltip (a click posts the same `kMsgShowNavigator` message as View > Navigators). Verified on Haiku by screenshot: a zero-warning build; at the saved frame and at the default 1000 x 650 frame the seven icons at equal width with Project selected, nothing clipped and the pane no wider than before; scripted switches to Source Control, Symbols, Find and Breakpoints showed the matching tab selected; with the pop-up, the Issues, Breakpoints and Debug navigators were seen to still work after the reorder. **Not exercised:** a real mouse click on a tab, the tooltips, the keyboard focus mark, selecting the Issues and Debug tabs by script (their icons were seen), the Cmd+1 to Cmd+7 keystrokes themselves (the messages they send were exercised), the Debug navigator with a live session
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

- [x] Icon tab strip for the navigator pane: seven flat HVIF glyphs built with `HvifWriter` in the `NavigatorIcons` module (`src/core/NavigatorIcons.{h,cpp}`), round-trip tested on the host (`tests/test_NavigatorIcons.cpp`), previews written by `make -f Makefile.host icon` to `build/host/navigator-<name>.svg`; the icons were seen on Haiku by screenshot, the tooltips and real tab clicks were not exercised
- [ ] Localisation catalogs (`x-vnd.HaikuCode`)
- [ ] HaikuPorts recipe
- [ ] User documentation
- [ ] Help menu content

## Open decisions

| Decision | Current choice | Status |
|---|---|---|
| License | MIT (`LICENSE`) | Provisional |
| Application signature vendor prefix | `application/x-vnd.HaikuCode` | Provisional |
| Adopt `BToolBar` / `BColumnListView` from private headers | Avoided in v0.1 (public API only) | Open |
| Editor engine | Own `BView` versus a Scintilla port | Open (M2) |
| Jam versus make for generated builds | make | Chosen; revisit only if Jam support is requested |
