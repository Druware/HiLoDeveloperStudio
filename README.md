# HaikuCode

HaikuCode is a native IDE for Haiku OS, written in C++17 against the public Haiku API (no Qt) and modeled on the ideas and workflow of Apple's Xcode: one window with a Navigator, an Editor area, an Inspector and a Debug area, a toolbar with Run and Stop and a scheme pop-up, and a project model of targets, configurations and schemes. This is the first drop (version 0.1.0, milestone M0). It is early and small. It has been built and exercised on one real Haiku machine (see Status), but only briefly, and several features are still unverified there.

## Status

Verified on 2026-11-02 on one machine ("shredder": Haiku R1/beta6 development build hrev60299, x86_64, Intel N100, gcc 13.3.0, GNU make 4.4.1) over SSH, and on macOS (Apple clang 21). Anything not listed as verified below has not been tried on Haiku.

| Component | What was verified | How / where |
|---|---|---|
| Haiku build | `make` with the standard makefile-engine: all 41 sources compile with zero warnings under `-Wall`, the rdef compiles, link is `-lbe -llocalestub -ltracker -lstdc++ -lsupc++`, then `xres` and `mimeset`; product `objects.x86_64-cc13-debug/HaikuCode` (2.7 MB). The Locale Kit lives in libbe, so no `-llocale` is linked | `make` on Haiku |
| Portable core (`src/core`) | On macOS with Apple clang (`-Wall -Wextra -Werror`): 105 tests, 0 failed, with both compilers on the host, including the `GdbMi`, `DebugSession` and `ProcessRunner` stdin/interrupt tests, the highlighter, symbol scanner, `KillHard`, project template, project edit and icon tests, and a test that the Haiku `Makefile`'s `SRCS` equals the `.cpp` files on disk. On Haiku with g++ 13.3.0: the same 105 tests, 0 failed, no warnings, including the real-gdb integration test, which ran on Haiku (it is skipped where gdb is not installed). (An earlier run needed a missing `<algorithm>` include that libstdc++ required and libc++ did not.) The host tests also create every project template kind, validate it, dry-run its Makefile, and really build and run the command-line tool and build the static library. This includes `ProcessRunner` fork/exec/pipe/kill and a `make -n` dry run of a generated Makefile | `make -f Makefile.host test` on both |
| `HaikuCode.hcproj` | Four "dogfood" tests: it loads, serializes byte for byte, validates, every listed file exists, and its `source` entries equal the `.cpp` files on disk, so it cannot drift. On Haiku, HaikuCode opened its own `HaikuCode.hcproj`; Product > Build generated `build/HaikuCode-Debug/Makefile` and built all 28 sources with g++ in about 25 seconds (serial, `make` without `-j`), attached the resources, and the self-built binary launched and ran as the IDE | test run on both; build run on Haiku (screenshots) |
| Atomic save | An edit followed by Save All rewrote the file atomically: a temporary file in the same directory, permissions and all BFS attributes copied, then renamed over the original. The `BEOS:TYPE` MIME attribute survived and no temporary file was left | run on Haiku |
| Stop escalation | A scratch program that ignores SIGTERM was built and run from the IDE. Stop sent SIGTERM, and after 3 seconds the IDE logged "Process ignored SIGTERM; killed." and "Stopped.", with the process gone. Quitting also escalates: the runner's destructor waits up to 3 seconds, then sends SIGKILL (`ProcessRunner::KillHard()`; the quit path itself was not separately exercised) | run on Haiku |
| Panes, frame, drops | Navigator, Inspector and Debug Area each collapse and restore. The Find navigator placeholder shows "Find in Project — not yet implemented". A window frame set to (120, 90, 1020, 790) was restored exactly after quit and relaunch. A `B_SIMPLE_DATA` drop with an `entry_ref` onto the window opened the file in a new tab (the same path Tracker drops use; `.hcproj` drops open the project; the text view forwards file drops to the window). A real Tracker drag was not performed | run on Haiku (screenshots) |
| App, window, project and editor | Launches with the full window (menus, toolbar with Run/Stop/scheme pop-up/activity text/pane toggles, Navigator with Project/Find/Issues, Editor area, Inspector, Console) at the 1000x650 default frame. Opening `examples/HelloHaiku/HelloHaiku.hcproj` from the command line sets the title, fills the tree and the scheme pop-up. Opening `examples/HelloHaiku/src/main.cpp` from the command line shows its text in the fixed-width editor, the jump bar shows the full path, and the File Inspector shows Name `main.cpp`, Type `cpp` and the Full Path | run on Haiku |
| Build, Clean, Run, Stop | Build generates `examples/HelloHaiku/build/HelloHaiku-Debug/Makefile`, streams the `mkdir`, `g++`, `rc`, `xres` and `mimeset` lines to the console, logs "Build succeeded." and sets the activity text; a second Build says nothing to be done; Clean removes the product, `.rsrc` and objects. Run shows the "Hello, Haiku!" window; Stop kills it | run on Haiku |
| Issues navigator | A deliberate syntax error gives "Build failed (1 errors, 0 warnings).", activity "Build Failed (1 errors)", the Issues navigator is shown automatically with the `main.cpp:27` error. Selecting an issue opens the file and makes that line the current line | run on Haiku |
| New Project assistant | File > New Project... (Shift+Cmd+N): a window with the four templates (Haiku Application, Command-Line Tool, Shared Library, Static Library), Name, Signature (auto-filled `application/x-vnd.<Name>` for applications) and Location with a Choose... directory panel. Create generated `/boot/home/Dem/` with `Dem.hcproj`, `Dem.rdef` and `src/main.cpp` and opened it; Build then Run showed the "Hello from Dem!" window. Templates live in the portable core (`CreateProjectFromTemplate` in `src/core/ProjectTemplates`) | run on Haiku (screenshots) |
| New Group and New File | From the File menu and the navigator's context menu: added a group "Extras" and an empty `src/Extra.cpp` to the project file and the target, saved the `.hcproj` canonically, rebuilt the tree and opened the file in a tab. Add Files to Project... (files inside the project directory only), Remove from Project (reference only) and Delete Group (empty groups only) use the same save-and-refresh path but were **not exercised on Haiku** | run on Haiku (screenshots) |
| Target membership | The Inspector shows a checkbox per target for the selected or current file. Toggling off removed `source src/Extra.cpp` from the target and toggling on restored it (exercised through the checkbox's message, not by a physical click) | run on Haiku (screenshots) |
| Build Settings editor | View > Project Settings, or double-clicking the project item, opens a project tab with Target, Type pop-up, Signature, Libraries, Include paths, a Build Settings grid (Setting / All configurations / one column per configuration; descriptions as tool tips) and a Configuration Defaults grid. Applying `OPTIMIZE=1` for Debug and `DEFINES=DEMO=1` for all configurations wrote `setting Debug OPTIMIZE 1` and `setting DEFINES DEMO=1` into the target block and the editor refreshed. An unknown target is reported in the console. The fields commit on Enter or focus loss (the kit's text-control behaviour); the check used the same message the fields send | run on Haiku (screenshots) |
| `.rdef` highlighting | `.rdef` files open in a tab with syntax highlighting (`SourceLanguage::Rdef`: C++ scanning rules plus rc keywords such as `resource`, `app_signature`, `app_version`) | run on Haiku (screenshots) |
| Vector icon | `HvifWriter` encodes solid colour styles, linear and circular gradient styles with float24 transform matrices, straight paths and cubic Bezier paths, and per-shape stroke transformers, level-of-detail (LOD) ranges and translations; `HaikuCodeIcon` builds the icon in the Haiku icon style (an open red toolbox tray in the Haiku perspective, an upright code-editor window with a yellow tab and coloured code lines standing in it, a steel wrench leaning out, 4-wide black outlines under the fills, 6 wide below the 16 px LOD split, and a translucent shadow to the right; 17 styles, 22 shapes, 652 bytes). `make -f Makefile.host icon` (via `tools/make-icon.cpp`) regenerates the `resource vector_icon` block in `resources/HaikuCode.rdef` and also writes `build/host/HaikuCode.hvif` (raw bytes) and `resources/HaikuCode.svg`, a publishable standalone SVG exported by `HvifSvg` that reproduces Haiku's pixels rather than the raw HVIF values (every colour goes through the renderer's 8-bit gamma 2.2 round trip and each gradient segment is sampled from Haiku's eased 256-entry colour table as 8 SVG stops; rendered in Chrome at 64 px it matches Haiku's Tracker render within about 1 level per channel on flat areas, while anti-aliased edges differ because Haiku blends coverage in linear light). Tests keep that block and `resources/HaikuCode.svg` equal to the exporter's output and round-trip the icon through a decoder that follows Haiku's `FlatIconImporter`. On Haiku R1/beta6 (hrev60299, 2026-11-02) `rc` accepted the rdef in a full build, `listres` shows the 652-byte `'VICN'` `BEOS:ICON` resource, Tracker shows the icon on the built binary at 64, 32 and 16 px and Icon-O-Matic renders the same 16/32/64 previews. At 16 px the tray and window read clearly while the wrench is only a grey silhouette | host test (decoder round trip, SVG sync); run on Haiku (`listres`, Tracker and Icon-O-Matic screenshots; the SVG export itself was not run on Haiku) |
| Parallel builds | Generated builds run `make -j<N>` with N from `sysconf(_SC_NPROCESSORS_ONLN)` | implemented; see roadmap (parallel speed-up not measured) |
| Debugger launch and stop | Backend: gdb 17.2 from HaikuPorts (`pkgman install gdb`), driven through its machine interface as `gdb --interpreter=mi2 -q --args <product> <args>` in synchronous mode (`-gdb-set mi-async off`). Product > Debug (Opt+Cmd+R) builds, launches gdb, sets the stored breakpoints and runs; the status bar shows "Debugging <Target>". Stop Debugging on a program that never exits interrupted and exited gdb cleanly, leaving no gdb or inferior process behind. Quitting the IDE or closing the project also ends a session (the quit path was not separately exercised) | run on Haiku (screenshots, scripted driving) |
| Breakpoints | A gutter marker column; clicking it toggles an Xcode-style blue breakpoint tag on the line. The Breakpoints navigator (Cmd+4) lists them as `file:line`. Breakpoints persist in settings: the tag and the navigator entry came back after a quit and relaunch | run on Haiku (screenshots) |
| Stopped state, variables and frames | At a breakpoint the editor opens the file and marks the line with a green execution arrow and tint, the status shows "Paused at main.cpp:15", the Debug navigator (Cmd+5) lists the stack frames and the Variables pane shows locals with values and types. Selecting a frame reloads its variables and opens its line. While the program runs, the Variables pane and frames are cleared and reappear on the next stop | run on Haiku (screenshots) |
| Stepping | Step Into entered `add()` and showed its frame and locals; Step Out returned; Continue ran to the next breakpoint. The Debug menu holds Continue (Ctrl+Cmd+Y), Pause (Ctrl+Cmd+.), Step Over, Step Into, Step Out and Stop Debugging, mirrored by a button row in the Debug area | run on Haiku (screenshots) |
| Pause | Interrupting a running program (blocked in `fgets`) stopped it cleanly via SIGINT to the inferior pid, with a full backtrace; Continue resumed it. An early version sent SIGINT to the whole process group and crashed gdb on Haiku; it now targets only the inferior pid | run on Haiku (scripted driving) |
| Console input | A ">" input field under the console sends a line to the running program's stdin. Verified for a plain Run and during a debug session (the program's `fgets` received the typed line and echoed it) | run on Haiku |
| Syntax highlighting | Opening `examples/HelloHaiku/src/main.cpp` shows comments grey, `#include` lines brown with header names red, keywords purple, types teal, strings red and numbers blue. Inserting a single `/` to form an unterminated `/*` recoloured everything to the end of the file as a comment, and inserting `*/` later restored the colours below it, so the incremental path works in both directions (checked by screenshot). Typing while an input method is composing was not tried. Raw string literals are handled by the highlighter and unit-tested but were not exercised on Haiku; a dark palette is chosen when the document background is dark, implemented but **not verified** (the machine uses the light theme) | run on Haiku |
| Gutter and current line | Right-aligned line numbers in the fixed font stay aligned with every line and widen from 3 to 4 digits on a 1000-line file. A translucent current-line tint follows the caret, with the current line's number in full contrast | run on Haiku (screenshots) |
| Inline issue annotations | After a failed build a red badge with the message is drawn at the end of the offending line, with a red marker in the gutter; the annotations stay attached to their lines across edits. Warnings (yellow) and notes (blue) are by design and were not seen | run on Haiku (screenshots) |
| Find bar | Find... (Cmd+F), Find Next (Cmd+G), Find Previous (Shift+Cmd+G), Use Selection for Find (Cmd+E), Hide Find Bar, Escape and Enter in the field. Shown prefilled from the editor selection with a "1 of 1" status; incremental search as you type; Match case checkbox; wrap-around. The multi-match Next/Previous path was not exercised, only the same code with a single match | run on Haiku (screenshots) |
| Editor tabs | One `DocumentView` per file in a `BTabView`; opening a second file adds a tab; Next/Previous Tab (Shift+Cmd+] and Shift+Cmd+[) and tab selection switch documents and the Inspector follows; Close File (Cmd+W), Save and Save All per document. The "• " modified marker in tab labels is implemented but was not exercised | run on Haiku (screenshots) |
| Jump bar and symbols | Per document: the file path, then a symbol pop-up filled by the portable `SymbolScanner` (best-effort heuristic outline of functions, classes, structs, enums, namespaces and macros). It listed `fn main` for the example and 36 entries for `src/ui/MainWindow.cpp`; choosing an entry jumped the caret to the definition, and the field label follows the caret ("No Selection" before the first symbol). Rescans 400 ms after typing pauses. After choosing a symbol the target line is scrolled to about a third from the top | run on Haiku (screenshots) |
| Settings | Quit writes `~/config/settings/HaikuCode/settings`; relaunch restores the window frame and reopens the last project with its scheme. No crashes seen | run on Haiku |
| Haiku-API code, headers | All 41 `.cpp` files also pass `clang -fsyntax-only -Wall -Wextra` against a Haiku master headers checkout, and every `#include <X.h>` names an existing header with the exact case | `make -f Makefile.host syntax-check` on macOS |
| **Not verified on Haiku** | Quitting the IDE during a debug session; Add Files to Project, Remove from Project and Delete Group; quitting while a SIGTERM-ignoring child runs; a real Tracker drag and drop; multi-match Find Next/Previous; the tab modified marker; the dark palette; raw string literals on screen; warning and note annotation colours; input-method composition | none |

Real-build findings, already fixed: `-llocale` does not exist (the Locale Kit is in libbe) and `BFilePanel` needs `-ltracker`; and the window was sized by its content (clamped to 600 px by pane maximums, then growing to the longest console line), fixed with explicit minimum and maximum sizes on the panes, text views, lists, selector buttons and the scheme field.

## What the app does

The items marked verified in the Status table above were exercised on Haiku; the rest of this list is the design and is not yet verified there.

- One window: Navigator (Project, Find placeholder, Issues), Editor area (a Find bar, editor tabs with one document per file, a per-document jump bar with a symbol pop-up, and a `BTextView` editor with a line-number gutter, current-line tint, inline issue annotations and C/C++ syntax highlighting; the items in the Status table were verified on Haiku), Inspector (File inspector), Debug area (Console), and a toolbar with Run, Stop, a scheme pop-up, activity text and pane toggles.
- Menus: File, Edit, View, Find, Navigate, Product, Window, Help.
- Opens `.hcproj` files (File > Open..., drag and drop, command line) and shows the group tree. Reopens the last project at launch. Remembers window frame, pane visibility and last scheme in `~/config/settings/HaikuCode/settings`.
- Product > Build, Clean, Run and Stop drive `make` on a generated Makefile, on a worker thread, with output streamed to the console. Diagnostics are parsed into the Issues navigator (a failed build switches to it); selecting an issue opens the file at the line. Run launches the product after a successful build. Stop sends SIGTERM to the process group and escalates to SIGKILL after 3 seconds if the process ignores it; quitting does the same.
- Unsaved edits are saved before a build and at quit. Saving is atomic: a temporary file in the same directory with permissions and BFS attributes copied, then renamed over the original.
- Debugging: Product > Debug builds and runs the product under gdb (through its machine interface); blue breakpoint tags in the gutter, a Breakpoints navigator, execution arrow, Debug navigator with stack frames, a Variables pane, Continue, Pause, Step Over/Into/Out and Stop Debugging; a console input field sends lines to the running program's stdin. Items marked verified in the Status table were exercised on Haiku.
- Files dropped on the window open in a tab (`.hcproj` opens the project).
- Project management: File > New Project... creates a project from one of four templates; New Group, New File, Add Files to Project..., Remove from Project and Delete Group edit the project file (also from the navigator's context menu), which is rewritten canonically after every edit; the Inspector has a target-membership checkbox per target; View > Project Settings opens a Build Settings editor tab. `.rdef` files are highlighted. Items marked verified in the Status table were exercised on Haiku.

## Build and test

On Haiku (baseline R1/beta5 or later with the development tools; the build was verified on R1/beta6 hrev60299 only):

```
make          # builds the HaikuCode app with the standard makefile-engine
make test     # runs the core unit tests
```

If you copy the sources to Haiku from another machine whose clock is ahead of the Haiku box (the verified machine's clock was four hours behind), file times in the future make the makefile-engine's `mkdepend` step loop forever. Copy with `tar -m`, or `touch` the tree first.

On a development host (macOS, Linux or Haiku):

```
make -f Makefile.host test            # same as: make -C tests check
make -f Makefile.host syntax-check    # HAIKU_HEADERS defaults to a local Haiku checkout; override it
make -f Makefile.host clean
```

`HAIKU_HEADERS` defaults to `/Users/arsatori/Sources/local/haiku-yt6801/reference/haiku/headers` (a read-only Haiku master checkout on the author's machine). How the headers are made to parse on a foreign host is documented in the header comment of `Makefile.host`.

## Repository layout

| Path | Contents |
|---|---|
| `src/core/` | Portable C++17, namespace `HaikuCode`, no Haiku headers: project model, `.hcproj` parser and writer, Makefile generator, build planner, diagnostic parser, process runner, C/C++ syntax highlighter (`SyntaxHighlighter`), symbol scanner (`SymbolScanner`), GDB/MI parser and debug session model (`GdbMi`, `DebugSession`), project templates (`ProjectTemplates`), project editing helpers (`ProjectEdit`), HVIF icon encoder and SVG export (`HvifWriter`, `HaikuCodeIcon`, `HvifSvg`) |
| `src/app/` | `BApplication`, `main.cpp`, settings, message constants, `BuildRunner` worker thread |
| `src/ui/` | Main window, toolbar, navigators, editor area, inspector, debug area, `DocumentView` (one per tab), `GutterView`, `FindBar`, `SourceTextView`, syntax colour theme (`SyntaxTheme`), New Project window, project settings editor, target membership in the inspector |
| `tests/` | Core unit tests with a small self-contained harness (`tests/TestHarness.h`) |
| `examples/HelloHaiku/` | Sample project and the `ProjectFile` test fixture |
| `HaikuCode.hcproj` | HaikuCode's own project file (dogfooding) |
| `resources/HaikuCode.rdef` | Application signature, version, flags, vector icon (generated block) |
| `resources/HaikuCode.svg` | Publishable SVG export of the icon (generated by `make -f Makefile.host icon`, kept equal to the exporter's output by a test) |
| `tools/` | `make-icon.cpp`, regenerates the vector icon block (`make -f Makefile.host icon`) and also writes the SVG export to `resources/HaikuCode.svg` and the raw `.hvif` to `build/host/` (`tools/make-icon svg [scale]` prints the SVG) |
| `Makefile`, `Makefile.host` | Haiku build (makefile-engine); host-side `test`, `syntax-check`, `clean` |
| `docs/` | Design documents (below) |

`docs/architecture.md` has the authoritative file list.

## Documentation

| Document | Contents |
|---|---|
| `docs/architecture.md` | Window layout, Xcode-to-HaikuCode mapping, components, threading model, generated Makefile, coding conventions, prior art |
| `docs/project-file-format.md` | Precise specification of the `.hcproj` text format, version 1 |
| `docs/roadmap.md` | Milestones M0 to M6 with checklists and open decisions |
| `docs/hvif-format.md` | Byte-level specification of the Haiku Vector Icon Format (coordinate and float24 encodings, styles and gradient matrices, path commands, shapes, strokes, LOD), derived from Haiku's `FlatIconImporter` and checked against shipping icons; the reference for `HvifWriter` |
| `docs/haiku-icon-style.md` | Haiku icon style rules (perspective, lighting, outlines, shadow, LOD) measured on shipping icons, the rdef embedding syntax and the recipe for checking an icon on a Haiku machine; the reference for `HaikuCodeIcon` |

## Conventions

Code follows the Haiku coding guidelines: tabs (4 columns), 80 columns, `fMember`, `sStatic`, `gGlobal`, `kConstant`, return type on its own line, two blank lines between functions. `src/core` must not include any Haiku header, so it compiles into the app on Haiku and into the test binary on the host. Every user-visible string uses `B_TRANSLATE()`. The license is MIT (`LICENSE`), chosen provisionally. The application signature is `application/x-vnd.HaikuCode`, also provisional.

## Known limitations

- Every file should include the standard headers it uses directly: libc++ (macOS) includes more transitively than libstdc++ (Haiku), which is how a missing `<algorithm>` passed on macOS and failed on Haiku.
- Only the items in the Status table have been exercised on Haiku, on one machine; the rest is unverified there.
- The editor is still a `BTextView` with a gutter drawn beside it, not a custom editor view; no code folding, no completion.
- Syntax highlighting: a block comment that starts inside a preprocessor directive ends the directive; a `//` comment continued with a backslash is not continued; every edit copies the full text and counts lines (O(n)), fine for ordinary source sizes; the dark palette (chosen when the document background is dark) is implemented but unverified on Haiku; text being composed by an input method stays plain until confirmed (unverified on Haiku); pasting replaces the clipboard's styles with highlighting.
- Symbol scanner: a best-effort heuristic that misses operator overloads, trailing return types, function-try-blocks, `typedef struct X {` and `template<...>` on the same line as `class`, and reports a column-0 macro invocation followed by `{` as a function.
- Editor UI: a full-line selection inverts a badge on that line; the Find bar is about 600 px wide and can squeeze the side panes in a 1000 px window.
- No project-wide Find (only Find in file), no source control.
- Debugging: one session at a time; the Variables pane is a flat list (no expandable structs or pointers yet); no watchpoints, conditional breakpoints, or register and memory views; moving a breakpoint by editing while a session runs updates it only for the next session; gdb must be installed from HaikuPorts (the IDE logs the `pkgman install gdb` hint if it is missing); gdb's harmless `setpgrp failed in child` line is filtered from the console.
- The debugger backend is gdb, not Haiku's own Debugger application.
- Project editing: Add Files to Project accepts only files inside the project directory; Delete Group deletes only empty groups; Add Files, Remove from Project and Delete Group were not exercised on Haiku.
- The HVIF writer supports solid colours and straight lines only (no curves, gradients or transforms).
- The Build Settings fields commit on Enter or focus loss, and the Haiku check used the same message the fields send rather than typing.
- Generated Makefiles do not support paths with spaces.

## Prior art

Haiku already has IDEs: [Genio](https://github.com/Genio-The-Haiku-IDE/Genio) and [Paladin](https://github.com/HaikuArchives/Paladin). Details are in `docs/architecture.md`.

## License

MIT, see `LICENSE`.
