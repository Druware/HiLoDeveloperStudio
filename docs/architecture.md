# HaikuCode architecture

HaikuCode is a native IDE for Haiku OS, written in C++17 against the public Haiku API (no Qt), modeled on the ideas and workflow of Apple's Xcode. This document describes the intended design. Status legend used throughout: **in progress** = implemented for milestone M0 and partly verified (see below), not yet complete or not yet fully verified on Haiku; **planned** = not started. Verified so far: on 2026-11-02, on one Haiku R1/beta6 machine (hrev60299, x86_64, gcc 13.3.0), `make` builds all 41 sources with zero warnings, the 105 core unit tests pass (0 failed) with g++ 13.3.0, and the app launches, opens `examples/HelloHaiku/HelloHaiku.hcproj`, builds, runs and stops it (including a process that ignores SIGTERM), builds HaikuCode from its own `HaikuCode.hcproj` and runs the result, shows compiler errors in the Issues navigator, and opens a source file in the editor with the jump bar and File Inspector filled in. The editor features (line-number gutter, current-line tint, inline issue annotations, issue click to line, Find bar, editor tabs, symbol jump bar, C/C++ syntax highlighting) were checked on Haiku by screenshot. The same 105 tests, 0 failed, pass on macOS with Apple clang, and all 41 `.cpp` files under `src/app`, `src/core` and `src/ui` pass the clang syntax check against the Haiku headers (`make -f Makefile.host syntax-check`). Also verified on Haiku (M4): debugging through gdb (breakpoints with persistence, stops with execution arrow, stack frames and variables, stepping, pause, stop, console input); quitting during a debug session was not separately exercised. Also verified on Haiku (M3): the New Project assistant (create, build and run), New Group and New File, target membership checkboxes, the Build Settings editor, `.rdef` highlighting and the vector icon in Tracker and the Deskbar; Add Files to Project, Remove from Project and Delete Group were not exercised. Also verified on Haiku: atomic save with BFS attributes, pane toggles, the Find navigator placeholder, window-frame persistence, and a `B_SIMPLE_DATA` file drop. Not yet verified on Haiku: a real Tracker drag, quitting while a SIGTERM-ignoring child runs, multi-match Find Next/Previous, the tab modified marker, and the dark palette. The itemized results are in `README.md`, not here. See `docs/roadmap.md` for milestones and `docs/project-file-format.md` for the `.hcproj` format.

## Goals and non-goals

| Goal | Notes |
|---|---|
| One main window, Xcode-style | Navigator (left), Editor (center), Inspector (right), Debug area (bottom), toolbar on top |
| Build and run from the IDE | Generated GNU Makefile per target and configuration, run with `make` |
| Public Haiku API only | Interface, Application, Storage, Support and Locale kits |
| Portable, testable core | Project model, file format, Makefile generation, diagnostics parsing and process running compile and test off Haiku |
| Haiku R1/beta5 or later, x86_64, gcc 13, C++17 | Platform baseline (**unverified** that every kit class used exists in beta5; check when first compiled on Haiku) |

Non-goals for v0.1: private-header widgets (`BToolBar` in `headers/private/shared/ToolBar.h`, `BColumnListView` in `headers/private/interface/ColumnListView.h`, `BJson` in `headers/private/shared/Json.h`), a custom editor engine, debugging, Jam support, and non-x86_64 targets.

## Window layout

```
+--------------------------------------------------------------------------+
| Toolbar:  [Run >] [Stop []  [Scheme v]   activity text      [panes toggles]|
+-------------+-----------------------------------------+------------------+
| Navigator   | Editor area                             | Inspector        |
| [Proj|Find| |  jump bar: path/to/file.cpp              |  File inspector  |
|  Issues]    |  +-----------------------------------+  |  Name            |
|  tree/list  |  | source editor (BTextView, v0.1)   |  |  Type            |
|             |  +-----------------------------------+  |  Full Path       |
|             |                                         |  Target Member.  |
+-------------+-----------------------------------------+------------------+
| Debug area: Console (build/run output) + input, Variables, step buttons     |
+--------------------------------------------------------------------------+
```

Menus: File, Edit, View, Find, Navigate, Product, Window, Help. The pane toggles in the toolbar and the View menu show and hide the left, right and bottom areas.

## Xcode to HaikuCode mapping

| Xcode concept | HaikuCode | Status |
|---|---|---|
| `.xcodeproj` bundle | Single UTF-8 text file `<Name>.hcproj` in the project directory (diff-friendly); see `docs/project-file-format.md` | in progress |
| Target | Target: type `application`, `command-line-tool`, `shared-library` or `static-library`; sources, headers, resources (`.rdef`), libraries, include paths, settings for all configurations and per-configuration overrides | in progress |
| Build Configuration (Debug/Release) | Configuration: name plus settings map. Keys understood by the generator: `OPTIMIZE`, `DEBUG`, `DEFINES`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `CC`, `CXX`. Effective settings = configuration settings overlaid by target settings overlaid by target per-configuration settings; for `CFLAGS`, `CXXFLAGS`, `LDFLAGS` and `DEFINES` the layers concatenate instead of replace | in progress |
| Scheme | Scheme: target + configuration + run arguments; the toolbar pop-up selects the active scheme | in progress |
| `xcodebuild` / Xcode build system | Generated self-contained GNU Makefile at `<projectdir>/build/<Target>-<Configuration>/Makefile`, run with `make -f Makefile all` or `clean` (details below) | in progress |
| Navigator area | `NavigatorView`: selector bar plus card stack of Project navigator (`BOutlineListView` of groups and files), Find navigator (placeholder), Issues navigator (`BListView` of diagnostics; selecting one opens the file at the line) | in progress |
| Editor area | `EditorAreaView`: jump bar (current file path) over a source editor. One `DocumentView` per file in a `BTabView` (editor tabs). Each document has a jump bar (file path plus a symbol pop-up fed by `SymbolScanner`), a find bar (`FindBar`), a `GutterView` with line numbers, current-line tint and issue markers, and a `SourceTextView` (`BTextView`, `be_fixed_font`) with C/C++ highlighting applied as style runs and inline issue annotations. M2 items were verified on Haiku except the dark palette; the editor is still a `BTextView`, not a fully custom view | in progress |
| Utilities area | `InspectorView`: File inspector (Name, Type, Full Path, Target Membership as one checkbox per target; verified on Haiku) | in progress |
| Project editor (Build Settings tab) | A project tab (View > Project Settings, or double-click the project item): Target, Type pop-up, Signature, Libraries, Include paths, a Build Settings grid (Setting / All configurations / one column per configuration, using `KnownBuildSettings`) and a Configuration Defaults grid. Edits go through `ProjectEdit` and rewrite the `.hcproj` canonically. Verified on Haiku | in progress |
| New Project assistant (template chooser) | File > New Project...: four templates (Haiku Application, Command-Line Tool, Shared Library, Static Library), name, signature, location; `CreateProjectFromTemplate` in `ProjectTemplates` writes the project, `.rdef` and `src/main.cpp`. Verified on Haiku | in progress |
| Debug area, Breakpoint and Debug navigators | `DebugAreaView`: Console (build and run output) with an input field that sends lines to the program's stdin, a button row (Continue, Pause, Step Over/Into/Out, Stop) and a Variables pane. Breakpoints map to Xcode's breakpoint navigator and gutter tags, the stack frames to its Debug navigator. Backend is gdb over its machine interface, not Haiku's Debugger. See "Debugging" below. Verified on Haiku | done (verified on Haiku) |
| Toolbar | Run, Stop, scheme pop-up, activity text ("Ready", "Building HelloHaiku: Debug", "Build Succeeded", "Build Failed (3 errors)"), pane toggles | in progress |
| Issues navigator | `DiagnosticParser` parses gcc/clang/ld lines (`path:line:col: error\|warning\|note\|fatal error: msg`, `path:line: ...`, `undefined reference to ...`) into `Diagnostic{file, line, column, severity, message}` | in progress |
| Run / Stop | Run launches the product via `ProcessRunner` with the scheme's arguments, output to the console. Stop sends SIGTERM and, after 3 seconds, SIGKILL if the process is still running | in progress; verified on Haiku |

## Source layout

| Path | Contents | Haiku API? |
|---|---|---|
| `src/core/` | Portable C++17, namespace `HaikuCode`: `Project` model, `ProjectFile` (parse, serialize, load, save), `MakefileGenerator`, `BuildPlanner`, `DiagnosticParser`, `ProcessRunner`, `SyntaxHighlighter`, `SymbolScanner`, `GdbMi`, `DebugSession`, `ProjectTemplates`, `ProjectEdit`, `HvifWriter`, `HaikuCodeIcon`, `HvifSvg` | No, must not include any Haiku header |
| `src/app/` | `App` (`BApplication`, signature `application/x-vnd.HaikuCode`), `main.cpp`, `Settings` (flattened `BMessage` in `B_USER_SETTINGS_DIRECTORY`/`HaikuCode/settings`), `Messages.h` (`kMsg...` constants), `BuildRunner` (M1) | Yes |
| `src/ui/` | `MainWindow`, `ToolBarView`, `NavigatorView` (+ `ProjectNavigatorView`, `FindNavigatorView`, `IssuesNavigatorView`), `EditorAreaView`, `DocumentView`, `GutterView`, `FindBar`, `SourceTextView`, `SyntaxTheme`, `InspectorView`, `DebugAreaView`, the New Project window and the project settings editor | Yes |
| `tests/` | Core unit tests; self-contained harness `tests/TestHarness.h`; `tests/Makefile` with targets `all`, `check`, `clean`. Runs on macOS with Apple clang and on Haiku with g++ | No |
| `examples/HelloHaiku/` | Sample project (`HelloHaiku.hcproj`, `src/main.cpp`, `HelloHaiku.rdef`); also the `ProjectFile` test fixture | n/a |
| `resources/HaikuCode.rdef` | `app_signature`, `app_version` 0.1.0, `app_flags` `B_SINGLE_LAUNCH`; vector icon block generated by `tools/make-icon.cpp` (`make -f Makefile.host icon`) | n/a |
| `resources/HaikuCode.svg` | Publishable SVG export of the icon, generated by the same `make -f Makefile.host icon` run (`HvifSvg`) | n/a |
| `Makefile` | Builds HaikuCode on Haiku via the standard makefile-engine: `NAME=HaikuCode`, `TYPE=APP`, `APP_MIME_SIG=application/x-vnd.HaikuCode`, `LIBS=be localestub` (the Locale Kit lives in libbe, so no `-llocale` is linked), `LOCALES=en` | n/a |
| `Makefile.host` | Host-side: `test` runs `make -C tests check`; `syntax-check` compiles the Haiku-API sources with `clang -fsyntax-only` against a Haiku headers tree (`HAIKU_HEADERS=...`, added with `-idirafter`) | n/a |
| `HaikuCode.hcproj` | HaikuCode's own project file (dogfooding, M1) | n/a |

The portable core is compiled into the app on Haiku and into the test binary on the host. Keeping it free of Haiku headers is the single most important structural rule: it is what makes the build, parse and diagnostics logic testable on a development machine without Haiku. `syntax-check` verifies only that the Haiku-API sources parse against the headers; it does not link or run anything and cannot catch behavioral bugs in `src/app` or `src/ui`.

## Core components

| Component | Responsibility |
|---|---|
| `Project` | In-memory model: name, configurations, targets, schemes, root group. Provides `FindTarget`, `FindConfiguration` and `FindScheme`. `Target` provides `ProductName()` and `EffectiveSettings(const Configuration&)` |
| `ProjectFile` | Parse and serialize the `.hcproj` text format, with line-numbered errors and warnings. Load and save to a path. Round-trip stable |
| `MakefileGenerator` | Emits the per-target, per-configuration GNU Makefile. Its static `Validate(const Target&, std::string& error)` rejects sources whose extension is not `.c`, `.cpp`, `.cc` or `.cxx`, and any two sources that map to the same object name (so `main.c` and `main.cpp` also collide) |
| `BuildPlanner` | Turns a scheme into concrete steps. `Prepare` resolves the scheme, calls `MakefileGenerator::Validate`, and writes the Makefile only when its content changed. `MakeCommand` is `make -f Makefile all` or `clean`, run in the build directory. `RunCommand` runs the product from the project directory with the scheme's arguments; when the scheme cannot be resolved it returns a command with no arguments and `Prepare` reports why |
| `DiagnosticParser` | Line-by-line parser of compiler and linker output into `Diagnostic` |
| `SyntaxHighlighter` | Portable C/C++ scanner in `src/core/SyntaxHighlighter.h/.cpp`. `SourceLanguage` (None, C, CPlusPlus) is chosen by file extension via `SourceLanguageForPath`; `TokenKind` is Plain, Keyword, Type, Preprocessor, Comment, String or Number. `Highlight(text)` returns contiguous byte-offset tokens covering the text and remembers a per-line scanner state (Normal, InBlockComment, InPreprocessorContinuation). `Update(text, firstLine, lineDelta, outOffset, outLength)` re-scans from the first changed line only until the remembered line states settle and returns tokens for just those lines. The UI applies them as `BTextView` style runs: `SourceTextView` highlights the whole file once on load (`SetRunArray`) and re-highlights incrementally from its `InsertText` and `DeleteText` overrides, deferring while an input method is composing; `SyntaxTheme` maps kinds to colours (Plain is `ui_color(B_DOCUMENT_TEXT_COLOR)`, an Xcode-like light palette for the rest). Limitations are listed in `README.md` |
| `GdbMi` | Parser for GDB/MI output records (`src/core/GdbMi.h/.cpp`) |
| `DebugSession` | Backend-agnostic session model (`src/core/DebugSession.h/.cpp`): turns MI records into `DebugEvent`s and builds the MI commands. See the headers for the exact event kinds and commands. Tested without gdb; one integration test drives a real gdb and is skipped where gdb is absent |
| `ProjectTemplates` | `CreateProjectFromTemplate` in `src/core/ProjectTemplates.h/.cpp` creates a project directory for one of four kinds (application, command-line tool, shared library, static library). Host tests create every kind, validate it, dry-run its Makefile, build and run the command-line tool and build the static library |
| `ProjectEdit` | Pure editing helpers in `src/core/ProjectEdit.h/.cpp`: `AddFile`, `RemoveFile`, `AddGroup`, `RemoveGroup`, `SetTargetMembership`, `TargetsContaining`, `RelativeProjectPath`, `FileRoleForPath`, `KnownBuildSettings`. Add Files accepts only files inside the project directory; Remove from Project removes the reference only; Delete Group deletes only empty groups |
| `HvifWriter`, `HaikuCodeIcon`, `HvifSvg` | `HvifWriter` encodes solid colour styles, linear and circular gradient styles with float24 transform matrices, straight paths (no-curves layout) and cubic Bezier paths (command layout), and per-shape stroke transformers, level-of-detail (LOD) ranges and translations; `HaikuCodeIcon` builds HaikuCode's icon in the Haiku icon style (an open red toolbox tray, an upright code-editor window with a yellow tab and coloured code lines, a steel wrench leaning out, black outlines as strokes under the fills, a translucent shadow; 17 styles, 22 shapes, 652 bytes). A test keeps the `resource vector_icon` block in `resources/HaikuCode.rdef` equal to the encoder's output. `HvifIconToSvg(icon, scale)` in `HvifSvg` exports the same icon as a standalone SVG (XML declaration, MIT licence comment, title, 64x64 viewBox shown at 512x512) that reproduces Haiku's pixels rather than the raw HVIF values: every colour goes through the renderer's 8-bit gamma 2.2 round trip, each gradient segment is sampled from Haiku's eased 256-entry colour table as 8 SVG stops, and strokes, LOD filtering and translations are carried over; `make -f Makefile.host icon` writes it to `resources/HaikuCode.svg`, and a test keeps that file equal to the exporter's output |
| `SymbolScanner` | Portable best-effort outline in `src/core/SymbolScanner.h/.cpp`. `ScanSymbols(text, language)` returns functions, classes, structs, enums, namespaces and macros; comments and strings are blanked first via the highlighter. It is a heuristic and misses operator overloads, trailing return types, function-try-blocks, `typedef struct X {` and `template<...>` on the same line as `class`, and reports a column-0 macro invocation followed by `{` as a function. The jump bar rescans 400 ms after typing pauses |
| `ProcessRunner` | fork/exec with a pipe, an optional stdin pipe (`WriteLine`, `CloseStdin`), `Interrupt()` and `InterruptChild(pid)` sending SIGINT, stdout and stderr merged, line-delimited output. The child gets its own process group, its stdin is `/dev/null`, and it changes to the command's working directory. `Kill()` sends SIGTERM and `KillHard()` sends SIGKILL, each to the whole group so compilers started by `make` stop too. The window escalates from `Kill()` to `KillHard()` after 3 seconds, and the runner's destructor does the same at quit. `Wait()` returns the exit status, 128+signal when killed, or -1 on failure; it delivers a final unterminated line and blocks until every holder of the pipe has closed it |

### Generated Makefile

The generator emits a self-contained GNU Makefile; it does not use Haiku's makefile-engine (`data/develop/makefile-engine` in the Haiku tree), so projects build the same way on any host with `make`, and the generated file can be inspected and run by hand. Facts fixed by the design:

| Item | Value |
|---|---|
| Location | `<projectdir>/build/<Target>-<Configuration>/Makefile` |
| Objects | `objects/` below that directory, one per source. `objects/` is an order-only prerequisite created with `mkdir -p` |
| Rebuild on settings change | Every object and the product depend on the generated Makefile itself, so a settings change triggers a rebuild; `BuildPlanner::Prepare` rewrites the Makefile only when its content changed |
| `SRCDIR` | The absolute project directory |
| Dependencies | `-MMD -MP`, `.d` files included by the Makefile |
| Product | `build/<Target>-<Configuration>/<product>`; application or tool: `<Target>`; shared library: `lib<Target>.so`; static library: `lib<Target>.a` |
| Invocation | `make -f Makefile all` or `make -f Makefile clean`; the IDE adds `-j<N>`, with N from `sysconf(_SC_NPROCESSORS_ONLN)` |
| Flags | `-std=c++17`, `-O<OPTIMIZE>` (default 0), `-g` if `DEBUG` is not 0, `-D<DEFINES>`, `-I$(SRCDIR)/<include>`, `-l<library>`; `-fPIC` is added for shared-library targets |
| Application post-link | `rc` (`.rdef` to `.rsrc`), `xres` (attach resources), `mimeset -f` (update MIME type and attributes). Emitted only for application targets that list at least one resource; there is no option to skip them (the host test only runs `make -n`, which never executes them) |
| `clean` | Removes the product, objects, `.d` files and the `.rsrc` |
| Source validation | `MakefileGenerator::Validate` rejects unsupported source extensions and two sources that map to the same object name, e.g. the same basename in different directories or `main.c` next to `main.cpp` |

### Known limitations of the generated build

| Limitation | Detail |
|---|---|
| Paths with spaces | Not supported in generated Makefiles (a limitation of `make`) |
| Absolute include paths | Not supported; `include` entries are relative to the project directory |
| `$` in setting values | Passed to `make` unescaped, so `$` is interpreted by `make` |
| Same object name | Rejected by `MakefileGenerator::Validate` (see above) |

Further format-level limitations are listed in `docs/project-file-format.md`.

## Threading model

```
   MainWindow (window thread)                 BuildRunner thread
   ------------------------------             ---------------------------
   owns all UI state                          wraps core ProcessRunner
   Product > Build/Run  ----start---->        fork/exec make or product
   DiagnosticParser on each line  <---kMsgBuildOutput ("line")----
   append to console, fill Issues <---kMsgBuildFinished ("exit_code")--
   Product > Stop  --SIGTERM (SIGKILL after 3 s)-->
```

- Builds and runs execute on a dedicated thread (`BuildRunner`, phase 2/M1) that wraps the portable `ProcessRunner` (fork/exec/pipe, stdout and stderr merged).
- Each output line is posted to the `MainWindow` as `kMsgBuildOutput` (field `"line"`); completion is posted as `kMsgBuildFinished` (field `"exit_code"`).
- The window thread owns all UI state, runs `DiagnosticParser` on incoming lines, appends to the console and fills the Issues navigator.
- Only one build or run at a time. Product menu items for build, clean and run are disabled while one is active; Stop is enabled.
- Debug sessions run on the same `BuildRunner` worker thread: it wraps `ProcessRunner` around `gdb --interpreter=mi2`, posts each MI line to the window, and sends commands to gdb through the stdin pipe; the window thread owns the UI state and updates the UI from the parsed events. Pause sends SIGINT to the inferior pid (not the process group). Only one debug session at a time.
- `BuildRunner` never touches a view; it only posts messages. That keeps the locking discipline simple (no `LockLooper` from the worker).

## Debugging

HaikuCode drives gdb's machine interface: `gdb --interpreter=mi2 -q --args <product> <args>` in synchronous mode (`-gdb-set mi-async off`), with gdb installed from HaikuPorts (`pkgman install gdb`). This replaces the original plan of integrating Haiku's own Debugger. `GdbMi` parses MI output, `DebugSession` turns records into `DebugEvent`s and builds commands, and the UI shows breakpoints (gutter tags, Breakpoints navigator, persisted in settings), the execution arrow, stack frames in the Debug navigator and a flat Variables pane. Console input is a stdin pipe on `ProcessRunner`. Pause and Stop send SIGINT to the inferior pid only: an early version signalled the process group and crashed gdb on Haiku. gdb's `setpgrp failed in child` line is filtered from the console. If gdb is missing the IDE logs the install hint. Limitations: one session at a time, flat variables, no watchpoints, conditional breakpoints or register and memory views, and breakpoint edits during a session apply from the next session.

## Settings

`Settings` stores a flattened `BMessage` at `B_USER_SETTINGS_DIRECTORY`/`HaikuCode/settings` (window frame, pane visibility, last project, active scheme). Loading failures fall back to defaults; they never block startup. Exact keys are an implementation detail and are not specified here.

## Coding conventions

Based on the Haiku coding guidelines (https://www.haiku-os.org/development/coding-guidelines, fetched while writing this document).

| Rule | HaikuCode choice |
|---|---|
| Indentation | Tabs, displayed as 4 columns |
| Line length | 80 columns. Note: the Haiku guidelines page currently says 100 columns or fewer; HaikuCode deliberately uses the stricter 80 |
| Naming | `fMember`, `sStatic`, `gGlobal`, `kConstant`; CamelCase types and methods; getters without `Get` (`Name()`, not `GetName()`); private methods with a leading underscore (`_DoThing()`) per the guidelines |
| Function definitions in `.cpp` | Return type on its own line, function name at column 0, brace on its own line, exactly two blank lines between functions |
| Includes | Own header first, then system, then project headers, alphabetized within a group |
| Allocation (Haiku-API code) | `new (std::nothrow)` and check for `NULL` |
| User-visible strings | `B_TRANSLATE()` for every one; catalog `x-vnd.HaikuCode`; one `B_TRANSLATION_CONTEXT` per class |
| License header | MIT header on every file |
| Core purity | `src/core/` includes no Haiku header and uses no Haiku type; use standard C++17 and POSIX only |

Core code in `src/core/` follows the same layout and naming rules but cannot use `B_TRANSLATE()` (it is localization-free by design; the UI layer translates messages the core produces by key or formats them itself). **Proposal.**

## Prior art

| Project | Notes |
|---|---|
| [Genio](https://github.com/Genio-The-Haiku-IDE/Genio) | The current Haiku IDE. Per its repository and HaikuPorts recipe: native, editor based on Scintilla, LSP support, multi-project browser, Git integration, build on save. A web search result reports the repository was archived on 2025-12-07 (**unverified**: I could not fetch the page directly). HaikuCode differs in aiming for an Xcode-style window and workflow and in a portable, unit-tested core |
| [Paladin](https://github.com/HaikuArchives/Paladin) | Open source IDE for Haiku, MIT, "modeled after BeOS' BeIDE" (fetched). Own build system with automatic Makefile generation, double-click an error to open the file, gdb support, project templates, source control integration, "revision control-friendly project files" (fetched; whether the project file is plain text was not stated) |
| BeIDE | The IDE Be, Inc. shipped with BeOS. The O'Reilly book "Programming the Be Operating System" (chapter 2, https://www.oreilly.com/openbook/beosprog/book/ch02.pdf) describes it as Be's IDE for building Be applications and places it in a Metrowerks folder (from search snippets, not read in full). Authorship and detailed history are **unverified**; I could not fetch a reliable page |
