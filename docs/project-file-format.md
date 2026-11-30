# HiLo project file format, version 4

A HiLo Developer Studio project is described by a single UTF-8 text file named `<Name>.hiloproj` in the project directory. Files named `<Name>.hcproj`, written by HaikuCode (HiLo's name up to and including 1.0.4 alpha), have the same format and are still read; see "Older project files". This document is the specification implemented by `ProjectFile` in `src/core/`. The reference example is `examples/HelloHaiku/HelloHaiku.hiloproj`, which is also the parser test fixture and is still written as version 1 (see "Format versions"); a version 2 example is under "Example". Words in this document: MUST, MUST NOT and MAY have their usual normative meaning.

## Lexical rules

| Rule | Detail |
|---|---|
| Encoding | UTF-8, no BOM required. Line endings: `\n` written; `\r\n` accepted on read |
| Line-oriented | One statement per line. No line continuation |
| Ignored lines | Blank lines, and lines whose first non-blank character is `#` |
| Indentation | Leading whitespace is cosmetic and ignored by the parser. The writer emits one tab per nesting level |
| Statement | `key value...`: the first whitespace-delimited word is the key; the remainder, trimmed of leading and trailing whitespace, is the value. The value may contain spaces and is not quoted (no escaping in v1 or v2) |
| Paths | Relative to the project directory, forward slashes, no leading slash, with two exceptions: an `include` directory and a word of the `LIBPATHS` setting MAY be absolute (a leading slash, as in `/boot/system/develop/headers/private/interface`). A relative path may leave the project directory with `..` (`../lib/src/Alpha.cpp`), as the import of a library from a sibling directory writes it. Paths containing a newline cannot be represented |
| Names | Project, target, configuration, scheme and group names are the value of their statement, so they may contain spaces; they MUST NOT be empty. Names that contain spaces are legal but make `setting <ConfigurationName> ...` ambiguous (see below), so configuration names SHOULD be a single word (**proposal**; the generator uses configuration names in directory names) |
| Comments | Whole-line only. A `#` later in a line is part of the value |

## Blocks

Blocks open with `configuration <name>`, `target <name>`, `scheme <name>` or `group <name>` and close with a line `end`. Only `group` blocks nest. Any other block keyword is an error.

## Top-level keys

| Key | Value | Notes |
|---|---|---|
| `project <name>` | Project name | Required, once |
| `format <n>` | Positive integer | The parser reads `format 1` to `format 4`. A non-numeric value, zero, or a value greater than 4 is an error (the message names 4 as the newest supported version). If absent, version 1 is assumed. The writer emits the lowest version that can represent the project, not the number that was read (see "Format versions") |
| `configuration <name>` | Opens a block | Repeatable, names unique |
| `target <name>` | Opens a block | Repeatable, names unique |
| `scheme <name>` | Opens a block | Repeatable, names unique |
| `group <name>` | Opens a block | Root-level group; repeatable |
| `file <path>` | Path | A file in the root group, shown at the top level of the Project navigator; repeatable |

At top level everything except `project`, `format` and `file` opens a block, so any other top-level key is an error ("unknown block keyword").

Configurations MUST precede targets in the file (see per-configuration settings). The writer always emits them first.

## Inside `configuration`

| Key | Meaning |
|---|---|
| `setting NAME value...` | One build setting for this configuration |

## Inside `target`

| Key | Repeatable | Meaning |
|---|---|---|
| `type` | no | One of `application`, `command-line-tool`, `shared-library`, `static-library`, `unit-test` (see below) |
| `signature` | no | Application MIME signature, e.g. `application/x-vnd.HiLo-HelloHaiku`. Meaningful for applications |
| `jam-target` | no | Since version 3. The jam target that builds this target: Build runs `jam -q -j<N> <jam-target>` in the project directory instead of `make` on a generated Makefile (see below) |
| `source` | yes | Source file path (`.c`, `.cpp`, ...) |
| `header` | yes | Header file path |
| `resource` | yes | Resource file path, normally a `.rdef` |
| `library` | yes | Library name, linked as `-l<library>` |
| `dependency` | yes | Since version 4. The name of another target of this file that is built before this one (see below). Ordering only: nothing is linked |
| `include` | yes | Include directory, passed as `-I$(SRCDIR)/<include>`, or as `-I<include>` when it begins with `/` |
| `setting NAME value...` | yes | Setting that applies to all configurations |
| `setting <ConfigurationName> NAME value...` | yes | Setting for one configuration |

Target types. `application` links an executable and, when the target lists resources, attaches them (`rc`, `xres`, `mimeset`); `command-line-tool` links an executable; `shared-library` and `static-library` produce `lib<Target>.so` and `lib<Target>.a`. `unit-test` is a CppUnit test program: for the Makefile generator it is a command-line tool (product `build/<Target>-<Configuration>/<Target>`), and the IDE gives it extra meaning. The Tests navigator and Product > Test (Cmd+U) pick out the targets of this type, build them with a transient scheme in the Test configuration of the active scheme, else the project's first configuration (so a unit-test target needs no `scheme` of its own, and the generated template adds none; the IDE lists a default scheme for it, see "Default schemes"), run the product with `--list` to discover the tests and run it with test names to run them. The product must therefore speak the runner protocol in `docs/architecture.md` ("Unit tests"); File > New Unit Test Target... generates a `TestRunner.cpp` that does. The template also adds `library cppunit`, which becomes `-lcppunit` and needs cppunit from HaikuPorts (`pkgman install cppunit_devel`) on the machine that builds. The parser treats the type like any other; a build that predates it reports an unknown target type error for a file that uses it.

Example, as `File > New Unit Test Target...` with the name `KitTests` adds it to a command-line tool project (the target and the Tests group; the sources are written under `tests/KitTests/`):

```
target KitTests
	type unit-test
	source tests/KitTests/KitTestsTest.cpp
	source tests/KitTests/TestRunner.cpp
	header tests/KitTests/KitTestsTest.h
	library cppunit
end

group Tests
	file tests/KitTests/KitTestsTest.h
	file tests/KitTests/KitTestsTest.cpp
	file tests/KitTests/TestRunner.cpp
end
```

Targets built by jam (version 3). Code in a Haiku source tree is built by Haiku's jam, which alone has the tree's compiler flags, private headers and in-tree libraries; a kernel add-on, for one, cannot be built by a generated Makefile. A target with `jam-target` is therefore built by running `jam -q -j<N> <jam-target>` in the project directory, which is expected to hold the Jamfile (File > Import writes the project there) and to be reached from the tree's top Jamfile through `SubInclude`, as jam reads the whole tree from the top; jam's "don't know how to make <target>" means it is not. The project directory is also the directory the compiler's relative paths are resolved against, so the Issues navigator opens the right files. No Makefile is written, the generator's checks of the sources (extensions, clashing object names) do not apply, and `library`, `include`, `setting` and the configurations do not affect the build, which jam's own configuration decides; the files and groups still serve the navigators. Clean is refused (jam cannot clean one target, and rebuilds what has changed), and so are Run, Debug and Test, because the product is somewhere in the tree's `generated` directory. Example, as File > Import writes it for a Wi-Fi driver's Jamfile:

```
target mediatekwifi
	type shared-library
	jam-target mediatekwifi
	source dev/pci/if_mwx.c
	source glue.c
	include .
	include dev/pci
end
```

Disambiguating `setting`: the first word after `setting` is treated as a configuration selector if and only if it matches the name of a configuration declared earlier in the file. Otherwise it is the setting name. This is why configurations must precede targets. Consequence: a setting whose name equals a configuration name cannot be written as an all-configurations setting. Setting names are upper-case by convention, so this does not arise with `Debug` and `Release`.

Dependencies (version 4). `dependency <target>` names a target of the same file that Build builds before this one. A scheme builds its target and the transitive closure of that target's dependencies, depth first, each target after the targets it depends on (in the order the `dependency` lines list them) and each once, so a target that two others depend on is built once; Run, Debug and Test build the same closure first, in the configuration of the action, and Clean cleans the scheme's own target only. Every step's Makefile is written before the first step starts, and the first step that fails stops the build. A dependency does not change the link line: a target that uses a library target still lists it with `library` and `LIBPATHS`. The named target may be declared later in the file, so the checks run once the whole file is read: an unknown target, the target itself and a cycle are errors on the line of the offending `dependency` (for a cycle, the line that closes it). A second `dependency` naming the same target in one block is a warning and is dropped. Example:

```
format 4

configuration Debug
end

target Kit
	type static-library
	source kit/Kit.cpp
end

target Tool
	type application
	source main.cpp
	library be
	library Kit
	dependency Kit
	setting LIBPATHS build/Kit-Debug
end
```

## Inside `scheme`

| Key | Repeatable | Since | Meaning |
|---|---|---|---|
| `target` | no | 1 | Name of a declared target |
| `configuration` | no | 1 | Name of a declared configuration: the configuration of Build and Clean, and of Run, Debug and Test when they have none of their own |
| `run-configuration` | no | 2 | Name of a declared configuration that Run builds and runs. Empty or absent: the `configuration` |
| `debug-configuration` | no | 2 | The same for Debug |
| `test-configuration` | no | 2 | The same for Product > Test, which builds every unit-test target in it when this is the active scheme |
| `argument` | yes | 1 | One command-line argument for Run and Debug, in order. The value is one argument (inner spaces preserved; leading and trailing whitespace is lost, see limitations) |
| `environment NAME=value` | yes | 2 | A variable set for Run and Debug on top of the environment the IDE itself has. `NAME` is made of ASCII letters, digits and `_` and does not start with a digit; the text before the first `=` is the name and the text after it the value, each trimmed of leading and trailing blanks. The value may be empty and may contain `=` and spaces. A later entry for the same name replaces an earlier one, and any inherited variable of that name |
| `working-directory <path>` | no | 2 | The directory Run and Debug start in: relative to the project directory, unless it begins with `/`. Absent: the project directory |

The non-repeatable keys follow the parser's usual rule: a second one replaces the first, so the last wins (the unknown-configuration check below uses the line of the one that won). A scheme names one target; the configurations name what that target is built with for each action, and Run and Debug share the arguments, the environment and the working directory. The configuration keys of version 2 are optional; the three that are empty mean the `configuration`, which the file still has to give.

The environment is applied as in `NAME=value program` in a shell: the child process gets the IDE's own environment with the entries set in file order. `argument`, `environment` and `working-directory` do not affect Build, Clean and Test.

A target with no `scheme` block of its own is not a project without a scheme: the IDE lists a default scheme for it (the configuration `Debug` if the project declares one, else its first, and nothing else) and writes it into the file only when it is saved from the Scheme editor. The default schemes exist only in the IDE; a file never says "default". See "Default schemes".

## Default schemes

Default schemes are a property of the IDE, not of the file (`AvailableSchemes` in `src/core/SchemeEdit.h`). The schemes the selector lists are the stored schemes, in file order, and then one default scheme for each target that no stored scheme names, in target order: named after the target (with " 2", " 3" appended to make the name differ from every name before it), building it with the configuration `Debug` if the project declares one, else the first configuration, and with no arguments, no environment and no working directory. A project without configurations has none. Unit-test targets get one too. A default scheme is written to the file only when it is saved from the Scheme editor, which stores it as an ordinary `scheme` block; opening a project never rewrites it. A default scheme cannot be deleted; deleting a stored scheme makes its target's default scheme appear again. A scheme name must differ from every other available scheme, the default ones included, so a stored scheme cannot be named like another target's default scheme.

## Format versions

| Version | Introduced | What it adds |
|---|---|---|
| 1 | first release (1.0.1 alpha, 2026-11-02) | The format of this document without the five scheme keys of version 2 |
| 2 | 2026-11-03 (the Scheme editor) | Inside `scheme`: `run-configuration`, `debug-configuration`, `test-configuration`, `environment` and `working-directory` |
| 3 | 2026-11-05 (targets built by jam) | Inside `target`: `jam-target` |
| 4 | 2026-11-30 (target dependencies) | Inside `target`: `dependency` |

The parser reads versions 1 to 4. The writer writes the lowest version that can represent the project (`RequiredFormatVersion` in `src/core/ProjectFile.h`): `format 4` when some target has a `dependency`, else `format 3` when some target has a `jam-target`, else `format 2` when some scheme has a `run-configuration`, a `debug-configuration`, a `test-configuration`, an `environment` entry or a `working-directory`, else `format 1`. Version 3 is a version of its own, not an additive key, because a build that predates it would ignore `jam-target` as an unknown key, build the target with a generated Makefile, which fails for a kernel add-on, and drop the key on its next save; version 4 likewise, because a build that predates it would build a target without its dependencies and drop the `dependency` lines on its next save. So a file written as version 2 whose last such scheme was edited or deleted is written back as `format 1`, and a `format 2` file that uses none of the keys is written as `format 1` at its next save. The parser sets the project's version to the one its content needs, whatever the file declares, so `Project::formatVersion` is never higher than needed. The reason is that a build that reads only version 1 (1.0.1 alpha refuses a `format` above 1, which its parser shows; this was not tried on Haiku) keeps opening every project that uses none of the new keys, including the IDE's own, and refuses a project that does use them instead of silently dropping the keys on its first save. A newer file than the parser knows, a `format 5`, is an error that names version 4 as the newest.

Both round-trip guarantees of "Canonical writer order" hold for version 2 (parse, write, parse gives an equal project; write, parse, write gives the same text), which `ProjectFileTest` checks with a canonical version 2 file, with a `format 2` declaration with none of the keys, and with the keys under a `format 1` declaration.

## Inside `group`

| Key | Meaning |
|---|---|
| `file <path>` | A file shown in the Project navigator |
| `group <name>` | Nested group (block, closed by `end`) |

Groups are purely organisational, like Xcode groups: they do not affect the build.

## Build settings

Keys understood by the Makefile generator: `OPTIMIZE`, `DEBUG`, `DEFINES`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `LIBPATHS`, `CC`, `CXX`. Other setting names produce no warning; they are preserved on round trip and ignored by the generator.

`LIBPATHS` is a list of library directories separated by spaces: each word is passed as `-L$(SRCDIR)/<word>`, or as `-L<word>` when it begins with `/`, at the start of the generated `LIBS` line, before the `-l` flags. It was added on 2026-11-03 without a change of the format version, because an additive setting needs none: a build that predates it keeps it on round trip and ignores it, so a link that needs the directories then fails.

Effective settings for a (target, configuration) pair are computed in layers, lowest priority first:

1. the configuration's settings;
2. the target's all-configuration settings;
3. the target's settings for that configuration.

For `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `DEFINES` and `LIBPATHS` the layers concatenate (separated by a space, in layer order). For all other keys a higher layer replaces a lower one.

## Diagnostics

Every diagnostic carries a line number.

| Condition | Severity |
|---|---|
| Unknown key inside a block | warning |
| Unknown key at top level (everything except `project`, `format`, `file` opens a block) | error, "unknown block keyword" |
| Block keyword nested where it is not allowed (for example `target` inside `configuration`) | error |
| Missing `end` at end of file | error (line of the unclosed block) |
| Stray `end` | error |
| Unknown target type (anything but the five types above) | error |
| `format` not a positive integer, or greater than 4 | error |
| Duplicate configuration, target or scheme name | error |
| Empty value for `project`, `signature`, `jam-target`, `source`, `header`, `resource`, `library`, `dependency`, `include`, `file`, `argument`, `run-configuration`, `debug-configuration`, `test-configuration`, `environment`, `working-directory` or any block name | error |
| Scheme referencing an unknown target or configuration | error, checked when the scheme's `end` is reached; the line is that of the scheme's `target` or `configuration` statement |
| Scheme with an unknown `run-configuration`, `debug-configuration` or `test-configuration` (version 2) | error, checked when the scheme's `end` is reached; the line is that of that statement, and the message reads "scheme 'S' references unknown configuration 'X'" |
| `dependency` naming a target that the file does not declare (version 4) | error, checked after the whole file is read; the line is that of the `dependency`, "target 'A' depends on unknown target 'B'" |
| `dependency` naming its own target | error, at the statement, "target 'A' depends on itself" |
| Dependencies that form a cycle | error, at the `dependency` that closes it, "dependency cycle: A -> B -> A" |
| The same `dependency` twice in one target | warning; the second is dropped |
| `environment` that is not `NAME=value` with a portable name (no `=`, an empty name, a name with a character other than a letter, a digit or `_`, or one that starts with a digit) | error, at the statement, "invalid environment variable '...'" |

Notes:

- Duplicate sibling group names are not checked and are allowed.
- `setting NAME` with no value is allowed and means an empty value.
- Because scheme references are checked at the scheme's `end`, a scheme must come after the target and configuration it names. The writer guarantees this.
- Unknown keys inside a block are warnings so newer files with extra keys still open in older builds. That is also why the writer uses format 2 only when it has to: a 1.0.1-alpha build, which knows only version 1, would open a file with the new scheme keys, ignore each as an unknown key and drop them on its first save; because the file says `format 2`, it refuses the file instead (see "Format versions").
- The new scheme keys are read whatever the file declares: a `format 1` file with `environment` lines parses and gets the version that its content needs, 2, once parsed.
- Build-level checks are not done by the parser. `MakefileGenerator::Validate(const Target&, std::string& error)` rejects sources whose extension is not `.c`, `.cpp`, `.cc` or `.cxx`, and any two sources that map to the same object name (the same basename in different directories, or `main.c` next to `main.cpp`). `BuildPlanner::Prepare` calls it. See `docs/architecture.md`.

## File type

A project file has the MIME type `text/x-vnd.Druware-HiLo-project` (`kProjectFileMimeType` in `src/core/ProjectFile.h`), a text subtype so that text editors still offer to open it, and the extension `hiloproj` (`kProjectFileExtension`); the older extension `hcproj` (`kLegacyProjectFileExtension`) belongs to the same type. HiLo installs the type at launch, or completes what is missing of it: the descriptions "HiLo project" and "HiLo project file", the extensions, the sniffer rule `0.50 ("# HiLo project file" | "# HaikuCode project file")` (`kProjectFileSnifferRule`) and HiLo as the preferred application. The sniffer rule matches the header line that the writer emits as the first line of every file (`kProjectFileHeader`) or the header of the older files (`kLegacyProjectFileHeader`), at a priority above the 0.25 of Haiku's text sniffer, which would otherwise type the file text/plain before the extension is looked at; a hand-written file that starts with neither line is typed text/plain by Haiku's sniffer until HiLo opens it and sets the type. HiLo gives a project file it opens that type when the file has none, text/plain or application/octet-stream, and leaves any other type alone. The icon is supplied by HiLo (see "Project file type and icon" in `docs/architecture.md`). The type is not part of the file's text and does not change the format.

Up to and including 1.0.4 alpha the type was `text/x-vnd.Druware-HaikuCode-project`, with the extension `hcproj` and the sniffer rule `0.50 ("# HaikuCode project file")`. HiLo does not remove that type from the MIME database, and a file already typed with it keeps it; `docs/migrating-from-haikucode.md` says how to remove the old type and retype such files.

## Older project files

A `.hcproj` file is a project file of this format with the header line `# HaikuCode project file`. Nothing else differs: the header is a comment, so the parser reads either header (`kLegacyProjectFileHeader`), and every format version and key is the same.

- Reading. `IsProjectFileName` accepts both extensions, so File > Open..., File > Open Recent, drag and drop, the command line and the Project navigator open a `.hcproj` like a `.hiloproj`.
- Writing. The writer always emits the new header. A project read from `<Name>.hcproj` is saved to `<Name>.hiloproj` in the same directory (`ProjectFileSavePath`), and the IDE then works with that file; the `.hcproj` is never written or deleted. If `<Name>.hiloproj` exists already, the IDE asks before it replaces it (Cancel is the default and saves nothing).
- A build from before the rename (1.0.4 alpha and earlier) decides by the `.hcproj` extension whether a file is a project, so it opens a `.hiloproj` as a text document in a tab, not as a project (from its code; not tried). Renaming a `.hiloproj` to `.hcproj` makes it readable there, since the header is a comment.

## Canonical writer order

1. Comment header (`# HiLo project file`; files from before the rename have `# HaikuCode project file`, which the writer replaces). It is also a pattern of the file type's sniffer rule (see "File type"), so the writer MUST keep it as the first line
2. `project`
3. `format` (the lowest version that can represent the project, see "Format versions")
4. configurations
5. targets
6. schemes
7. root-level `file` lines
8. root groups

Blocks are separated by one blank line. Within a scheme the writer emits `target`, `configuration`, `run-configuration`, `debug-configuration`, `test-configuration`, the `argument` lines, the `environment` lines in order and `working-directory`, leaving out what is empty. Within a target the writer emits `type`, `signature`, `jam-target`, `source`, `header`, `resource`, `library`, `dependency`, `include`, all-configuration `setting` lines, then per-configuration `setting` lines grouped by configuration name in alphabetical order. Within one group of settings the order is `OPTIMIZE`, `DEBUG`, `DEFINES`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `LIBPATHS`, `CC`, `CXX`, then any other names alphabetically. Inside a `group`, `file` lines come before nested groups. Parse followed by write followed by parse gives an equal project, and write followed by parse followed by write gives byte-identical text (round-trip stable). Comments other than the header are not preserved. The IDE rewrites the file in this canonical form after every edit it makes (New Project, New Group, New File, Add/Remove file, target membership, Build Settings changes and the Scheme editor's OK and Delete Scheme), so hand-written comments and any non-canonical ordering are lost the first time the IDE saves a project.

## Example

This is the full `examples/HelloHaiku/HelloHaiku.hiloproj`:

```
# HiLo project file
project HelloHaiku
format 1

configuration Debug
	setting OPTIMIZE 0
	setting DEBUG 1
end

configuration Release
	setting OPTIMIZE 2
	setting DEBUG 0
end

target HelloHaiku
	type application
	signature application/x-vnd.HiLo-HelloHaiku
	source src/main.cpp
	resource HelloHaiku.rdef
	library be
	library localestub
	include src
	setting CXXFLAGS -Wall
	setting Debug CXXFLAGS -Wextra
end

scheme HelloHaiku
	target HelloHaiku
	configuration Debug
end

group Sources
	file src/main.cpp
end
```

For the Debug configuration the effective `CXXFLAGS` is `-Wall -Wextra`, `OPTIMIZE` is `0` and `DEBUG` is `1`; for Release `CXXFLAGS` is `-Wall`, `OPTIMIZE` is `2` and `DEBUG` is `0`.

A version 2 file, the canonical fixture of `ProjectFileTest` (`kVersion2Text`): the scheme `App` builds Debug, runs Release, debugs Debug and tests Release, runs with two arguments and three variables (one empty, one whose value contains `=` and a space) in the directory `data/run` below the project directory, and the scheme `Tests` for the unit-test target uses an absolute working directory. It says `format 2` because `App` uses the new keys; without them the same file would be written with `format 1`.

```
# HiLo project file
project P
format 2

configuration Debug
end

configuration Release
end

target App
	type application
	source src/main.cpp
end

target AppTests
	type unit-test
	source tests/AppTest.cpp
end

scheme App
	target App
	configuration Debug
	run-configuration Release
	debug-configuration Debug
	test-configuration Release
	argument --verbose
	argument two words
	environment TRACE=1
	environment EMPTY=
	environment URL=a=b c
	working-directory data/run
end

scheme Tests
	target AppTests
	configuration Debug
	working-directory /boot/home/scratch
end
```

Here `debug-configuration Debug` repeats the build configuration; the writer keeps it, because an entry that was written is not folded away, and the parser reads it back as the same project. At run time `Debug` would use Debug either way.

## Known limitations

| Limitation | Detail |
|---|---|
| Paths containing spaces | Not supported in generated Makefiles (a `make` limitation) |
| Absolute source and resource paths | Not supported: `source` and `resource` paths are relative to the project directory (the importer drops an absolute one with a warning). An `include` directory and a `LIBPATHS` word may be absolute |
| `$` in setting values | Passed to `make` unescaped |
| Target-wide setting named like a configuration | Read back as a configuration selector, because the first word after `setting` is a selector when it matches a declared configuration |
| Scheme `argument` whitespace | Leading and trailing whitespace is lost on round trip |
| Scheme `environment` value whitespace | The same: the value is trimmed like an `argument`, so a variable cannot hold a leading or trailing blank, and a name has no blanks at all |
| Quoting and escaping | None in v1 or v2, so values cannot contain newlines, and the editor refuses an argument, a value or a working directory that has one |
| Per-action configurations of a default scheme | Exist only after the scheme is saved from the editor, which stores it as a normal `scheme` block |
| A version 1 build and a version 2 file | 1.0.1 alpha refuses a `format 2` file (the error names the version) and so does any build that reads only version 1; change the `format` line by hand to 1 and that parser reads the file, ignores the scheme keys as unknown keys (from its code; not tried) and loses them on its next save |

## Rationale

| Alternative | Why not |
|---|---|
| Flattened `BMessage` (the natural Haiku choice) | Binary, not diffable, not reviewable in a pull request, and the portable core cannot depend on it |
| JSON | Needs a parser dependency in the core (Haiku's `BJson` is a private header, `headers/private/shared/Json.h`, and unavailable off Haiku); noisy diffs from quoting and commas; no comments |
| XML plist, as in Xcode | Verbose and parser-heavy; diffs are noisy |
| Line-oriented text (chosen) | Diffs and merges line by line; hand-editable; comments; a parser is a few hundred lines of portable C++ that is unit-tested off Haiku; deterministic canonical output |

## Open questions

| Question | Current position |
|---|---|
| File-level target membership | Implied by the target's `source`, `header` and `resource` lists. A file in a `group` but in no target's lists belongs to no target; the Inspector's Target Membership shows the targets that list it |
| Groups | Purely organisational, like Xcode groups; there is no required correspondence with directories |
| Per-file compiler flags | Not supported in v1 |
| Source globs | Not supported; every source is listed |
| Multiple projects / workspaces | Not supported in v1 |
| Format evolution | Bump `format` when an old build would otherwise drop what it does not understand on its next save, as version 2 does for the scheme keys, and write the lowest version that fits so that older builds keep opening files that do not need the newer one; unknown keys within the same version are warnings, so an additive change that an old build can safely ignore (`LIBPATHS`) needs no bump |
