Plan: let a target be built, run, cleaned and tested by an external toolkit, so that JavaScript (node/npm), Swift (SwiftPM or CMake), Python and the like work in HiLo without a separate project type

Companion to `01 - LSP Integration.md`. That plan is about *editing* (highlighting, symbols, on-edit diagnostics) through a language server. This plan is about *the build/run/test/clean loop* for a language that does not compile to a C/C++ product with a generated Makefile. The two share the project model and the idea of a small, extensible catalog, and they are meant to be picked up in the same phase (a target has one adapter for building and, separately, one language server for editing).

What exists today

	• The build loop is C/C++-shaped. A `Target` has a `type` (`application`, `command-line-tool`, `shared-library`, `static-library`, `unit-test`) and, since format 3, an optional `jamTarget`. `MakefileGenerator` turns a C/C++ target into a self-contained GNU Makefile, and `BuildPlanner` turns a scheme into concrete steps: `Prepare` (write the Makefile when it changed), `MakeCommand` (`make -f Makefile all|clean`, or `jam -q -j<N> <jamTarget>` for a jam target), and `RunCommand` (the product of the action's configuration, plus the scheme's arguments, environment and working directory). `ProductPath` and `BuildDirectory` assume the product is a file the generator knows about.
	• One worker, one action at a time. `BuildRunner` (app) wraps the portable `ProcessRunner` (fork/exec, a stdout/stderr pipe, a stdin pipe, SIGINT/SIGTERM/SIGKILL) and posts each output line as `kMsgBuildOutput` and the end as `kMsgBuildFinished`. Builds, runs, test runs and debug sessions all run on this one thread, one at a time.
	• `DiagnosticParser` reads gcc/clang/ld lines, make's `*** ` errors, and jam's "don't know how to make <target>" into `Diagnostic{file, line, column, severity, message}`. There is no per-tool dispatch; it is one line-driven parser.
	• `TestOutput` parses the runner protocol that `CreateUnitTestTarget` generates (`--list`, `<name>: OK|FAILED|ERROR`, `Ran N tests, ...`): a CppUnit shape, not a generic test runner.
	• `ProjectImport` reads a makefile-engine Makefile or a Haiku Jamfile into a project (`ImportKindForFileName`, `ImportBuildFile`). `ProjectTemplates::CreateProjectFromTemplate` offers four C/C++ kinds.
	• Editing: `SourceLanguage`/`SyntaxHighlighter` (C, C++, Rdef, Markdown, JSON), `SymbolScanner`/`SymbolIndex` (ctags, with a built-in fallback). JavaScript, Swift and Python have no built-in colouring and no ctags, so today a `.js`/`.swift`/`.py` file is a plain tab. Plan 01 supplies a language server for editing once this plan lets the project hold such files and build them.
	• Reusable infrastructure, already Haiku-free in the core: `ProcessRunner`, `Json`, `Command{workingDirectory, arguments, environment}`, and the import/fixtures test pattern (`tests/fixtures/import/`).

Scope decision (user input needed)

	• Per target, not per project or per file type. A project keeps its single `.hiloproj`, its targets, schemes, groups and navigators; each *target* independently chooses how it is built. This is the jam-target precedent generalized: a project may mix a C/C++ application, a node library and a Python tool. Recommend: yes, keep one project file and generalize the target's build path. The alternative (a new project type per language) would fork the navigator, editor, chat and tests and is not worth it.
	• Two tiers of adapters. (1) First-class adapters in the core for the common toolkits, each with tuned command tables and a diagnostic/test-output parser. (2) A generic `command` adapter that a user drives entirely from the project file (a build command, a run/interpreter command, optional clean and test commands), so any other toolkit works with no code. Recommend: both; the generic one is what keeps this from becoming a never-ending enumeration of languages.
	• Which languages first. Recommend JavaScript (node + npm) and Python first: their command model is simple (a build step is optional; run is the interpreter plus an entry point; tests are `npm test` / `pytest`), and node and python3 are the most likely to be installed on Haiku. Swift (SwiftPM or CMake) and CMake in general second, because the toolchain's availability on Haiku is the main risk (same category of risk as clangd in plan 01): the whole feature stays dormant behind a pkgman hint until the toolchain is present, exactly as ctags and clangd do.
	• How deep test integration goes. The existing `unit-test` type assumes the CppUnit runner protocol. For external toolkits recommend: run the toolkit's test command and report its exit code (pass/fail in the Tests navigator and the chat's `run_tests`), plus a best-effort per-adapter outcome parser where the tool has a parseable format (npm's tap, swift test's `Test ... passed`, pytest's dots/summary). Test *discovery* (listing suites before running) only where the tool has a list mode; otherwise the navigator shows one node ("<toolkit> tests") for the target rather than a per-test tree.
	• `jam-target` stays as is for now. `build-system` (below) is a general mechanism; folding the existing `jam-target` (format 3) into it is a later cleanup, not part of the first cut, so that no existing project file changes meaning.

The model

A **build-system adapter** is the unit of extension, in the portable core (`src/core`, no Haiku header, like everything else). It is the build side of the project, and it answers, per `(target, configuration)` and, for run/test, per `scheme action`, the five questions the loop needs. `BuildPlanner` and `BuildRunner` stop assuming "generated Makefile + a product file" and instead ask the active adapter:

	• `BuildSystemCatalog` (the core's registry, echoing `LanguageServerCatalog` in plan 01): a name to an adapter. Known adapters are built in; the `command` adapter is one of them. Detection of the toolchain on the PATH (`isAvailable`) follows the ctags/clangd pattern, with a silent fallback and a one-time pkgman hint in the Console when a build is refused because the tool is missing.
	• The adapter's contract, per target:
	◦ `prepare(project, target, configuration, error)` — optional; write or refresh a configuration the tool needs (CMake's `cmake -S … -B …`, a venv, a generated lockfile), like `BuildPlanner::Prepare` writes a Makefile only when it changed.
	◦ `buildCommand(project, target, configuration)` — a `Command` to produce the artifacts, or empty with a reason. For C/C++ this is the generated Makefile; for node it is `npm run build` (or nothing, for a script project); for SwiftPM `swift build`.
	◦ `cleanCommand(...)` — optional; refused (with a Console note) when the tool has no clean, the way jam's target does today.
	◦ `runCommand(project, target, scheme, action)` — a `Command`. This is the generalization that matters: today `RunCommand` is always `<product file> + args + env + workingDirectory`. An adapter may instead return the interpreter plus an entry point (`node src/index.js`, `python -m mytool`) with the scheme's arguments, environment and working directory appended the same way the product path is today. `ProductPath`/`BuildDirectory` become adapter-supplied, so that the Issues navigator still resolves the tool's relative paths against the right directory.
	◦ `testListCommand` / `testRunCommand` and two line parsers, `parseDiagnostic(line)` and `parseTestOutcome(line)` — tool-specific, so an npm warning and a swift error land in the Issues navigator and the Tests navigator with the file and line where the tool says there is one, and with no file ("error: …") where it does not, exactly as `DiagnosticParser` reports make's own errors now.
	• The generic `command` adapter is the same contract driven by project-file keys, so no new language needs code: `build-command`, an optional `run-command` (else run is the interpreter entry), an optional `clean-command` and `test-command`, a `product` hint for path resolution, and the diagnostic parse left to the shared fallback (any `path:line:col: error|warning|note` line, plus the tool's own message on a non-zero exit).

Project file, format 4

Add to a `target` block (a new format version, for the same reason as format 3: an old build would ignore a new key and then build the target with a generated Makefile, which fails for a node or Swift package, and drop the key on its next save):

	• `build-system <name>` — which adapter builds the target (`node`, `python`, `swift`, `cmake`, `jam`, or `command`). A target with no `build-system` and no `jam-target` builds with the generated Makefile, as today; a `jam-target` keeps working and is equivalent to `build-system jam`. The parser reads it, and `RequiredFormatVersion` emits `format 4` when any target uses it.
	• A set of adapter settings, `setting`-style or dedicated keys per adapter, so the tool's knobs are visible and round-trip in the file: for node the package script and the entry file, for python the entry (a `python -m <module>` or a script path) and the venv, for swift/cmake the package or source directory and the scheme to run. The exact keys are settled per adapter in Phase 2; the rule is the same one `LIBPATHS` set — an additive key a build that predates it keeps on round trip and ignores.
	• Manifests are just files. A node, Swift or Python project lists its sources, `package.json`/`Package.swift`/`pyproject.toml` and config in groups like any other project; groups stay purely organisational. The build-system keys on the target are the only new thing that affects the build.

Diagnostics and tests

	• `DiagnosticParser` grows a per-adapter set of line parsers behind the same `Diagnostic` shape; the current gcc/clang/ld/make/jam parser becomes the C/C++ (and jam) adapter's parser. The UI, the gutter, the Issues navigator and the chat's `build_issues` are unchanged — they already consume `Diagnostic`s tagged per source, and plan 01's LSP diagnostics will coexist with these the same way.
	• `TestOutput` gains a per-adapter outcome parser (a `TestOutcome` per parseable result, a single synthetic outcome per target when the tool has no parseable per-test line). `Product > Test` and the Tests navigator keep working through the same `BuildRunner` path: build the test target with the active scheme's Test configuration, then run the adapter's test command. The CppUnit runner protocol stays the C/C++ `unit-test` path and is untouched.

IDE surface

	• New Project assistant: the four C/C++ templates stay; add a JavaScript (node) template, a Python template, and a Swift/CMake template (Phase 2 adds the ones whose toolchain is present; the New Project window still works when the tool is not installed, it just says so on first build).
	• Project editor / Build Settings: a target's build system and its adapter settings show in the settings grid the way `OPTIMIZE`/`LIBPATHS` do now, through `ProjectEdit` and the same canonical save.
	• Inspector (target membership), Project navigator, Find, Source Control, chat `propose_change`: unchanged — they work on files and targets, not on how a target is built.
	• Import: `ProjectImport` recognizes `package.json`, `Package.swift`, `pyproject.toml`/`setup.py` and `CMakeLists.txt` and writes a project whose target carries the matching `build-system` (the Makefile/Jamfile import path, `ImportKindForFileName` and `ImportBuildFile`, extended with the new manifest kinds). This is how a real node or Swift checkout comes in without hand-editing.
	• Chat: the eight tools already go through the normal build/run/test path, so `build`, `run_tests` and `build_issues` work for an external target without change. The system prompt and the `build`/`run_tests` descriptions gain a sentence that a target may be built by an external toolkit, so the model does not assume a Makefile.

Phases

Phase 1 — the core abstraction and the generic adapter

	• `BuildSystemAdapter` concept + `BuildSystemCatalog` in `src/core`: the contract above, with the C/C++ generator and the jam path expressed as two adapters (or, for the first cut, the generic adapter and the existing `MakefileGenerator`/`jam-target` left in place and the catalog dispatching to them). `BuildPlanner::Prepare/MakeCommand/RunCommand/ProductPath/BuildDirectory` ask the adapter instead of assuming a Makefile and a product file.
	• Project file format 4: `build-system` and the `command` adapter's keys, parsed, round-tripped and kept at the lowest version that fits, with `ProjectFileTest` cases alongside the existing format-2 and format-3 ones.
	• `DiagnosticParser` split so a per-adapter parser plugs in, with the generic fallback (path:line:col, plus the tool's message on a failed exit); the existing gcc/clang/ld/make/jam behaviour and its tests are unchanged.
	• Tests: a scratch directory with a tiny `command`-adapter target (a shell script that prints a fake diagnostic and exits non-zero, and one that runs a "test" and prints a pass/fail line) drives `BuildPlanner`, `ProcessRunner`, the new diagnostic parser and the new test-outcome path on the host, in the fixtures style of `tests/fixtures/import/`.

Phase 2 — first-class adapters

	• JavaScript (node + npm): build `npm run build` when a script exists else none; run `node <entry>`; test `npm test`; a diagnostic parser for the common node/tsc/esbuild output and a test parser for tap; detection of `node`/`npm` with a pkgman hint.
	• Python: run `python -m <module>` or `python <script>`; test `pytest` (or `python -m unittest`) with a summary parser; an optional venv under the build directory (created by `prepare`); detection of `python3`.
	• Swift / CMake: SwiftPM (`swift build`/`swift run`/`swift test`, product in `.build`) and CMake (`cmake -S … -B …` in `prepare`, `cmake --build …` to build, a recorded product path to run) as the two toolkits the user named; each gated on the toolchain being on the PATH, dormant with a hint when it is not. These are the ones most likely to need a real Haiku verification that the toolchain exists at all.
	• A template per adapter in `ProjectTemplates`, and the manifest import kinds in `ProjectImport`, each with a host fixture (a minimal `package.json`/`pyproject.toml`/`Package.swift`/`CMakeLists.txt` that imports to the expected target).

Phase 3 — the IDE surface

	• New Project assistant templates, the Build Settings grid for a build-system target, and the Tests navigator showing an external target (a per-test tree where the parser found tests, one node otherwise).
	• Chat: the one-sentence note in the system prompt and the `build`/`run_tests`/`build_issues` descriptions; the tools otherwise unchanged.
	• User guide: a short section per adapter (install the toolchain with pkgman, what Build/Run/Test do, where the Console points when the tool is missing), and `docs/architecture.md` and `docs/roadmap.md` (a new milestone entry) updated.

Phase 4 (later, optional)

	• Fold `jam-target` (format 3) into `build-system jam`, retiring the parallel key.
	• Editing: pick up plan 01's language servers (typescript-language-server, pyright, sourcekit-lsp) so these files get highlighting, symbols and on-edit diagnostics; the two plans meet here.
	• Dependency install hints and a "refresh" (a venv, `npm install`, a CMake reconfigure) as an explicit action, not just part of build.
	• More adapters through the generic `command` path documented as user-facing (so a power user can wire up anything without a release).

Milestones / definition of done

# │ Done when
──┼──────────────────────────────────────────────────────────────────────────────────────────────────────────────────────
1 │ The adapter contract, the catalog, format 4 and the `command` adapter are in `src/core`, all green on macOS and Haiku, with the C/C++ and jam builds byte-identical to before (the dogfood project and `examples/HelloHaiku` build the same way)
2 │ A `command`-adapter target in a scratch project builds, prints a file:line diagnostic into the Issues navigator, runs, and shows pass/fail in the Tests navigator, driven by `ProcessRunner` with no new process layer
3 │ A node project (a `package.json` and an entry script) opens from the New Project assistant or from Import, builds and runs with node and npm installed, and says in the Console with a pkgman hint when they are not
4 │ A Python project runs `python -m …` and its `pytest` run shows in the Tests navigator; a SwiftPM or CMake project builds and runs where the toolchain is present and stays dormant with a hint where it is not
5 │ `docs/architecture.md`, `docs/roadmap.md` (new milestone), `docs/project-file-format.md` (format 4), the user guide and `CHANGELOG.md` updated; `make test` green on both platforms with zero warnings

Risks

	• Toolchain availability on Haiku is the big one, exactly as clangd is in plan 01. node, python3, swift and cmake are all optional; each adapter must stay dormant behind a pkgman hint and a clean refusal (no half-failed build) when the tool is absent, and the whole feature is only as good as the ports that exist. Verify early on the R1/beta6 box which of node, python3, swift and cmake are actually installed.
	• Build-tool output is not a protocol. Unlike LSP (editing) there is no stable diagnostic or test format for npm/swift/cmake/pytest; the parsers are best-effort against the versions on the box and will need fixtures per tool and a graceful fallback (the tool's own message with no file, as make's errors do today) when a line does not match.
	• Run without a product file. Generalizing `RunCommand` from "a product path plus args" to "whatever command the adapter says" touches `BuildPlanner`, `BuildDirectory`/`ProductPath` and the way the Issues navigator resolves relative paths; the dogfood build must stay byte-identical to prove the C/C++ path did not move.
	• Do not fork a second process layer. External build and test commands are line-based like make, so they run on the existing `BuildRunner`/`ProcessRunner` worker, one action at a time — no new thread or runner (this is the same caution plan 01 raises for LSP, which is the one case that genuinely needs raw framing and so is the exception, not the model).
	• Tests that are not per-test. A toolkit whose runner has no parseable per-test line gives one node and an exit code in the Tests navigator, not a tree; that is the honest result and should be documented rather than faked.

Say the word and I'll start on Phase 1 (the `BuildSystemAdapter` contract, the `BuildSystemCatalog`, format 4 and the generic `command` adapter, with the host fixtures and the tests), or adjust the scope first (which adapters land in Phase 2, and whether `jam-target` gets folded in now or later).
