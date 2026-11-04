# M6 plan: polish and distribution

Update, 2026-11-02 (later the same day): this plan was executed on 2026-11-02, on the Mac and in several sessions on the Haiku machine; the sections below are the plan as it was written and are not revised. These stayed open: P1, P2 and P11, which need a physical pointer or a system setting (a splitter drag, tooltips and real clicks, a dark colour scheme), the pointer and keystroke part of P10, P7, which was left as a documented limitation (a fix belongs in Markedly), and the HaikuPorts submission, which waits for the licence decision and a public repository. `docs/roadmap.md` has the state of every item. D1 (the licence of a distributed binary) was decided on 2026-11-03: commercial for now (`docs/licensing.md`). The HaikuPorts submission is set aside while that stands. Later on 2026-11-03 the owner changed the vendored Markedly code from GPLv3 or commercial to MIT or commercial: every mention below of Markedly's GPLv3 option, of a "combined MIT and GPLv3-or-commercial binary" and of the recipe's `GNU GPL v3` licence is the situation as it was when this plan was written, and the recipe's `LICENSE` is `MIT` only now (`docs/licensing.md`).

Written 2026-11-02 by reading the tree, the Haiku makefile-engine and public headers in the reference checkout, and real HaikuPorts recipes. Nothing in this plan has been executed: no catalog was generated, no recipe was built, and no source file was touched. Anything that needs a Haiku machine to be true is marked **unverified**. As everywhere in this repository: nothing here was compiled, linked or run on Haiku from the Mac that wrote it.

The milestone is delivered by `docs/roadmap.md` (the M6 checklist and the Open decisions table point here).

## Summary

| ID | Item | Size (focused days, Haiku round trips included) | Blocked by | Can run in parallel with |
|---|---|---|---|---|
| L | Localisation catalogs for the HaikuCode signature | 1.5 to 2.5 | D2 (signature, taken 2026-11-02) | G, P1 to P8 |
| R | HaikuPorts recipe (and a local `.hpkg` build) | 1 to 2 for the recipe and local build; the submission itself is waiting time | D1 licence, D2, D3 version, D4 public repository; L, G and H for a complete package | G, P-items (until the package is assembled) |
| G | User documentation (`docs/user-guide.md`) | 2 to 2.5 (text 1.5, figures 0.25 to 0.5 on Haiku) | none for the text; the figures need a Haiku session | everything |
| H | Help menu content | 0.5 | G (file name and install location) | L, P-items |
| P1 | Toolbar pane buttons after a drag-collapse | 0.25 | none | all |
| P2 | Tooltips and real clicks (verification only) | 0.25 | none; best done in the verification session V | all |
| P3 | Editor reloads files changed on disk | 1 to 1.5 | none | all |
| P4 | Markdown preview-only mode | 0.5 | none | all |
| P5 | Markdown scroll sync | 0.5 to 1 | P4 is convenient, not required | all |
| P6 | Setext headings in the colouring and the jump bar | 0.5 | none | all |
| P7 | Vendored preview's table padding | 0 to 0.5 | D8 (edit the vendored copy or fix it in Markedly) | all |
| P8 | Plural strings ("1 files") | 0.5 | best with L (same strings) | L |
| P9 | Tests: ERROR, crash, Release, build failure, queued targets (verification, plus one example project) | 0.75 | none | all |
| P10 | Project navigator and Find polish (verification of the unexercised paths; the feature gaps stay deferred) | 0.5 | none | all |
| P11 | Dark palette (verification only) | 0.25 | none | all |
| V | One consolidated Haiku verification session | 1 | all code items | none (it is the last step before packaging) |

Total: roughly 10 to 14 focused days if every item is done; the user-visible must-haves for a first release are L, G, H, R and the decisions D1 to D5, about 6 to 9 days. The estimates are guesses from the size of comparable work already done in this repository (for instance the Tests navigator, 1391 lines in one file, and the Markdown tabs), not measurements.

## Findings that shape the plan

1. **`APP_MIME_SIG` in the `Makefile` is in the wrong form for the catalog targets.** The makefile-engine (`/Users/arsatori/Sources/local/haiku-yt6801/reference/haiku/data/develop/makefile-engine`, v2.6) uses `APP_MIME_SIG` only for localisation: `CATALOGS_DIR := $(OBJ_DIR)/$(APP_MIME_SIG)` (created with a plain `mkdir`, no `-p`), `linkcatkeys -s $(APP_MIME_SIG)`, `collectcatkeys -s $(APP_MIME_SIG)`, and `catalogsinstall` copying into `$(CATALOG_INSTALL_DIR)/$(APP_MIME_SIG)`. Its own documentation (`docs/misc/makefile-engine.html`) says the value is `x-vnd.<author>-<project_name>`, and the rdef line `app_name_catalog_entry "x-vnd.HaikuCode:System name:HaikuCode"` used that bare form (with the old signature; it becomes `x-vnd.Druware-HaikuCode:System name:HaikuCode` with D2). HaikuCode's `Makefile` had `APP_MIME_SIG = application/x-vnd.HaikuCode` (the old value, which the examples below show). With that value `make catalogs` would try to `mkdir objects.*/application/x-vnd.HaikuCode` (the parent `application` does not exist, so it fails: read from the recipe, **unverified** by running it) and `catalogsinstall` would copy to `.../catalogs/application/x-vnd.HaikuCode/`, a directory the catalog loader does not look in (the loader's lookup path is not in the reference tree, which holds only the tool sources, so this half is **unverified**). The fix is one line (`APP_MIME_SIG = x-vnd.Druware-HaikuCode`, D2 being taken). The engine does not use `APP_MIME_SIG` for anything else, and `app_signature` in the rdef keeps the `application/` form.
2. **The default `make` is an unoptimised build.** The `Makefile` sets `DEBUGGER = TRUE`; the engine then adds `-g` and forces `OPTIMIZER = -O0`, and names the object directory `objects.<cpu>-<cc><ver>-debug`. Any non-empty value of `DEBUGGER`, even `FALSE`, still gives the `-debug` directory name, but only the exact value `TRUE` adds `-g -O0`. A release package needs `make DEBUGGER= OPTIMIZE=FULL OBJ_DIR=objects` (command-line variables override the makefile's assignments in GNU make). Whether the 66-source tree builds clean at `-O3` has **not** been tried on Haiku; warnings can differ at -O3, so the first release build is a verification item.
3. **Screenshots: six exist, untracked.** When this plan was written, `docs/screenshots/` held six PNG files that were not part of this work and were not yet committed (`git status` showed the directory and `docs/marketing.md` as untracked): `main-window.png`, `debugger-paused.png`, `project-find.png`, `symbols-navigator.png`, `tests-navigator.png`, `markdown-preview.png` (64 to 156 KB each, 1.4 MB in all). I did not open them; their content is inferred from their names, and whether they are to be committed is the user's call. They cover six of the user guide's tasks; the other figures still have to be captured (step G6). The screenshots the roadmap mentions as evidence (taken over SSH during verification) are not the same files unless the user says so.
4. **The repository is private** (`Druware/HaikuCode`, per the project notes of 2026-11-02). HaikuPorts recipes fetch a source archive from a public `SOURCE_URI` and check a SHA256, so a private repository blocks HaikuPorts (not a local `haikuporter` build).
5. **Genio's recipe is `haiku-apps/genio/genio-6.0.recipe`, not under `dev-util`.** It was fetched on 2026-11-02 with `gh api repos/haikuports/haikuports/contents/haiku-apps/genio/genio-6.0.recipe` and is quoted below. Other recipes read for the conventions: `haiku-apps/q/q-1.1.recipe` (a plain makefile-engine app), `dev-util/md4c/md4c-0.5.2.recipe`, `dev-util/ctags/ctags-6.1.0.recipe`, `dev-util/gdb/gdb-17.2.recipe`, `dev-vcs/git/git-2.56.0.recipe`, `games-fps/lzdoom/lzdoom-4.14.4.recipe` (for `RECOMMENDS`).
6. **Core error messages are English `std::string`s.** About 40 `error = "..."` strings in `src/core` (project file, planner, template errors) reach the console through `%error%` substitution and cannot use `B_TRANSLATE` (the core includes no Haiku header). They stay English; this is a stated limitation of L, not a bug. The strings built in `src/ui` and `src/app` are all `B_TRANSLATE`d (a grep for string literals passed to `_Log`, `SetActivity`, `SetText`, `SetLabel` and the control constructors found only empty strings and the BMenuField/BPopUpMenu internal names; not a proof, so step L1 repeats the audit with a build).

---

## L. Localisation catalogs (`x-vnd.Druware-HaikuCode`)

### What done means

- `locales/en.catkeys` exists in the repository and lists every translatable string with its context; `make catkeys` on Haiku reproduces it (apart from the fingerprint and entry order).
- A host unit test fails when a `B_TRANSLATE*` call in `src/` has no matching line in `locales/en.catkeys`, or the file has a line no call produces. It runs in `make -f Makefile.host test`, so the Mac catches drift.
- On Haiku, with a second language file present (see L7), switching the system language in the Locale preferences and relaunching shows translated menus. The English build looks exactly as before.
- Catalogs are produced as part of the packaged build (`make bindcatalogs`, see L5) and are loaded from the executable's resources without any install step.
- The strings with a count are correct for 1 (P8).

### Facts read from the tree (counts are from a regex scan, not from `collectcatkeys`, so about right rather than exact)

- 321 `B_TRANSLATE` and `B_TRANSLATE_SYSTEM_NAME` call sites in 19 `.cpp` files under `src/`, about 284 distinct (context, string) pairs.
- Contexts, one `#define B_TRANSLATION_CONTEXT` per file after `#undef`: `App` (3), `DebugAreaView` (9), `DocumentView` (3), `EditorAreaView` (3), `FindBar` (5), `FindNavigatorView` (11), `InspectorView` (6), `IssueItem` (4), `MainWindow` (174), `MarkdownPreviewView` (1), `NamePromptWindow` (2), `NavigatorView` (8), `NewProjectWindow` (9), `ProjectEditorView` (15), `ProjectNavigatorView` (5), `SourceControlNavigatorView` (16), `SymbolsNavigatorView` (13), `TestsNavigatorView` (22), `ToolBarView` (10), plus the context `System name` for the two `B_TRANSLATE_SYSTEM_NAME("HaikuCode")` window titles in `MainWindow.cpp` (lines 145 and 1213). No header uses `B_TRANSLATE`, so no context is inherited from an include.
- The rdef has `resource app_name_catalog_entry "x-vnd.Druware-HaikuCode:System name:HaikuCode";` (changed from `x-vnd.HaikuCode` with D2; the signature change was verified on Haiku on 2026-11-02: `make -j4` builds with zero warnings and `rc` accepts the rdef, `catattr BEOS:APP_SIG` on the binary prints `application/x-vnd.Druware-HaikuCode`, the app launches with the dogfood project, `roster` lists it with the new signature, `hey HaikuCode` (by name) and `hey application/x-vnd.Druware-HaikuCode` (by signature) both answer, and the saved settings (stored under the directory name `HaikuCode`, which the signature does not affect) load; `listres`, the Deskbar icon and the catalogs (none exist yet) were not re-checked), which is what the `System name` context is for.
- `LOCALES = en` is set; `LIBS = be localestub tracker`. The Locale Kit is in libbe (M1 finding), so no `-llocale`; `docs/misc/makefile-engine.html` still tells apps to add `locale`, which does not apply on this Haiku.
- Strings with `B_UTF8_ELLIPSIS` are written as adjacent literals, e.g. `B_TRANSLATE("Add Files to Project" B_UTF8_ELLIPSIS)`. The catkeys collector runs after the C++ preprocessor, so the macro is expanded; **unverified** that `collectcatkeys` handles the resulting adjacent literals inside `B_CATKEY((...))` (Haiku's own apps do use the idiom).
- How the engine collects: `$(OBJ_DIR)/$(NAME).pre` is made by `cat $(SRCS) | $(CC) -E -x c++ $(INCLUDES) $(CFLAGS) -DB_COLLECTING_CATKEYS -` (every file in `SRCS`, including the vendored `.c` files, concatenated and preprocessed as C++), then `collectcatkeys -s $(APP_MIME_SIG) ... -o locales/en.catkeys`. In collecting mode `<tools/CollectingCatalog.h>` (present in the reference headers) redefines `B_TRANSLATE` to `B_CATKEY((string), B_TRANSLATION_CONTEXT)`, so the per-file `#define` must be textually in effect, which it is because every file defines it before its first use. **Unverified:** that the concatenation of all 66 files preprocesses without a hard error (the `-` after `-E` makes the quoted includes resolve against `INCLUDES`; the vendored Markedly includes are on `SYSTEM_INCLUDE_PATHS`).
- Catkeys file format (read from `src/tools/locale/PlainTextCatalog.cpp`): first line `<archive version>\t<language>\t<signature>\t<fingerprint>`, then one line per string `original\tcontext\tcomment\ttranslated`, with `\\`, `\n`, `\t` and `\"` escaped. The collector writes from a hash map, so the order of lines is not stable between runs; the test must compare as sets.
- `make catalogs` compiles `locales/<lang>.catkeys` to `objects.*/<signature>/<lang>.catalog` with `linkcatkeys`; `make catalogsinstall` copies them to `<B_USER_NONPACKAGED_DATA_DIRECTORY>/locale/catalogs/<signature>/` (for testing); `make bindcatalogs` runs `linkcatkeys -o $(TARGET) ... -tr -l <lang>` for each language in `LOCALES`, which stores the catalogs as resources in the executable. The engine's documentation says a release should not use the non-packaged directories, and Genio's recipe runs `make bindcatalogs` after `make`. The order in which the runtime tries embedded resources and installed catalog files is **unverified** (the locale kit sources are not in the reference tree).

### Steps

1. **Audit** (host, 0.25 day). Fix `APP_MIME_SIG` in `Makefile` (finding 1). Grep `src/ui` and `src/app` for user-visible literals that bypass `B_TRANSLATE` (toolTips, window titles, `BAlert` buttons, `BString` literals, `SetToolTip`). Decide on `B_TRANSLATE_COMMENT` for the short ambiguous strings: `Run`, `Stop`, `Debug`, `Ready`, `Clear`, `Symbols`, `Tests` (verb versus noun), `Commit`, `Find`, `Replace`, `Project`. Files touched: `Makefile`, the `src/ui/*.cpp` files that need a comment or a missed `B_TRANSLATE`.
2. **Collect on Haiku** (0.25 day). Sync the tree (`tar -m`, see the project notes), `make catkeys`, copy `locales/en.catkeys` back to the Mac and commit it. Expected: a few hundred lines, header `1\tenglish\t<signature>\t<fingerprint>`, a `System name\t` line for "HaikuCode". If `collectcatkeys` fails on the concatenated sources, the fallback is a `CATKEYS_SRCS` list of just the files that use `B_TRANSLATE` (the 19 files above plus their headers), which means overriding the `.pre` rule in the `Makefile` (a rule defined after the engine include replaces the engine's recipe with a warning; **unverified** that GNU make accepts it quietly).
3. **Sync test** (host, 0.5 day, about 150 lines of C++ in `tests/test_Catkeys.cpp`; added to `tests/Makefile` the way `test_DogfoodProject.cpp` is, which already reads files from the source tree with `SourcePath`). It scans `src/**/*.cpp` for `#define B_TRANSLATION_CONTEXT "X"` and for `B_TRANSLATE(`, `B_TRANSLATE_CONTEXT(`, `B_TRANSLATE_COMMENT(`, `B_TRANSLATE_ALL(` and `B_TRANSLATE_SYSTEM_NAME(`, concatenates the following adjacent string literals (and `B_UTF8_ELLIPSIS` as the three bytes `E2 80 A6`), unescapes C escapes, and compares the set of (original, context) with the set read from `locales/en.catkeys` (skipping line 1, splitting on tabs, unescaping the catkeys escapes). It also checks that every other `locales/*.catkeys` has the same keys as `en.catkeys` with a non-empty translation, so a new string breaks the build of the translations as well. Failure messages name the file, the string and the direction of the drift. It does not recompute the fingerprint. The scanner is deliberately simple and is itself tested on a few fixed snippets (multi-line literal, ellipsis macro, escaped quote, `B_TRANSLATE_SYSTEM_NAME`).
4. **Plural strings** (P8, 0.5 day, same sitting as step 1): see P8.
5. **Build integration** (0.25 day). No new `Makefile` rule is needed: `make catalogs`, `make catalogsinstall` and `make bindcatalogs` exist. Document the three commands in `README.md` (Build and test) and `docs/architecture.md` ("User-visible strings" row). For the recipe use `make bindcatalogs` (as Genio does) so nothing has to be installed into a catalog directory.
6. **A second language as proof** (0.5 day with the user's choice of language; the user speaks for which). `locales/<lang>.catkeys` copied from `en.catkeys` with the translations filled in, `LOCALES = en <lang>`. Without a real second language the catalog loading path is unproven, so even a partial test translation (a handful of menu names) is worth doing before the release. Translating all ~284 strings is a separate cost the user may want to give to a translator.
7. **Verify on Haiku** (in session V): language switch in the Locale preferences and relaunch; both `bindcatalogs` and `catalogsinstall` paths; the window title with the system-name context; a count string with 1 and 2.

### Risks

- The catalog is keyed on the signature (D2): changing the signature later invalidates every `.catkeys` header and the rdef catalog entry. D2 is taken (`x-vnd.Druware-HaikuCode`, 2026-11-02), so the catalogs are generated with the final signature.
- The `catalogsinstall` target nests the signature in a directory name; with the fixed signature it is the plain form. **Unverified.**
- Strings that carry a `%name%` placeholder are replaced with `ReplaceFirst`; translators must keep the placeholders, which no tool checks. The sync test could also compare the placeholder sets of each translation with the English one (cheap, add it).
- Strings produced in the core stay English (finding 6), as does gdb's, make's, git's and the compiler's output.

---

## R. HaikuPorts recipe

### What done means

- `haikucode-<version>.recipe` builds with `haikuporter` on Haiku from a tagged source archive, produces `haikucode-<version>-1-x86_64.hpkg` that installs, shows up in the Deskbar menu, launches, opens a project and builds `examples/HelloHaiku`. Not yet submitted: the submission is a pull request to `haikuports/haikuports` that the user must make, and it needs D1 and D4 settled.
- The recipe is committed in this repository (suggested path `packaging/haikucode.recipe`, so the sources and the recipe stay in step; HaikuPorts holds its own copy).

### The reference recipe, quoted (Genio, `haiku-apps/genio/genio-6.0.recipe`, fetched 2026-11-02)

Fields and conventions seen there, verbatim where short:

- `SUMMARY="The Haiku IDE"`; `DESCRIPTION="Genio is a native and fully functional IDE for the Haiku. Some of the features ..."` (a bullet list, lines ending in `\`).
- `HOMEPAGE="https://codeberg.org/Genio/Genio/releases"`, `COPYRIGHT="2022-2026 The Genio Team"`, `LICENSE="BSD (3-clause)` and `MIT"` on a second line (two licences = two lines), `REVISION="1"`.
- `SOURCE_URI="https://codeberg.org/Genio/Genio/archive/v$portVersion.tar.gz"`, `CHECKSUM_SHA256="d43e83f5...b4db"`, `SOURCE_FILENAME="Genio-v$portVersion.tar.gz"`, `SOURCE_DIR="genio"`.
- `ARCHITECTURES="all !x86_gcc2"`, `SECONDARY_ARCHITECTURES="x86"`.
- `PROVIDES=` `genio$secondaryArchSuffix = $portVersion` and `app:Genio = $portVersion`.
- `REQUIRES=` `haiku$secondaryArchSuffix`, `gcc${secondaryArchSuffix}_syslibs_devel`, `noto_emoji`, `cmd:clangd >= 17`, and `lib:` entries for its libraries.
- `BUILD_REQUIRES=` `haiku${secondaryArchSuffix}_devel` and `devel:` entries; `BUILD_PREREQUIRES=` `makefile_engine`, `cmd:gcc$secondaryArchSuffix`, `cmd:make`.
- `BUILD()`: `make OBJ_DIR=objects BUILDHOME=`finddir B_SYSTEM_DEVELOP_DIRECTORY` $jobArgs` then `make bindcatalogs OBJ_DIR=objects BUILDHOME=...`.
- `INSTALL()`: `install -m 0755 -d "$appsDir"`, `install -m 0755 -t "$appsDir" app/Genio`, data under `$dataDir/Genio`, `mkdir -p $docDir` and `cp -r documentation/* $docDir/`, and finally `addAppDeskbarSymlink $appsDir/Genio`.

Other verified conventions: licence names are literal strings ("MIT" in md4c; "GNU GPL v2" in ctags; "GNU GPL v3" in `sys-apps/sed`; gdb-17.2 lists "GNU GPL v2" and "GNU GPL v3" on two lines); an optional runtime dependency uses `RECOMMENDS="..."` with a trailing comment (lzdoom: `lib:libopenal$secondaryArchSuffix # Optional, required for in-game audio`); `git` provides `cmd:git`, `gdb` provides `cmd:gdb`, `ctags` provides `cmd:ctags`; a pre-release version can be spelled with a tilde in the file name (`thememanager-1.0~git.recipe`); `makefile_engine` is a prerequisite package name in `q-1.1.recipe` and `genio`; no `haikucode` directory was seen in `haiku-apps` or in the first 80 entries of `dev-util` (a name collision has not been ruled out beyond that).

### Draft for HaikuCode (to be tested, nothing here has been built)

| Field | Proposed value | Status |
|---|---|---|
| `SUMMARY` | "An Xcode-style IDE for Haiku" | the rdef `long_info` says "HaikuCode: an Xcode-style IDE for Haiku" |
| `DESCRIPTION` | From `README.md`'s first paragraph: navigator, editor with jump bar and highlighting, build and run through generated makefiles, gdb debugging, project-wide find and replace, symbols (ctags), git status and commit, unit-test targets with a Tests navigator, Markdown tabs with a live preview | to write; must stay factual, no claim beyond the Status table |
| `HOMEPAGE` | the public repository URL | blocked by D4 (the repository is private) |
| `COPYRIGHT` | `2026 HaikuCode contributors` / `2026 Druware Software Designs` / `2016-2026 Martin Mitáš` (one per line) | from `docs/licensing.md` |
| `LICENSE` | see the blocking decision D1; with option A: `GNU GPL v3` and `MIT` on two lines | **blocking** |
| `REVISION` | `1` | |
| `SOURCE_URI` / `CHECKSUM_SHA256` / `SOURCE_DIR` | a release archive of a public tag, its SHA256, the unpacked directory name | blocked by D4 and D3 |
| `ARCHITECTURES` | `!all x86_64` for the first recipe (the only architecture the code has been built on); widen after a build on x86 and others. `x86_gcc2` is out: the code is C++17 | decision D6 |
| `PROVIDES` | `haikucode = $portVersion` and `app:HaikuCode = $portVersion` | from the Genio pattern |
| `REQUIRES` | `haiku`, the C++ runtime package (Genio lists `gcc${secondaryArchSuffix}_syslibs_devel`; whether the plain `gcc_syslibs` suffices for a program that only links `libstdc++` is **unverified**), and what Product > Build needs at run time, see below | |
| `RECOMMENDS` | `cmd:gdb`, `cmd:ctags`, `cmd:git`: HaikuCode degrades without each of them (a hint in the console; the Symbols navigator falls back to the built-in scanner; the Source Control navigator shows an error), so soft is right; versus `REQUIRES`, which would pull in three packages | decision for the user (D6) |
| `BUILD_REQUIRES` | `haiku_devel` only. `cppunit_devel` is **not** needed: HaikuCode never links cppunit, only the projects it builds with the `unit-test` target type do (`docs/architecture.md`, "Unit tests"). The vendored md4c is compiled from `third_party`, so no `devel:libmd4c` | |
| `BUILD_PREREQUIRES` | `makefile_engine`, `cmd:gcc`, `cmd:make` (Genio lists only those two and builds C++ with them, so `cmd:g++` is probably not needed as a separate entry); `cmd:xres`, `cmd:rc` and `cmd:mimeset` are part of the base system, not separate packages | **unverified** in a haikuporter chroot |
| `BUILD()` | `make DEBUGGER= OPTIMIZE=FULL OBJ_DIR=objects $jobArgs` then `make bindcatalogs DEBUGGER= OBJ_DIR=objects` (finding 2: the `Makefile`'s `DEBUGGER = TRUE` would otherwise build `-O0 -g`; finding on `BUILDHOME`: Genio passes it, HaikuCode's `Makefile` resolves the engine with `finddir B_SYSTEM_DEVELOP_DIRECTORY` itself, which should work in a chroot but is **unverified**) | |
| `INSTALL()` | `mkdir -p $appsDir`, `cp objects/HaikuCode $appsDir`, `mkdir -p $docDir`, `cp docs/user-guide.md $docDir/` (and the figures, G), licence files, then `addAppDeskbarSymlink $appsDir/HaikuCode` | `$docDir` and `addAppDeskbarSymlink` are used by Genio's recipe; the exact directory `$docDir` expands to (`documentation/packages/haikucode`) is from memory and **unverified** |
| Licence files | The package must carry `third_party/markedly/COPYING`, `third_party/markedly/LICENSE` (the GPLv3 text) and `third_party/markedly/kit/third_party/md4c/LICENSE.md` (md4c asks that its notice accompany copies) next to the app, e.g. in `$docDir` | `docs/licensing.md` |

What Product > Build needs on the user's machine at run time (read from `src/core/MakefileGenerator.cpp` and `BuildPlanner.cpp`, which emit `gcc`, `g++`, `ar`, `xres`, `mimeset`, and run `make`): `cmd:make`, `cmd:gcc`, `cmd:g++`, `cmd:ar` (binutils) plus the system's `xres` and `mimeset`; the generated makefile does not include the makefile-engine. These belong in `REQUIRES` (without a compiler the IDE cannot do its main job), or the first-run experience is a build failure. The names of the packages that provide them (`cmd:g++`, `cmd:ar`) are **unverified**.

Version: the `app_version` resource in `resources/HaikuCode.rdef` is `major = 0, middle = 1, minor = 0, variety = B_APPV_DEVELOPMENT`; `README.md` calls this "the first drop (version 0.1.0, milestone M0)". The recipe version has to match what the rdef says (`portVersion` is the file name's version); a first release would more honestly be `0.1.0` with `variety = B_APPV_BETA` (or `~beta1`), see D3.

### Steps

1. Settle D1 to D4 (nothing below can be finished without them; the draft can be written first).
2. Fix the release build path (finding 2): decide between documenting `make DEBUGGER= ...` in the recipe or giving the `Makefile` a `RELEASE` switch (`DEBUGGER ?= TRUE` is not enough because the engine tests only the exact value `TRUE`; `ifneq ($(RELEASE),)` then `DEBUGGER =` is). Prefer the recipe-only form, which needs no source change. Files: `packaging/haikucode.recipe`.
3. Build a release locally on Haiku with `make DEBUGGER= OPTIMIZE=FULL OBJ_DIR=objects -j4` and run the app; check the zero-warnings claim at `-O3` and the binary size (**unverified**).
4. Write the recipe, install `haikuporter` on the box if it is not there (**unverified** whether it is), build the package from a local source archive of the tagged tree (`SOURCE_URI` can point at a `file://` archive for the local build; **unverified** that haikuporter accepts it, otherwise `haikuporter --local`-style options apply), install the `.hpkg` with `pkgman install` from the local file and run the check list in V.
5. Tag the release in git, publish the archive, fill `SOURCE_URI` and `CHECKSUM_SHA256`, then open the pull request (the user does this).

Alternative if HaikuPorts has to wait: a hand-built `.hpkg` (the `package` command and a `.PackageInfo`) attached to a GitHub release. It is cheaper but is still a distribution of a combined MIT and GPLv3-or-commercial binary, so D1 applies in exactly the same way, and the tool usage is **unverified** here.

### Risks

- D1 (licence) and D4 (private repository) can stop this item completely. HaikuPorts recipes need open-source licences and a public archive.
- Building in the haikuporter chroot differs from building on the box: `finddir`, `makefile_engine`, `STDCPPLIBS` and the `-lbe -llocalestub -ltracker` link are all untested there.
- The C++17 requirement excludes gcc2 and the first recipe is for one architecture only; `ARCHITECTURES` claims must not go beyond what was built.
- Release optimisation (-O3) has never been run on this code base.

---

## G. User documentation (`docs/user-guide.md`)

### What done means

- `docs/user-guide.md` exists, written by task, reads correctly as plain Markdown and in HaikuCode's own preview, and every statement in it is either in the verified list of `README.md`'s Status table or is marked "not verified on Haiku" in the text (same honesty rule as the README).
- Figures exist as PNG files taken from the real application on Haiku (`docs/screenshots/` today), each referenced with alt text that stands alone, because the vendored preview shows images as `[Image: alt]` (a known limitation) and the guide must be readable that way.
- `README.md`'s Documentation table lists the guide; `docs/architecture.md` is not duplicated, only linked.

### Outline by task

1. **Getting started**: install (the package or `make`), the four-pane window (Navigator, Editor, Inspector, Debug area) and the toolbar, the pane toggle buttons and menus (View), keyboard shortcuts table (Cmd+1 to Cmd+8 for the navigators, Cmd+U test, Opt+Cmd+R debug, Shift+Cmd+F find in project, Shift+Cmd+N new project, Shift+Cmd+P Markdown preview; source: `MainWindow.cpp` menu construction).
2. **Open or create a project**: File > New Project (the four templates; the signature auto-fill), File > Open, drag a `.hcproj` onto the window, reopen-last-project behaviour (`App::ReadyToRun`), the Project navigator, groups and files, Add Files, New Group, New File, Remove from Project, Delete Group (the last three "not exercised on Haiku" until V does it), the `.hcproj` format by pointer to `docs/project-file-format.md`.
3. **Edit**: tabs and close boxes, gutter, current-line highlight, syntax highlighting (languages), the jump bar, Find bar (Find Next/Previous, Use Selection for Find, Match case, Replace All), Go to Line, save (atomic save keeps attributes), the Inspector (file info and target membership), `.rdef` files.
4. **Build and run**: schemes and configurations, Product > Build, Clean, Run, Stop, the Issues navigator and inline annotations, console output and the console input line, Build Settings editor (View > Project Settings), what the generated `Makefile` is and where (`build/<Target>-<Config>/Makefile`), what the tool chain must provide (gcc, g++, make, ar).
5. **Debug**: Product > Debug, breakpoints (gutter click, Breakpoints navigator, persistence), the Debug navigator and Variables, Continue, Pause, the three steps, Stop Debugging, the gdb requirement and the `pkgman install gdb` hint, limitations (no expandable variables, no watchpoints).
6. **Find in the project and symbols**: Find navigator (plain text, Match case, Replace All leaves edits unsaved in tabs), Symbols navigator (ctags versus the built-in scanner fallback, the Filter field).
7. **Source control**: the Source Control navigator (branch, changed files with badges, commit of the selected files), not a git client (no diff, pull, push, branch).
8. **Tests**: `unit-test` target type, File > New Unit Test Target, the generated runner and its output protocol in one paragraph, Tests navigator and Product > Test (Cmd+U), the cppunit requirement (`pkgman install cppunit_devel`, needed by the projects, not by HaikuCode).
9. **Markdown**: `.md` tabs, editor beside live preview, soft wrap, View > Hide/Show Markdown Preview, what the preview supports (CommonMark plus GFM tables, strikethrough, task lists, autolinks; no footnotes, front matter or math; images and links other than http/https/mailto not loaded or opened), the table padding quirk.
10. **Settings, files and troubleshooting**: where settings live (`B_USER_SETTINGS_DIRECTORY/HaikuCode/settings`), window frame and pane state, the Known limitations list reduced to what a user hits, where to report problems (needs D4), version and licence pointers (D1).

### Figures

Six screenshots already exist in `docs/screenshots/` (untracked, finding 3): the main window (getting started), the debugger paused (debug), project find (find), the symbols navigator (symbols), the tests navigator (tests) and a Markdown preview (Markdown). Not covered, to capture on Haiku in session V from the final build (the capture command on Haiku is **unverified**; it is not recorded in the tree): the New Project window, an issue annotation with the Issues navigator, the Source Control navigator with changed files, the navigator tab strip close-up. Before any of them go into the guide, check each against the final build (a screenshot of an older build would show old toolbar icons or an old tab order) and look for anything in them that should not be published (paths, user names, host names). Figures go under `docs/images/` or stay in `docs/screenshots/`; the user decides the directory (the guide references whatever is chosen). Repository growth is about 1.4 MB for the six plus about 0.5 MB for four more.

### Steps

1. G1: write the outline into a skeleton and decide the file name (`docs/user-guide.md`) and the install location (finding for H). 0.25 day.
2. G2 to G5: write sections 1 to 10 from `README.md`'s Status table and `docs/architecture.md`, task by task, repeating no more than a paragraph of architecture. Each claim carries the same verified/unverified wording as the Status table. 1.5 days.
3. G6: reuse the six existing screenshots after checking them, capture the four missing ones in V, add alt text to every figure. 0.25 to 0.5 day, the capture needs Haiku and the final build.
4. G7: cross-check the shortcut table against `MainWindow.cpp` and the menu once more in V (a mismatch would be a documentation bug). 0.25 day.
5. Optional later: produce `user-guide.html` at package time with `md2html` from HaikuPorts' md4c (`cmd:md2html`; a build-time dependency to be added) so the guide can be opened in WebPositive with its images. Not needed for the first release if H opens the Markdown file in HaikuCode (see H).

### Risks

- The guide is the document most likely to go stale; keep each task section short and link to `docs/architecture.md` and `docs/project-file-format.md` rather than restating.
- Unverified features must be labelled; several items in the Status table are explicitly unexercised (tooltips, physical clicks, Add Files, Remove from Project, Delete Group, the dark theme).
- The Markdown preview cannot show the figures; the text must stand without them.

---

## H. Help menu content

### What done means

- Help > HaikuCode Help is enabled (today `MainWindow.cpp` line 959 is `AddDisabledItem(menu, B_TRANSLATE("HaikuCode Help"))`) and shows the user guide. If the guide cannot be found, the console says where it looked, instead of silently doing nothing.
- Help > About HaikuCode is unchanged except its text: `App::AboutRequested` shows a `BAlert` whose text says "Distributed under the terms of the MIT License." That sentence will be wrong or incomplete after D1 and must be updated with the licence decision, the version (read from `be_app->GetAppInfo` / the rdef rather than a second copy; a `BAlert` is enough; Haiku's `BAboutWindow` would give the standard layout with a licence list and credits, but its header is `headers/private/interface/AboutWindow.h` in the reference tree, i.e. private, so it is out under the public-API rule).

### Options (cheapest first)

| Option | How | Cost | Verdict |
|---|---|---|---|
| A. Open the guide in a HaikuCode tab | Post the existing open-file message (`kMsgOpenRef`) with an `entry_ref` to the installed `user-guide.md`; the Markdown tab shows it beside the live preview | about 40 lines in `MainWindow.cpp` and `Messages.h` (one new message, one menu item, a lookup function) | **Recommended for the first release.** Needs no other application, uses the feature that was just built (dogfooding), nothing to keep in sync in C++. Weaknesses: the preview does not load images, and the file opens editable (a typed character marks the tab modified; there is no read-only tab mode) |
| B. Open with the preferred application | `be_roster->Launch(&ref)` on the file, or `Launch("text/html", 1, &url)` with a `file://` URL for an HTML build of the guide | about 30 lines | Depends on which application the system has registered as preferred for `text/x-markdown` or `text/markdown`, which is **unverified** (plain text would probably go to StyledEdit). HTML needs the build-time conversion (G, optional step) and then WebPositive shows the images. A good second step, not the first |
| C. Embed the text in a `BTextView` window | the guide as a string in C++ or a resource | 150+ lines and the text would have to go through `B_TRANSLATE` or stay English-only | Rejected: duplicates the guide and bloats the catalog |
| D. Embed the guide as a resource | rdef `import`, read back with `BResources` | unknown | Not investigated; would remove the path search, but whether `rc` can import a file into a resource that way was **not checked** |

### Steps (option A)

1. Add `kMsgShowHelp` to `src/app/Messages.h` and the menu item to `MainWindow::_BuildMenuBar` (replace `AddDisabledItem`), keeping the `B_TRANSLATE("HaikuCode Help")` string so no catalog entry changes.
2. Add a lookup function in `MainWindow.cpp` that tries, in order: `<B_SYSTEM_DOCUMENTATION_DIRECTORY>/packages/haikucode/user-guide.md` (the packaged location, from the recipe's `$docDir`, **unverified**), `<B_USER_NONPACKAGED_DOCUMENTATION_DIRECTORY>/haikucode/user-guide.md`, and `<directory of the executable>/../docs/user-guide.md` (a source checkout's `objects.*/HaikuCode`, which is how the box runs it today). `B_SYSTEM_DOCUMENTATION_DIRECTORY`, `B_SYSTEM_NONPACKAGED_DOCUMENTATION_DIRECTORY` and `B_USER_NONPACKAGED_DOCUMENTATION_DIRECTORY` all exist in `FindDirectory.h` of the reference headers; `find_directory()` is public.
3. On success, send the entry_ref through the same path as File > Open (`kMsgOpenRef`); on failure, log the first path tried and the others.
4. Make the About text and version come from one place; update after D1 and D3.
5. Host test: none is possible for the path lookup (it uses Haiku API). Keep the search order in a small pure function in `src/core` (`std::vector<std::string> HelpSearchPaths(...)` taking the directory strings as arguments) and test the order on the host; the Haiku side only calls `find_directory`. 0.1 day of the 0.5.
6. Verify in V: the item opens the guide from a source checkout and from the installed package, including the Shift+Cmd+P toggle on that tab.

### Risks

- The packaged documentation path is from memory of the Haiku packaging layout and from Genio's `$docDir` use; check on the installed package.
- An editable help tab can be modified and saved by mistake; acceptable for a first release, a read-only flag would be a later improvement.
- If D1 ends in "GPLv3 for the binary", the About text must say so.

---

## Polish follow-ups

Each lists what done means, steps and files, size, risks and what needs Haiku. All are independent of L, R, G and H except where stated.

### P1. Toolbar pane buttons after a drag-collapse

- Done means: dragging the splitter of the Navigator, Inspector or Debug area until the pane collapses (or back out) updates its toolbar toggle button immediately, without a toggle.
- Facts: `MainWindow::_UpdatePaneButtons()` (`MainWindow.cpp`, about line 1129) is called only after `SetItemCollapsed()`; `BSplitView` has no public notification. `BSplitView::MouseUp` and `MouseMoved` are virtual in the public header (`SplitView.h`), so a subclass can see the drag. **Unverified:** that a drag-collapse takes effect by the time `MouseUp` returns (the `BSplitView` source is not in the reference tree), and that `IsPaneVisible()` (which reads the layout item's visibility) reflects it by then.
- Steps: a small `PaneSplitView : BSplitView` in `src/ui` overriding `MouseUp`, calling the base, then posting `kMsgPanesChanged` to the window (new message); the window handles it by `_UpdatePaneButtons()`. Fallback if the state lags: post it with a short `BMessageRunner` delay. About 40 lines; the three split-view constructions in `MainWindow` change from `BSplitView` to the subclass.
- Size: 0.25 day. Risk: low. Verify on Haiku by dragging a splitter (real mouse) and reading the buttons; the same session closes P2.

### P2. Tooltips and real clicks

- Done means: the tooltips of the toolbar buttons, the Debug area buttons and the navigator tabs show on hover, and a physical click works on each (navigator tab, editor tab close box, toolbar and Debug area buttons, breakpoint gutter).
- Steps: no code. Use the real pointer (the previous checks drove the app with `hey` and scripted messages, which skipped hover and click handling). If a tooltip fails, the cause is in `IconButtons` or `NavigatorTabView::GetToolTipAt()`; the private `ToolTip.h` must not be used (project notes). Size 0.25 day inside V.

### P3. Editor reloads files changed on disk

- Done means: when a file that is open in a tab changes on disk (git checkout, another editor), an unmodified tab reloads silently keeping the caret and scroll position, and a modified tab asks "Reload and discard your edits" or "Keep your version"; saving over a changed file warns instead of overwriting. Own saves (atomic rename) never trigger it.
- Facts: public API available in the reference headers: `watch_node(const node_ref*, uint32 flags, BMessenger)` with `B_WATCH_STAT` and the `B_STAT_CHANGED` notification (`NodeMonitor.h`), or comparing the modification time when the window is activated (`BWindow::WindowActivated`) and before a save. The save path (`DocumentView`, atomic rename with attribute copy) replaces the node, so a node watch on the old node ref would see a removal, not a stat change; a watch must be re-established after each save, or watch the directory. Node-monitor limits per team exist (**unverified** number).
- Recommendation: first the cheaper mtime check on window activation and before save (about 120 lines in `DocumentView`/`MainWindow`: store the mtime at load and after each save; a pure helper `FileChange::Classify(oldMtime, newMtime, modified)` in `src/core` with unit tests for the decision table). Add node monitoring only if the activation check proves too coarse.
- Size: 1 to 1.5 days. Risks: false positives after our own saves (attribute writes change `mtime`), a conflict dialog during a build that rewrites a generated file (not a source file), the caret and scroll restore in a `BTextView` after `SetText`. Verify on Haiku: edit the file with `echo >>` over SSH while open, then activate the window; also git checkout of another branch.

### P4. Markdown preview-only mode

- Done means: View offers Editor and Preview (today), Editor only, Preview only for the current Markdown tab; the choice is remembered in the settings like the existing Hide/Show.
- Steps: in `DocumentView` and `EditorAreaView`, replace the boolean preview setting by a three-state value (`src/app/Settings.{h,cpp}`: old settings files with the boolean must still load, a compatibility test in the core is cheap); change the View menu item to three items. About 80 lines. 0.5 day. Risk: the Find bar and Go to Line act on the editor, which is hidden in preview-only mode: define that these switch back to the split view. Verify on Haiku.

### P5. Markdown scroll sync

- Done means: scrolling or moving the caret in the editor scrolls the preview to the corresponding place, within about a heading's accuracy.
- Facts: `markedly::PreviewView` is a `BTextView` subclass (`third_party/markedly/haiku/src/PreviewView.h`), so the wrapper can call `ScrollToOffset`/`ScrollTo` without editing vendored code. There is no source map from the preview back to editor lines. Options: proportional (scroll fraction of the editor to the same fraction of the preview; simple and wrong on long code blocks and tables), or heading anchors (the editor's headings come from the jump bar's scanner; the preview's heading offsets are found by searching the preview's text for the heading text in document order; right at each heading, interpolated between).
- Recommendation: headings with proportional interpolation between them; about 100 lines in `MarkdownPreviewView` plus a pure helper in `src/core` mapping (line, headings) to a fraction, with tests. 0.5 to 1 day. Risk: duplicate heading text (match in order, not by content), a re-render resets the scroll (the preview is re-rendered 400 ms after typing; the wrapper has to restore the position, which the current code may not do). Verify on Haiku with `README.md`.

### P6. Setext headings in the colouring and the jump bar

- Done means: a line of text followed by a line of `=` (level 1) or `-` (level 2) is coloured as a heading and listed in the Markdown jump bar, with the same rules the preview (md4c, CommonMark 0.31.2) applies.
- Steps: the line-based Markdown scanner in `src/core/SyntaxHighlighter.cpp` and `SymbolScanner.cpp` need one line of look-ahead; the conditions that make `---` a thematic break or a table delimiter instead (blank previous line, previous line a table row or list item, a fence or code block open) must be handled or at least documented as a heuristic (the README already calls the colouring a heuristic). Add cases to `tests/test_SyntaxHighlighter.cpp` and `tests/test_SymbolScanner.cpp`, including the `---` after a paragraph, after a blank line and inside a fenced block. 0.5 day, host only, small Haiku check in V. Risk: the incremental highlighter re-scans line by line (O(n) per edit); look-ahead must not break its incremental invariants (re-scan the previous line when a following line changes).

### P7. The vendored preview's table padding

- Done means: a table with very long cells no longer renders as many wrapped rule lines before its text.
- Facts: the padding is in Markedly's code (`third_party/markedly/kit/src/PreviewText.cpp`, `layoutTable` and `tableRule`), vendored byte for byte; `docs/licensing.md` and `PROVENANCE.md` forbid editing it except by listing the edit in `PROVENANCE.md`, "Local edits". Options: (a) leave it as a documented limitation (today); (b) fix it in Markedly (the author's own repository) and re-vendor, updating `PROVENANCE.md` with the new commit; (c) a local edit recorded in `PROVENANCE.md`. Recommendation: (b), because the fix benefits Markedly too and keeps the vendored copy unmodified. Decision D8. Size 0 to 0.5 day on this side (the Markedly side is separate). Verify on Haiku with a README-style table with 200-character cells.

### P8. "1 files" and other count strings

- Done means: every message with a count reads correctly for 1 and for 2 or more, in English and in translations.
- Sites (from the grep for `%count%` and friends): `FindNavigatorView.cpp:412` ("%count% matches in %files% files"), `MainWindow.cpp:2362` ("Replaced %count% occurrences in %files% files."), `MainWindow.cpp:2663` and `2669` ("Build failed (%errors% errors, %warnings% warnings)" and "Build Failed (%errors% errors)"), `SymbolsNavigatorView.cpp:428` ("%count% symbols"), `TestsNavigatorView.cpp:1282` and `1311` ("Running %count% tests", "%count% tests"), and the "Tests: %passed% passed, %failed% failed, ..." line at `MainWindow.cpp:2869`, which is fine because its numbers are labels, not nouns.
- Facts: `BStringFormat` (`StringFormat.h`, public, libbe) takes an ICU message pattern and one `int64`: `BStringFormat format(B_TRANSLATE("{0, plural, one{# symbol} other{# symbols}}")); format.Format(text, count);`. This is the approach Haiku's own applications use; the header shows the class, the pattern syntax is ICU's and is **unverified** in this tree. Messages with two counts ("N matches in M files") cannot use one `BStringFormat`; reword to one noun ("Matches: %count%" and "Files: %files%" as two separately translated fragments) or reword to "%count% matches" with the file count in a second fragment.
- Steps: change the 6 to 8 sites; keep `NumberText()`'s grouping if the pattern's `#` does not group the same way (it will use the locale's, which is better, but then `NumberText` is redundant at those sites); regenerate `en.catkeys` (L). Do it before L2 so the first `en.catkeys` already has the plural patterns. 0.5 day. Verify on Haiku with counts of 0, 1 and 2.

### P9. Tests: ERROR path, a crashing test, a target that fails to build, queued targets, Release, SIGKILL escalation

- Done means: each of these has been run on Haiku once and the outcome is recorded in the roadmap and README (pass, or the bug found and fixed).
- Steps: an `examples/UnitTestDemo` project (a `unit-test` target with passing, failing, crashing (null write) and hanging (infinite loop) tests, and a second target) so the paths can be run repeatedly, plus the runs: crash gives `ERROR` and the status mark and the activity text; a syntax error in the test file fails the build through the normal build path; two targets queued; Release scheme with Cmd+U; Stop during the hanging test to exercise the escalation to SIGKILL. About 0.5 day for the example (the project file can be produced with `CreateUnitTestTarget`) and 0.25 day of runs in V. Requires `cppunit_devel` on the box (installed on 2026-11-02). Risk: a crashing test under gdb or the Haiku crash reporter opens the Debugger window, which blocks the run; note it in the guide. If the example is not wanted in the tree, do the same in a scratch project and only record the results. Concurrency (running several runners at once) is a feature, not a polish item, and stays deferred.

### P10. Project navigator and Find polish

- Done means: the unexercised paths in the Status table are exercised once on Haiku and their rows updated; deferred feature gaps are named, not hidden.
- Verification only, in V: Add Files to Project (inside the project directory), Remove from Project, Delete Group; Match case on in Find in Project; multi-match Next/Previous in the Find bar; opening the Find menu by mouse and the Shift+Cmd+F keystroke; the invocation of Project navigator items by a physical double-click.
- Features that stay deferred unless the user asks (each is a roadmap item with its own size, none in M6's must-haves): regular expressions and whole-word in Find (the POSIX `regex.h` is among the public headers of the reference tree, so a core `ProjectSearch` extension is feasible, about 1 day with tests), replace a subset of the matches (about 1 day, new UI), incremental symbol index and prototypes (0.5 to 1 day), Source Control diff view and pull/push/branch/discard (several days), the current-line tint of a wrapped Markdown line (0.25 day).

### P11. Dark palette

- Done means: with a dark document background the editor colours (C++, rdef, Markdown) and the preview are readable; the rows in the Status table lose "unverified".
- Steps: no code expected. Change the system colours on the box (Appearance preferences; whether R1/beta6 hrev60299 ships a dark colour preset is **unverified**, otherwise set the document background and text colours manually), relaunch (`SyntaxTheme::_IsDarkDocument()` decides from the document background), and capture the editor and the Markdown tab; also check the gutter, the line tint, the issue annotations and the icons on a dark panel (the navigator and toolbar icons are drawn for light panels and were never seen on dark). Restore the colours afterwards. 0.25 day in V. Risk: icon contrast on dark could need new glyph variants (not estimated).

---

## V. Consolidated Haiku verification session

One session with the final build, after the code items, before packaging. It closes at once: P1, P2, P9, P10, P11, L7, H step 6, G6/G7 (figures and shortcut cross-check), the release (`-O3`) build, and R step 4's install check. Procedure: sync with `tar -m` (the box's clock lesson), build, drive with `hey` where it works and with the physical pointer where the item is about clicks or tooltips, record each result in the matching roadmap row and in the README Status table. Anything that fails goes back as a bug before the release, not as a footnote.

---

## Suggested sequence

0. **Decisions** (cost: the user's time, no work): D2 is taken (2026-11-02; it changes the Makefile, rdef, `App.h`, the `.hcproj` and the catalog name), then D1, D3, D4, D5. Until D1 and D4 are answered, R can only be drafted.
1. **In parallel, no dependencies between them**: L (after D2) with P8; G text (G1 to G5); P1; P3; P4 then P5; P6; P7's decision. These touch different files (`Makefile`/`locales`/`src/ui` strings; `docs`; `MainWindow` pane code; `DocumentView`; `Settings`/`EditorAreaView`; `SyntaxHighlighter`/`SymbolScanner`). The one overlap to watch: P1, P4 and H all touch `MainWindow.cpp` and `Messages.h`, and L step 1 touches many `src/ui` files for comments; serialise the merges or give them to one implementer in turn.
2. **H** once G has fixed the file name and install location.
3. **P9's example project**, any time.
4. **V**, the single Haiku session.
5. **R** (packaging): needs D1 to D4, L (for `bindcatalogs`), G and H (for what `INSTALL()` copies), and V's release-build finding. Then the tag, the archive, the checksum and the pull request.

Items that can run fully in parallel with each other because they share no file: L plus G plus P6 plus P3 plus P7 (decision). The longest chain is D2, L, V, R.

## Decisions only the user can make

| ID | Decision | Options | Blocks |
|---|---|---|---|
| D1 | Licensing for distribution | A: distribute the combined binary under the GPLv3 (the recipe lists `GNU GPL v3` and `MIT`; the package carries Markedly's `COPYING`/`LICENSE` and md4c's notice; HaikuCode's own files stay MIT in the source tree; this needs no code change and the GPLv3 route is one of the two Markedly offers). B: relicense HaikuCode as a whole to match Markedly (GPLv3 or commercial). C: relicense or dual-license Markedly's kit so that it can be MIT (the user owns Markedly, but the commercial option's rights, `COPYING`'s Contributions section and Druware's intent decide). D: ship without the Markdown preview (the vendored code removed or compiled out; M7's preview is lost, and a build switch does not exist yet, about 0.5 to 1 day). E: a commercial agreement between the two Druware projects. This is not legal advice and was not reviewed by a lawyer | R, any distributed binary (including one attached to a GitHub release), the About text |
| D2 | Application signature | **Taken (2026-11-02): `application/x-vnd.Druware-HaikuCode`** (instead of the earlier `application/x-vnd.HaikuCode`). The engine documentation recommends `x-vnd.<author>-<project_name>`; HaikuCode's current one has no vendor part. The signature identifies the app to the Deskbar, the MIME database, single-launch, catalogs and file-type associations, so it must not change after the first release. Places to change: `Makefile`, `resources/HaikuCode.rdef` (two lines), `src/app/App.h`, `HaikuCode.hcproj`, `docs/architecture.md`, `docs/project-file-format.md` examples if desired; `examples/HelloHaiku` already uses `x-vnd.HaikuCode-HelloHaiku` and `ProjectTemplates` derives `application/x-vnd.<Name>` for new projects, which is unrelated to HaikuCode's own signature | L, R |
| D3 | Version number of the first release | `0.1.0` (rdef already says 0.1.0 with `B_APPV_DEVELOPMENT`) with `variety` changed to alpha or beta, or `0.1.0~beta1`, or a higher number. The recipe version and the rdef must agree | R, H (About), G |
| D4 | Public or private repository | The repository is private (`Druware/HaikuCode`). HaikuPorts needs a public source archive; the GPLv3 route (D1 option A) in any case obliges to make the source available to recipients | R, G (where to report problems), recipe `HOMEPAGE` |
| D5 | Name of the first release | "HaikuCode 0.1.0" only, or a release name; if named, it appears in the About box, the recipe description and the tag | G, H, R |
| D6 | Package scope | Architectures in the first recipe (`x86_64` only until built elsewhere), runtime tools as `RECOMMENDS` (gdb, ctags, git) versus `REQUIRES`, `REQUIRES` for `make`/`gcc`/`g++`/`ar`; which languages beyond English (L6) | R, L |
| D7 | Scope of M6 | Must-have: L, G, H, R and D1 to D5. Candidates to move after the first release: P3, P4, P5, P7, plus the deferred feature gaps in P10 | the schedule |
| D8 | The vendored table padding | Leave it, fix it in Markedly and re-vendor, or a recorded local edit | P7 |

## Unverified facts, collected

- That `make catalogs` fails and `make catalogsinstall` installs into the wrong directory with the current `APP_MIME_SIG` (read from the engine, not run).
- That `collectcatkeys` accepts the concatenated 66-file preprocessed stream and adjacent literals with `B_UTF8_ELLIPSIS`.
- The runtime catalog lookup order (embedded resources versus installed files) and the exact directory the loader reads; the locale kit sources are not in the reference tree.
- That the release `-O3` build is warning-free and works.
- The package name for `g++`/`ar` at run time, the runtime C++ library package name, the value of `$docDir`, whether `haikuporter` is installed on the box and whether it accepts a local archive.
- The behaviour of `BSplitView` after a drag-collapse (when it updates the layout item), the node-monitor limit, whether Haiku's `text/x-markdown` preferred application exists.
- ICU plural pattern use through `BStringFormat` (the class is in the public header; no call was compiled).
- Whether R1/beta6 has a dark colour preset, the command that took the existing screenshots, and whether those six files show the current build.
- Whether a package called `haikucode` already exists in HaikuPorts beyond `haiku-apps` and the first 80 `dev-util` entries.
