# Plan: dependencies between targets, projects and system packages

Written 2026-11-30. A design for review; phase 1 is implemented (see its section), the rest is not, and nothing was run on Haiku. It covers three kinds of dependency in the `.hiloproj` file and in the build, and the import of what maps from Jamfiles and Makefiles: (1) target to target inside one project, (2) a target that needs a target of another `.hiloproj` (a kit in a sibling repository), (3) Haiku packages the project needs, checked, and installed only after the user says yes. Dependencies are not mentioned in `docs/roadmap.md` (a search for dependency, library and sub-make finds only the Jam work in the "Importing hand-written Makefiles and Haiku's own Jamfiles" section, which has an open item "Read `HAIKU_LIBS`-style library lists of hand-written Makefiles, and `LDLIBS`" that this plan overlaps).

## Current state (what exists today)

- `Project` holds `targets` and `schemes`; a `Scheme` names exactly one target. `Target` has `libraries` (written as `library <name>`, linked as `-l<name>`) and the `LIBPATHS` setting (`-L`), but no link between two targets and no ordering. A static-library target is a build product (`build/<Target>-<Configuration>/lib<Target>.a`) that nothing can consume except by hand-written `LIBPATHS` and `library` lines pointing into another target's build directory, which breaks when the build order is wrong.
- `BuildPlanner` (`src/core/BuildPlanner.cpp`) is per scheme and per target: `Prepare` validates one target and writes one Makefile into `<project>/build/<Target>-<Configuration>/`; `MakeCommand` returns one command (`make -jN -f Makefile all|clean` there, or `jam -q -jN <jam-target>` in the project directory). `MainWindow::_StartSchemeBuild` runs that one command through `BuildRunner` (one process at a time), and `_BuildFinished` then runs the product, starts the debugger, or continues the unit-test queue (`fTestQueue`). `fBuildDirectory` is set once per build and is the base for the relative file names in compiler output, which the Issues navigator opens.
- `MakefileGenerator` writes one self-contained Makefile per (target, configuration). The generated `$(PRODUCT)` rule depends on its objects and on `$(MAKEFILE)` only.
- `ProjectFile` writes the lowest format version that can express the project (`RequiredFormatVersion`); version 3 was added for `jam-target` precisely because an older build would ignore the key and then drop it on save. The parser refuses a `format` greater than what it knows ("newest supported version" error), and treats an unknown key inside a block as a warning.
- `ProjectImport` already follows `SubInclude`, maps `LinkAgainst` library words to `library` lines (`LibraryTargetName` strips `lib` and the suffix), reads the makefile-engine `LIBS` (`MakefileLibrary`), turns a library file given by path into a `LIBPATHS` directory, and reports everything else as a warning. The Makefile importer yields exactly one target; the Jamfile importer yields several targets in one project (that is where target-to-target dependencies arise). Both take injected callbacks (`ImportFileExists`, `ImportListDirectory`, `ImportReadFile`), so the importers stay testable off Haiku.

## Design principles

1. A dependency is a build-order edge, never an automatic link line, except one narrow case (a static or shared library target of the same or another HiLo project, see "Linking"). Include paths are not propagated: the dependent target lists `include` itself, as today.
2. Absent dependencies behave exactly as today. A project without the new keys is written as the same format version it has now.
3. HiLo never installs anything unasked. Checking is local and offline.
4. Smallest viable first: target-to-target ordering with no UI beyond one list; the rest are separate phases.

## Data model

```cpp
struct ProjectDependency {            // phase 3
	std::string		projectPath;      // another .hiloproj, relative to this project's directory (may use ..)
	std::string		targetName;       // a target of that project
};

struct Target {
	...
	std::vector<std::string>        dependencies;         // phase 1: names of targets of this project
	std::vector<ProjectDependency>  projectDependencies;  // phase 3
	std::vector<std::string>        packages;             // phase 4: Haiku package names, e.g. "cppunit_devel"
};
```

`Scheme` gets no new field. A scheme builds its target and the transitive closure of that target's dependencies, and that closure is a property of the targets, so that every scheme of the target (and Run, Debug, Test, and the Tests navigator's transient schemes) behaves the same. Optional and speculative: a scheme key `build-dependencies no` for people who want to build only the product. Not planned; make and jam are incremental already, so the cost of building dependencies is a few `make` no-ops.

`Project` gets nothing except the operators (`operator==` of `Target` compares the new members).

`EffectiveSettings` is unchanged.

## File format additions (format versions 4 to 6)

New keys inside `target`, all repeatable, each with a format version of its own (see "Versioning and compatibility"), in this canonical writer position (after `library`, before `include`): `dependency`, `project-dependency`, `package`.

| Key | Value | Meaning |
|---|---|---|
| `dependency <target>` | A target name of this file | Must be built first. The target must exist (checked after the whole file is read, because it may be declared later: error "target 'A' depends on unknown target 'B'"), must not be the target itself, and the graph must be acyclic (error naming the cycle, "dependency cycle: A -> B -> A") |
| `project-dependency <path> <target>` | A path to a `.hiloproj` (or `.hcproj`), then a target name; the split is at the last run of blanks, so the path may contain spaces and the target name may not | The target of that project must be built first. Relative to the project directory, forward slashes, `..` allowed (the same rule as source paths); an absolute path is allowed but warned about by the editor, since it is not portable. Not checked by the parser beyond the shape (the file may be on another machine or not checked out); checked when the build is planned |
| `package <name>` | A Haiku package name without version, such as `cppunit_devel` or `libpng16_devel` | Needed before the build. No blanks. Not checked by the parser beyond being non-empty |

Writing a duplicate of a value in one target is a warning and the second is dropped (the importers use `AddUnique`, so they cannot produce one).

Before and after. Before (format 2, an application that today needs the library's `.a` named by hand):

```
format 2
target Kit
	type static-library
	source kit/Kit.cpp
end
target Tool
	type application
	source main.cpp
	library be
	setting LIBPATHS build/Kit-Debug
	library Kit
end
```

After (format 6, all three keys):

```
format 6
target Kit
	type static-library
	source kit/Kit.cpp
end
target Tool
	type application
	source main.cpp
	library be
	dependency Kit
	project-dependency ../shared/Shared.hiloproj Shared
	package cppunit_devel
end
```

### Versioning and compatibility

- Owner decision (open question 7): one format version per phase, not one bump for all three keys. `dependency` (phase 1) is version 4; `project-dependency` and `package` get versions 5 and 6 in the order their phases ship (5 for phase 3 and 6 for phase 4 if they ship in that order). Each is a version of its own, not an additive key, for the reason version 3 was: a build that predates it would read the key as unknown (a warning), build without it, and drop the lines on its next save. A build that knows versions up to N refuses a newer `format` with its existing error ("newest supported is N"), which is the safe outcome and needs no change in old builds. This is the only compatibility cost, and only for projects that use the keys. A key is not reserved or accepted before its phase ships: until then it is an unknown key (a warning).
- `RequiredFormatVersion` returns the version of the newest key the project uses: 4 when any target has a `dependency` (implemented in phase 1), and later 5 and 6 for the keys of phases 3 and 4; otherwise the rules of versions 1 to 3 are unchanged, so opening and saving an existing project does not change its version. `ProjectFile::Parse` accepts `format` up to the newest version shipped (4 after phase 1); as with the other versions the keys are read whatever the file declares, and the project gets the version its content needs.
- Old files load unchanged (no key is required). Unknown keys keep the existing rule (warning inside a block, error at top level).
- Round trip: parse, write, parse gives an equal project; write, parse, write gives the same text (the existing two guarantees of the canonical writer, which `ProjectFileTest` already checks, extend to the new keys).
- `docs/project-file-format.md` gets the table rows, the version table row, the diagnostics rows and the canonical-writer position.

## Build semantics

### Ordering

`BuildPlanner` gets a plan instead of one command. A new core function (no UI, no I/O beyond reading referenced project files through an injected loader, like the importers):

```cpp
struct BuildStep {
	const Project*   project;       // this project, or a loaded referenced one
	const Target*    target;
	const Configuration* configuration;
	bool             isRequested;   // the scheme's own target, the last step
};
bool BuildPlanner::Plan(const Project&, const Scheme&, SchemeAction, std::vector<BuildStep>& steps, std::string& error, BuildAction = Build) const;
```

- Depth-first search over `dependencies` and `projectDependencies` from the scheme's target, emitting a step after all of its dependencies (a topological order, stable: dependencies in file order). A target reached twice (a diamond) is emitted once; the key is (absolute project path, target name), so the same target reached through two routes, or through a cross-project edge back into the same file, is built once per run.
- Cycle detection uses the DFS stack. The error is the one string `dependency cycle: A -> B -> A` (cross-project nodes are written `Shared.hiloproj:Kit`). The parser already rejects an in-file cycle at load, so `Plan` meets one only through a cross-project edge; it still checks, because a referenced file can change after HiLo loaded the first.
- Every step is `Prepare`d before the first one starts, so a missing target, an unsupported source or an unknown configuration is reported before anything compiles, with the step's target in the message. `Prepare` itself is unchanged (it keeps its one-target contract); `Plan` calls it per step.
- Clean (`BuildAction::Clean`) plans only the requested target (recommended default, see the open questions): cleaning a kit in another repository is surprising and the dependents' build directories are separate anyway.
- Run, Debug and Test build the closure with the same plan, then start the product of the last step only. Tests: `Test` plans for every unit-test target and unions the closures (one build of a shared library for all of them).

### Configuration mapping

- In the same project: the dependency is built in the scheme's configuration for the action (`Scheme::ConfigurationName(action)`), and the dependency target must be built with a configuration of that name; since configurations are project-wide there is always one. No per-dependency override (speculative, not planned).
- In another project: the configuration of the same name if that project declares one; else, the first rule of "default schemes" (`Debug` if declared, else its first configuration); a project with no configurations is an error ("project X declares no configuration"). The log line says which was used when it is not the same name. This avoids a new key and covers the usual Debug/Release pair; a project that names them differently builds in its Debug. An override key (`project-dependency` with a third word) is optional and not planned.
- A referenced project's `directory` is the directory of its file, so its Makefile is written in its own `build/<Target>-<Configuration>/` directory, and its relative paths in compiler output resolve against that directory. HiLo writes into the referenced project's tree on build (it already writes a `build/` directory into any project it builds); the user is told in the build log line "Building Kit in ../shared (Debug)".
- A referenced `.hiloproj` that cannot be read, or does not have the target, fails the plan before anything runs: "project-dependency '../shared/Shared.hiloproj' (target Kit): cannot read the file" or "... has no target 'Kit'". Offline or a sibling repository not checked out is the same error, with the path in it.

### Always build, or only when out of date

Always run the dependency's build step; do not try to decide staleness in HiLo. Make and jam are the incremental engines: a dependency whose sources have not changed costs one `make` that finds every object up to date (the generated Makefile lists headers through `-MMD` `.d` files, and its objects depend on the Makefile itself, so a changed setting or source list rebuilds). HiLo cannot do better without duplicating make's dependency analysis (it knows sources but not the headers a source includes). The honest costs: one process start per dependency per Build, and a dependency whose `.d` files are missing (a fresh clone) compiles in full once. Not speculative: the cost of the alternative (HiLo comparing file times itself) is a second, worse make.

### Linking (the one automatic effect)

When target A has `dependency B` and B is a `static-library` or `shared-library` that is built by make (no `jam-target`), the generator adds B's product to A's link line. This is what makes a dependency useful without hand-written `LIBPATHS`. It is optional in the sense that phase 1 can ship the ordering alone; phase 2 adds it.

- Static: the full path `$(SRCDIR)/build/B-<Configuration>/libB.a` (a cross-project one uses that project's absolute directory) placed after A's own objects and before `$(LIBS)`, and added to the product's prerequisites so that make relinks A when B's `.a` changes.
- Shared: `-L<B build directory> -lB`, and the product depends on `libB.so`. Run and Debug then need the library found at run time: Haiku's runtime loader reads `LIBRARY_PATH`, so `BuildPlanner::RunCommand` prepends the dependency build directories to a `LIBRARY_PATH` environment entry. This is the part I could not verify without Haiku (see the open questions).
- A dependency on an application, a command-line tool, a unit-test target or a jam target is ordering only: nothing is linked (a jam target's product is "somewhere in the Haiku tree's generated directory", as the roadmap says).
- A library the user wants linked by hand keeps working: `library` and `LIBPATHS` are unchanged, and a static library listed in both places is linked twice at worst (the linker ignores the second archive pass for resolved symbols).

### Errors in the Issues navigator

The compiler's output is already parsed line by line into the Issues navigator with file names relative to `fBuildDirectory`. With several steps:

- The Issues navigator is cleared once at the start of the whole build (as it is now for one step), not between steps.
- `fBuildDirectory` is set per step, before the step starts, so a file name from a dependency's compiler output resolves against that dependency's build directory (inside the referenced project for a cross-project one) and opens the right file. This is the one change in `MainWindow` that touches diagnostics, and it is small: one assignment per step.
- The first step that exits non-zero stops the plan; the remaining steps do not run (a dependent cannot link). The log reads "Building Kit (Debug)..." per step and the failure line names the step: "Build failed in Kit (2 errors, 0 warnings)." Warnings and errors from earlier successful steps stay in the Issues navigator.
- A step that is not the scheme's target must not trigger Run or Debug when it finishes: `_BuildFinished` continues the queue (as it already does with `fTestQueue`) and only the last step's success starts the run.
- Stop (`BuildRunner::Stop`) clears the queue, like the test queue.

## Generated Makefile impact

Unchanged in shape: one Makefile per (target, configuration) in that target's build directory, exactly as today. HiLo does the ordering by running the steps one after the other, not by writing a top-level Makefile that invokes the others. Reasons: the Makefile of one target stays a self-contained file that a user can run by hand; jam targets and cross-project targets already live in different places and tools; one recursive top-level Makefile would run in the project directory and would have to write paths into other projects. Cost: the dependency's `make` is not parallel with the dependent's (each runs `-jN` itself, so the machine is still used). A `make`-only user without HiLo gets no ordering; that is accepted, since the generated Makefile says "Do not edit: HiLo rewrites this file before each build" already.

The only change to `MakefileGenerator::Generate`: it takes the resolved library products of phase 2 (a list of absolute paths and directories, computed by the planner, which knows the other projects), adds them to `LIBS` and to the product's prerequisites. `Generate`'s signature gets one parameter with a default, so the existing tests and callers do not change. `Validate` is unchanged. A change in a dependency's product path rewrites the dependent's Makefile, which the "rebuild on settings change" rule in `docs/architecture.md` already turns into a relink.

## System packages

### Checking

Recommended: look at the package files, not at a command. On Haiku the activated packages are the `.hpkg` files in `/boot/system/packages` (system) and `/boot/home/config/packages` (user), named `<name>-<version>-<revision>-<arch>.hpkg`; a package is installed when a file starts with `<name>-` followed by a digit. This needs no process, works offline, is fast, and is testable off Haiku through an injected directory listing (the same pattern as `ImportListDirectory`). The directories and the file name pattern come from my knowledge of Haiku's package layout and the names seen in the HaikuPorts recipes read for `docs/m6-plan.md`; neither was checked on a running system for this plan, so phase 4 must confirm them first (a one-line check on Haiku: `ls /boot/system/packages | grep cppunit`).

Alternatives, and why not as first choice: `pkgman search -i <name>` (I believe `-i` restricts to installed packages; unverified) starts a process and may query repositories, so it is slower and its output format is not a contract; `findpaths`/`package list` answer different questions (paths of a directory; contents of one file). Keep `pkgman` as the install command only. A secondary architecture package has a name ending `_x86` (for example `cppunit_x86_devel`); the user writes the package name as it is, and no mapping is attempted.

### Installing

HiLo never installs unasked and never at import or at project open. When the plan finds a missing package:

- The build does not start. A modal alert (a `BAlert`, like the existing "replace" confirmations) lists the exact names ("cppunit_devel, libpng16_devel") with the buttons Cancel (default) and Install. The Install button runs `pkgman install -y <names>` through `BuildRunner` (its output goes to the build log, the Issues navigator is untouched), then replans. Cancel fails the build with the same message as the offline case. Each build asks again; there is no "always install" setting.
- `pkgman install` may also ask for a confirmation or credentials itself; `-y` after our own confirmation is intended to make it non-interactive. `-y` is believed to be a `pkgman` option for "yes to all"; unverified, and phase 4 starts by checking it. If it does not exist, the fallback is to run `pkgman install <names>` with `openStdin` and let the user answer in the log pane, which the runner already supports for Run.
- Offline: checking works (it is local). Installing fails with pkgman's own network error in the log, and the build stops with "Missing packages: cppunit_devel. Install with: pkgman install cppunit_devel" (the form the existing gdb, git and ctags hints already use). No retry loop.
- Not on Haiku (the portable tests, a macOS host): the check function takes the directory listing as a parameter and returns "not found" for an empty listing; the UI layer skips the check when the directories do not exist (so a cross-compiled or remote project does not fail), and logs "package check skipped (no package directory)".

## Import mapping

All mappings add to the existing importers; they never read files that the importers do not already read through their callbacks. Anything that does not map becomes a warning in the existing format ("line N: message").

### Jamfile (`ImportJamfile`)

| Construct | Mapping | Otherwise |
|---|---|---|
| `SubInclude HAIKU_TOP ... ;`, `HaikuSubInclude` | Followed already; the targets of the included Jamfiles join this project (unchanged) | Warning as today when a Jamfile cannot be read or nests too deep |
| `LinkAgainst <target> : <words>` where a word `libX.so`, `libX.a` or `X` names a target already in the project (match by `LibraryTargetName`) | `dependency X` on `<target>` (and not a `library X`, which would link a library that is not installed) | A word that names no target in the project: the existing behaviour (system library by name; a file of another directory is dropped with the existing warning). Example from the RenkuOS tree, `LinkAgainst libcppunit.so : libelfsymbolpatcher.a debug` in `src/tools/cppunit/Jamfile`: `libelfsymbolpatcher.a` is defined elsewhere in the tree, so it stays a warning ("not a library name; dropped") unless that Jamfile was included; the word `debug` is a jam build flag and is already dropped |
| `Depends <target> : <target2> ;` where both name targets of the project | `dependency <target2>` on `<target>` | One side is not a target (a pseudo-target such as `LocalizedTargets`, `catalogs` or `$(TARGET_PLATFORM)` in the Haiku top Jamfile, a generated file, a variable that cannot be expanded): warning "Depends: 'X' is not a target of the project; dropped" |
| A `LinkAgainst`/`Depends` that comes before the target's rule (the existing `AddResources`/`LinkAgainst` pending logic) | The existing pending mechanism, extended to dependencies | A target that never appears: the existing warning |
| `UseLibraryHeaders`, `UsePrivateHeaders` and other `Use*Headers` | Not dependencies (header paths) | Existing handling |
| A `jam-target` project (a kernel add-on) | `dependency` is stored but ordering applies only between targets built by the same tool; jam itself orders its targets, so a dependency between two jam-built targets is dropped with a warning ("jam orders its own targets") | |

A `dependency` is written only when both targets end up in the project after the whole import; a cycle that the Jamfile would have rejected is broken by dropping the last edge with a warning, so the project always loads.

### Makefile (`ImportMakefile`, makefile-engine)

| Construct | Mapping | Otherwise |
|---|---|---|
| `LIBS` word that is a plain name (`be`, `tracker`, `z`) | `library` (unchanged); and, if the name is in a small table of well-known development libraries, also `package <name>_devel` (optional, see below) | Kept as `library` with no package |
| `LIBS` word that is a path to a `.a` or `.so` (`../kit/libkit.a`) | Unchanged: `library kit` plus a `LIBPATHS` directory (`MakefileLibrary`). New: if `ImportListDirectory` shows a `.hiloproj` in that directory (or in its parent, for a `build/` layout), also `project-dependency <relative path to it> <name>` where `<name>` is the library name; the `library`/`LIBPATHS` pair stays so the import builds the same link as before | No project file found next to it: warning "the library X is built outside this project; import its build file and add a project dependency" |
| `$(MAKE) -C dir`, `make -C dir`, `cd dir && make` in a rule body (sub-make) | Not followed (an imported Makefile yields one target and the importer evaluates no recipes). With a `.hiloproj` in `dir`: `project-dependency` on its first library target if the Makefile's `LIBS` names a library built there; otherwise a warning "sub-make of 'dir' was not imported; build it as a separate project and add a project dependency" | The warning |
| `SUBDIRS`/`include dir/Makefile`-style recursion | Warning, as today (unrecognised) | |
| `LIBPATHS` | Unchanged (a `LIBPATHS` setting) | |
| `SYSTEM_INCLUDE_PATHS`, `LOCAL_INCLUDE_PATHS` | Unchanged (`include`); a `/boot/system/develop/headers/...` path in `SYSTEM_INCLUDE_PATHS` is a hint of a package but is not mapped (headers do not name the package) | |
| `HAIKU_LIBS`-style variables and `LDLIBS` | Out of scope here: the roadmap's separate open item | |

A well-known development library to package table is the one speculative piece: `z -> zlib_devel`, `png -> libpng16_devel`, `curl -> curl_devel`, `cppunit -> cppunit_devel` (the one HiLo's own message in `MainWindow.cpp` already names), `ssl`/`crypto -> openssl_devel`. Names must be confirmed on a Haiku with the HaikuPorts repository before shipping; mark the table optional and ship it in phase 5 only. Without it, `package` lines are written by hand and the import writes none.

What the three real Makefiles show. The HiLo Makefile (`LIBS=be localestub tracker`), PatchWork's (`LIBS = be tracker $(STDCPPLIBS)`) and I Have Issues' (`libs/issueskit` compiled straight into the application with `..` paths, whose header comment says it is not built as an intermediate static library) contain no sub-make and no local `.a`, so the import writes no dependency for any of them: the new mapping is exercised only by synthetic fixtures, and "import finds nothing for these three" is the correct result and a regression test (output unchanged). I Have Issues' note names exactly the case phase 3 solves ("building libs/issueskit into a static library first and adding it to LIBS/LIBPATHS"): a sibling `issueskit.hiloproj` with a static-library target and a `project-dependency` from the app.

## UI

The minimum is one list in the project editor and nothing else.

- `ProjectEditorView` already edits a target's type, signature, libraries and include paths. Add, under the libraries field, a "Depends on" text field per target scope (the same `_AddField` pattern): a space-separated list of this project's target names (phase 1); the field validates on exit against the target names and the cycle rule, and shows the core's error text in the existing error area. A text field is the smallest change; a checklist of the other targets is nicer but optional (flag: not planned).
- Phase 3 adds a second field "Depends on projects", to avoid a multi-line control the first version is a text field of `path target` pairs separated by commas, with a "Choose..." button using the existing file panel for the path (a `.hiloproj` filter, like File > Open). Optional polish, not needed to ship the file format.
- Phase 4 adds a "Packages" field (space-separated names), with the missing ones shown in the Issues log at build time, not in the editor.
- `SchemeEditorWindow` and `SchemeMenu` are unchanged: the scheme names a target and the target carries its dependencies. A scheme's build log shows the steps.
- No new navigator, no graph view (speculative, not planned).
- `ProjectEdit` gets `SetDependencies(Project&, targetName, names, error)` (validates unknown names, self, cycles; sets `formatVersion` through `RequiredFormatVersion`), the pattern of the existing edits; the UI field calls it. The same for project dependencies and packages, added with their phases.

## Phases

Each phase is independently shippable and testable, in this order. Each updates `docs/project-file-format.md`, `docs/architecture.md` (the Build section and the core table) and `docs/user-guide.md` only for what it ships, and the roadmap with a checkbox.

### Phase 1: model, file format 4, ordering of targets inside one project (implemented 2026-11-30, not run on Haiku)

Scope: `Target::dependencies`; `dependency` key; format 4 and `RequiredFormatVersion`; parser checks (unknown target, self, cycle); writer; `BuildPlanner::Plan` (topological order, diamonds once, cycle error); `MainWindow` runs the steps in sequence with `fBuildDirectory` per step and one Issues clear; `ProjectEdit::SetDependencies`; the "Depends on" field. No linking yet: the dependent still links the library by `library` and `LIBPATHS` by hand.

Success criteria: a project with `app` depending on `lib` (a static library) and both having a scheme builds `lib` then `app` in one Build; a compile error in `lib` appears in the Issues navigator with a file that opens, and `app` is not built; building `app` twice in a row leaves the second build as make no-ops; an old project loads and saves with the same format version and bytes; a `format 4` file is refused by a 1.x build with its existing message.

Tests to add (portable core, `make -f Makefile.host test`): `ProjectFileTest` (parse and write the new key, canonical order, `format` 4 required and not otherwise, `format 4` accepted, 5 refused; unknown dependency, self, a two-node cycle and a three-node cycle are errors with the line; both round-trip guarantees); `BuildPlannerTest` (order for a chain, a diamond built once, order stable in file order, a cycle error text, Clean plans one step, Run closure, an unknown target error before any step); `ProjectEditTest` (`SetDependencies` accepts, rejects the three bad cases, updates the version); a fixture under `tests/` with a two-target project.

### Phase 2: link the dependency's library automatically

Scope: `MakefileGenerator::Generate` takes the resolved library products; static (`.a` by path) and shared (`-L -l`) as above; the product's prerequisites; `RunCommand` sets `LIBRARY_PATH` for shared dependencies. Jam targets and non-library dependencies are ordering only.

Success criteria: `app` depending on a static `lib` links without a `library` or `LIBPATHS` line; changing a `lib` source relinks `app` on the next Build; a shared dependency runs from Run and Debug (this part needs Haiku).

Tests: `MakefileGeneratorTest` (the `.a` path and prerequisite in the `LIBS` and `$(PRODUCT)` lines; shared form; nothing added for an application dependency or a jam target; unchanged output for no dependency, byte for byte); `BuildPlannerTest` (`RunCommand` environment). On Haiku: one manual build of the example project (add it as `examples/` fixture, like HelloHaiku).

### Phase 3: dependencies on other projects

Scope: `ProjectDependency`; `project-dependency` key; the loader callback in `Plan` (reads a referenced `.hiloproj` with `ProjectFile`); configuration mapping; (project, target) identity for cycles and "once per run"; log lines naming the project; the second editor field; the Haiku-side file panel.

Success criteria: a project in one directory with `project-dependency ../kit/Kit.hiloproj Kit` builds the kit's target first in the kit's own build directory with the matching or fallback configuration; an unreadable path, a missing target and a cross-project cycle each fail before anything compiles with the messages above; a kit compile error opens the kit's file from the Issues navigator.

Tests: `BuildPlannerTest` with an injected loader (the same style as `ImportReadFile`: a map from path to text) covering the mapping rules (same name, fallback to Debug, fallback to first, no configuration), a missing file, a missing target, a diamond across two projects built once, a cross-project cycle; `ProjectFileTest` for the key (split at the last blank, a path with spaces, a missing target word is an error); `ProjectEditTest`.

### Phase 4: system packages

Scope: `Target::packages`; `package` key; `MissingPackages(project, scheme, listDirectory)` in the core (the check above, directory listing injected); the install confirmation alert and the `pkgman install` run in `MainWindow`; the "Packages" field. First task of the phase: confirm the package directories, the file-name pattern and the `pkgman install -y` option on a Haiku machine and correct this document.

Success criteria: a target with `package cppunit_devel` on a machine that lacks it stops before compiling with the missing names and an Install/Cancel alert; Cancel leaves nothing installed and the build failed with the manual command in the log; Install runs `pkgman install -y cppunit_devel`, then continues the build; an installed package builds with no prompt and no process started; with the network off, the check still works and Install fails with pkgman's message.

Tests: core `MissingPackagesTest` (installed by prefix and digit, not installed, a name that is a prefix of another package such as `foo` against `foo_devel-1-1-x86_64.hpkg`, an empty listing, the closure of the plan checks the packages of every step's target once); `ProjectFileTest` for the key. The alert and the install are Haiku-only and listed as manual checks.

### Phase 5 (optional): import of dependencies

Scope: Jamfile `LinkAgainst` and `Depends` between targets of the project; Makefile local `.a` or sub-make directory with a neighbouring `.hiloproj`; warnings for everything else; the optional lib-to-package table.

Success criteria: the importers' existing outputs do not change for the repository's own Makefile, PatchWork's and I Have Issues' (checked by a test with each file's text as a fixture, expecting no dependency and no new warning); a synthetic Jamfile with `StaticLibrary libkit.a : ... ; Application tool : ... ; LinkAgainst tool : libkit.a ;` gives a `dependency libkit`; `Depends a : b` between two targets gives the edge, and `Depends catalogs : $(X)` gives only the warning.

Tests: `ProjectImportTest` per row of the mapping tables (each mapped construct once, each warning once), the cycle-breaking case, a Makefile with a `.a` path and a fake `ImportListDirectory` that shows a `.hiloproj`, a Makefile with `$(MAKE) -C` and no project (warning only), the three real files as no-change regressions, and the optional table (if shipped).

Phases 1 and 2 are the useful core; 3 and 4 are independent of each other after 1; 5 can follow 1 alone for the Jam half (Make's half needs 3).

## Open questions for the owner

1. Does Clean also clean dependencies? Recommended default: no, Clean cleans the scheme's target only (a kit in another repository should not be wiped by a Clean in the app). The alternative is to clean the in-project closure, never other projects.
2. Cross-project configuration: same name, else Debug, else the first (recommended), or an explicit third word on `project-dependency` from the start? Recommended default: no override until someone needs it.
3. Should a library dependency link automatically (phase 2)? Recommended default: yes for static and shared libraries built by make; an opt-out is not planned (hand-written `library`/`LIBPATHS` still work).
4. Does a cross-project build write into the referenced project's `build/` directory? Recommended default: yes, its own directory, announced in the log. The alternative (build output under the referencing project) would need a second place for every Makefile and breaks the kit's own builds from sharing objects.
5. Package install confirmation: the alert on every build that finds a missing package (recommended), or a once-per-session choice? Recommended default: every time, no stored preference, as written.
6. Package check by package files (recommended) or by `pkgman`? Both must be confirmed on Haiku before phase 4; ship the file check unless it proves wrong.
7. Format version 4 for all three keys at once or one version per key as they arrive? Decided by the owner: one version per phase. `dependency` is version 4 (phase 1, implemented); `project-dependency` and `package` will be 5 and 6 in the order those phases ship, so that no build from between phases can drop a key it does not know.
8. Is the lib-to-package table (phase 5, optional) wanted? Recommended default: no; the import writes no `package` lines, and the user adds them by hand.
9. Should HiLo also read Make and Jam dependencies of the project's own targets for ordering at build time (no import)? Recommended default: no; the generated Makefile and jam do their own.
10. Is a graph or checklist UI for dependencies wanted? Recommended default: no, the text fields of the first version.
