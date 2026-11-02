# HaikuCode

HaikuCode is a native IDE for Haiku OS, written in C++17 against the public Haiku API (no Qt) and modeled on the ideas and workflow of Apple's Xcode: one window with a Navigator, an Editor area, an Inspector and a Debug area, a toolbar with Run and Stop and a scheme pop-up, and a project model of targets, configurations and schemes. This is the first drop (version 0.1.0, milestone M0). It is early and small. It has been built and exercised on one real Haiku machine (see Status), but only briefly, and several features are still unverified there.

## Status

Verified on 2026-11-02 on one machine ("shredder": Haiku R1/beta6 development build hrev60299, x86_64, Intel N100, gcc 13.3.0, GNU make 4.4.1) over SSH, and on macOS (Apple clang 21). Anything not listed as verified below has not been tried on Haiku.

| Component | What was verified | How / where |
|---|---|---|
| Haiku build | `make` with the standard makefile-engine: all 24 sources (24 object files) compile with zero warnings under `-Wall`, the rdef compiles, link is `-lbe -llocalestub -ltracker -lstdc++ -lsupc++`, then `xres` and `mimeset`; product `objects.x86_64-cc13-debug/HaikuCode` (2.7 MB). The Locale Kit lives in libbe, so no `-llocale` is linked | `make` on Haiku |
| Portable core (`src/core`) | On macOS with Apple clang (`-Wall -Wextra -Werror`): 49 tests, 0 failed, including 11 highlighter tests and a test that the Haiku `Makefile`'s `SRCS` equals the `.cpp` files on disk. On Haiku with g++ 13.3.0: the same 49 tests, 0 failed, no warnings. This includes `ProcessRunner` fork/exec/pipe/kill and a `make -n` dry run of a generated Makefile | `make -f Makefile.host test` on both |
| `HaikuCode.hcproj` | Four "dogfood" tests: it loads, serializes byte for byte, validates, every listed file exists, and its `source` entries equal the `.cpp` files on disk, so it cannot drift. **Building HaikuCode with its own project file was not tried on Haiku** | same test run |
| App, window, project and editor | Launches with the full window (menus, toolbar with Run/Stop/scheme pop-up/activity text/pane toggles, Navigator with Project/Find/Issues, Editor area, Inspector, Console) at the 1000x650 default frame. Opening `examples/HelloHaiku/HelloHaiku.hcproj` from the command line sets the title, fills the tree and the scheme pop-up. Opening `examples/HelloHaiku/src/main.cpp` from the command line shows its text in the fixed-width editor, the jump bar shows the full path, and the File Inspector shows Name `main.cpp`, Type `cpp` and the Full Path | run on Haiku |
| Build, Clean, Run, Stop | Build generates `examples/HelloHaiku/build/HelloHaiku-Debug/Makefile`, streams the `mkdir`, `g++`, `rc`, `xres` and `mimeset` lines to the console, logs "Build succeeded." and sets the activity text; a second Build says nothing to be done; Clean removes the product, `.rsrc` and objects. Run shows the "Hello, Haiku!" window; Stop kills it | run on Haiku |
| Issues navigator | A deliberate syntax error gives "Build failed (1 errors, 0 warnings).", activity "Build Failed (1 errors)", the Issues navigator is shown automatically with the `main.cpp:27` error | run on Haiku |
| Syntax highlighting | Opening `examples/HelloHaiku/src/main.cpp` shows comments grey, `#include` lines brown with header names red, keywords purple, types teal, strings red and numbers blue. Inserting a single `/` to form an unterminated `/*` recoloured everything to the end of the file as a comment, and inserting `*/` later restored the colours below it, so the incremental path works in both directions (checked by screenshot). Typing while an input method is composing was not tried | run on Haiku |
| Settings | Quit writes `~/config/settings/HaikuCode/settings`; relaunch restores the window frame and reopens the last project with its scheme. No crashes seen | run on Haiku |
| Haiku-API code, headers | All 24 `.cpp` files also pass `clang -fsyntax-only -Wall -Wextra` against a Haiku master headers checkout, and every `#include <X.h>` names an existing header with the exact case | `make -f Makefile.host syntax-check` on macOS |
| **Not verified on Haiku** | Selecting an issue to open the file at its line; saving a file from the editor; the Find placeholder; pane toggles; window-size persistence across different sizes; drag and drop; building HaikuCode with itself; stopping a process that ignores SIGTERM | none |

Real-build findings, already fixed: `-llocale` does not exist (the Locale Kit is in libbe) and `BFilePanel` needs `-ltracker`; and the window was sized by its content (clamped to 600 px by pane maximums, then growing to the longest console line), fixed with explicit minimum and maximum sizes on the panes, text views, lists, selector buttons and the scheme field.

## What the app does

The items marked verified in the Status table above were exercised on Haiku; the rest of this list is the design and is not yet verified there.

- One window: Navigator (Project, Find placeholder, Issues), Editor area (jump bar plus a `BTextView` editor with a modified flag and C/C++ syntax highlighting, verified on Haiku), Inspector (File inspector), Debug area (Console), and a toolbar with Run, Stop, a scheme pop-up, activity text and pane toggles.
- Menus: File, Edit, View, Find, Navigate, Product, Window, Help.
- Opens `.hcproj` files (File > Open..., drag and drop, command line) and shows the group tree. Reopens the last project at launch. Remembers window frame, pane visibility and last scheme in `~/config/settings/HaikuCode/settings`.
- Product > Build, Clean, Run and Stop drive `make` on a generated Makefile, on a worker thread, with output streamed to the console. Diagnostics are parsed into the Issues navigator (a failed build switches to it); selecting an issue opens the file at the line. Run launches the product after a successful build. Stop sends SIGTERM to the process group.
- Unsaved edits are saved before a build and at quit.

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
| `src/core/` | Portable C++17, namespace `HaikuCode`, no Haiku headers: project model, `.hcproj` parser and writer, Makefile generator, build planner, diagnostic parser, process runner, C/C++ syntax highlighter (`SyntaxHighlighter`) |
| `src/app/` | `BApplication`, `main.cpp`, settings, message constants, `BuildRunner` worker thread |
| `src/ui/` | Main window, toolbar, navigators, editor area, inspector, debug area, syntax colour theme (`SyntaxTheme`) |
| `tests/` | Core unit tests with a small self-contained harness (`tests/TestHarness.h`) |
| `examples/HelloHaiku/` | Sample project and the `ProjectFile` test fixture |
| `HaikuCode.hcproj` | HaikuCode's own project file (dogfooding) |
| `resources/HaikuCode.rdef` | Application signature, version, flags |
| `Makefile`, `Makefile.host` | Haiku build (makefile-engine); host-side `test`, `syntax-check`, `clean` |
| `docs/` | Design documents (below) |

`docs/architecture.md` has the authoritative file list.

## Documentation

| Document | Contents |
|---|---|
| `docs/architecture.md` | Window layout, Xcode-to-HaikuCode mapping, components, threading model, generated Makefile, coding conventions, prior art |
| `docs/project-file-format.md` | Precise specification of the `.hcproj` text format, version 1 |
| `docs/roadmap.md` | Milestones M0 to M6 with checklists and open decisions |

## Conventions

Code follows the Haiku coding guidelines: tabs (4 columns), 80 columns, `fMember`, `sStatic`, `gGlobal`, `kConstant`, return type on its own line, two blank lines between functions. `src/core` must not include any Haiku header, so it compiles into the app on Haiku and into the test binary on the host. Every user-visible string uses `B_TRANSLATE()`. The license is MIT (`LICENSE`), chosen provisionally. The application signature is `application/x-vnd.HaikuCode`, also provisional.

## Known limitations

- Only the items in the Status table have been exercised on Haiku, on one machine; the rest is unverified there.
- The editor is a `BTextView`: no gutter, line numbers or tabs yet.
- Syntax highlighting: raw string literals are scanned like ordinary strings; a block comment that starts inside a preprocessor directive ends the directive; a `//` comment continued with a backslash is not continued; every edit copies the full text and counts lines (O(n)), fine for ordinary source sizes; the palette is light-theme only and does not adapt to a dark document colour; text being composed by an input method stays plain until confirmed (unverified on Haiku); pasting replaces the clipboard's styles with highlighting.
- No New Project assistant, no Find, no debugger, no source control.
- A child process that ignores SIGTERM blocks quitting; there is no SIGKILL escalation yet.
- `EditorAreaView::Save` writes in place, not atomically.
- No vector icon.
- Generated Makefiles do not support paths with spaces.

## Prior art

Haiku already has IDEs: [Genio](https://github.com/Genio-The-Haiku-IDE/Genio) and [Paladin](https://github.com/HaikuArchives/Paladin). Details are in `docs/architecture.md`.

## License

MIT, see `LICENSE`.
