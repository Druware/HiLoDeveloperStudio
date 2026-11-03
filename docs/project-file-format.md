# HaikuCode project file format, version 1

A HaikuCode project is described by a single UTF-8 text file named `<Name>.hcproj` in the project directory. This document is the specification implemented by `ProjectFile` in `src/core/`. The reference example is `examples/HelloHaiku/HelloHaiku.hcproj`, which is also the parser test fixture. Words in this document: MUST, MUST NOT and MAY have their usual normative meaning.

## Lexical rules

| Rule | Detail |
|---|---|
| Encoding | UTF-8, no BOM required. Line endings: `\n` written; `\r\n` accepted on read |
| Line-oriented | One statement per line. No line continuation |
| Ignored lines | Blank lines, and lines whose first non-blank character is `#` |
| Indentation | Leading whitespace is cosmetic and ignored by the parser. The writer emits one tab per nesting level |
| Statement | `key value...`: the first whitespace-delimited word is the key; the remainder, trimmed of leading and trailing whitespace, is the value. The value may contain spaces and is not quoted (no escaping in v1) |
| Paths | Relative to the project directory, forward slashes, no leading slash, with two exceptions: an `include` directory and a word of the `LIBPATHS` setting MAY be absolute (a leading slash, as in `/boot/system/develop/headers/private/interface`). A relative path may leave the project directory with `..` (`../lib/src/Alpha.cpp`), as the import of a library from a sibling directory writes it. Paths containing a newline cannot be represented |
| Names | Project, target, configuration, scheme and group names are the value of their statement, so they may contain spaces; they MUST NOT be empty. Names that contain spaces are legal but make `setting <ConfigurationName> ...` ambiguous (see below), so configuration names SHOULD be a single word (**proposal**; the generator uses configuration names in directory names) |
| Comments | Whole-line only. A `#` later in a line is part of the value |

## Blocks

Blocks open with `configuration <name>`, `target <name>`, `scheme <name>` or `group <name>` and close with a line `end`. Only `group` blocks nest. Any other block keyword is an error.

## Top-level keys

| Key | Value | Notes |
|---|---|---|
| `project <name>` | Project name | Required, once |
| `format <n>` | Positive integer | The writer emits `format 1`. A non-numeric value, zero, or a value greater than 1 is an error. If absent, version 1 is assumed |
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
| `signature` | no | Application MIME signature, e.g. `application/x-vnd.HaikuCode-HelloHaiku`. Meaningful for applications |
| `source` | yes | Source file path (`.c`, `.cpp`, ...) |
| `header` | yes | Header file path |
| `resource` | yes | Resource file path, normally a `.rdef` |
| `library` | yes | Library name, linked as `-l<library>` |
| `include` | yes | Include directory, passed as `-I$(SRCDIR)/<include>`, or as `-I<include>` when it begins with `/` |
| `setting NAME value...` | yes | Setting that applies to all configurations |
| `setting <ConfigurationName> NAME value...` | yes | Setting for one configuration |

Target types. `application` links an executable and, when the target lists resources, attaches them (`rc`, `xres`, `mimeset`); `command-line-tool` links an executable; `shared-library` and `static-library` produce `lib<Target>.so` and `lib<Target>.a`. `unit-test` is a CppUnit test program: for the Makefile generator it is a command-line tool (product `build/<Target>-<Configuration>/<Target>`), and the IDE gives it extra meaning. The Tests navigator and Product > Test (Cmd+U) pick out the targets of this type, build them with a transient scheme (so a unit-test target needs no `scheme` of its own, and the generated template adds none), run the product with `--list` to discover the tests and run it with test names to run them. The product must therefore speak the runner protocol in `docs/architecture.md` ("Unit tests"); File > New Unit Test Target... generates a `TestRunner.cpp` that does. The template also adds `library cppunit`, which becomes `-lcppunit` and needs cppunit from HaikuPorts (`pkgman install cppunit_devel`) on the machine that builds. The parser treats the type like any other; a build that predates it reports an unknown target type error for a file that uses it.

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

Disambiguating `setting`: the first word after `setting` is treated as a configuration selector if and only if it matches the name of a configuration declared earlier in the file. Otherwise it is the setting name. This is why configurations must precede targets. Consequence: a setting whose name equals a configuration name cannot be written as an all-configurations setting. Setting names are upper-case by convention, so this does not arise with `Debug` and `Release`.

## Inside `scheme`

| Key | Repeatable | Meaning |
|---|---|---|
| `target` | no | Name of a declared target |
| `configuration` | no | Name of a declared configuration |
| `argument` | yes | One command-line argument for Run, in order. The value is one argument (inner spaces preserved; leading and trailing whitespace is lost, see limitations) |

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
| `format` not a positive integer, or greater than 1 | error |
| Duplicate configuration, target or scheme name | error |
| Empty value for `project`, `signature`, `source`, `header`, `resource`, `library`, `include`, `file`, `argument` or any block name | error |
| Scheme referencing an unknown target or configuration | error, checked when the scheme's `end` is reached; the line is that of the scheme's `target` or `configuration` statement |

Notes:

- Duplicate sibling group names are not checked and are allowed.
- `setting NAME` with no value is allowed and means an empty value.
- Because scheme references are checked at the scheme's `end`, a scheme must come after the target and configuration it names. The writer guarantees this.
- Unknown keys inside a block are warnings so newer files with extra keys still open in older builds.
- Build-level checks are not done by the parser. `MakefileGenerator::Validate(const Target&, std::string& error)` rejects sources whose extension is not `.c`, `.cpp`, `.cc` or `.cxx`, and any two sources that map to the same object name (the same basename in different directories, or `main.c` next to `main.cpp`). `BuildPlanner::Prepare` calls it. See `docs/architecture.md`.

## File type

A project file has the MIME type `text/x-vnd.Druware-HaikuCode-project` (`kProjectFileMimeType` in `src/core/ProjectFile.h`), a text subtype so that text editors still offer to open it, and the extension `hcproj`. HaikuCode installs the type at launch, or completes what is missing of it: the descriptions "HaikuCode project" and "HaikuCode project file", the extension, the sniffer rule `0.50 ("# HaikuCode project file")` and HaikuCode as the preferred application. The sniffer rule is the header line that the writer emits as the first line of every file (`kProjectFileHeader`), at a priority above the 0.25 of Haiku's text sniffer, which would otherwise type the file text/plain before the extension is looked at; a hand-written file that does not start with that line is typed text/plain by Haiku's sniffer until HaikuCode opens it and sets the type. HaikuCode gives a project file it opens that type when the file has none, text/plain or application/octet-stream, and leaves any other type alone. The icon is supplied by HaikuCode (see "Project file type and icon" in `docs/architecture.md`). The type is not part of the file's text and does not change the format; version 1 is unchanged.

## Canonical writer order

1. Comment header (`# HaikuCode project file`). It is also the pattern of the file type's sniffer rule (see "File type"), so the writer MUST keep it as the first line
2. `project`
3. `format`
4. configurations
5. targets
6. schemes
7. root-level `file` lines
8. root groups

Blocks are separated by one blank line. Within a target the writer emits `type`, `signature`, `source`, `header`, `resource`, `library`, `include`, all-configuration `setting` lines, then per-configuration `setting` lines grouped by configuration name in alphabetical order. Within one group of settings the order is `OPTIMIZE`, `DEBUG`, `DEFINES`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `LIBPATHS`, `CC`, `CXX`, then any other names alphabetically. Inside a `group`, `file` lines come before nested groups. Parse followed by write followed by parse gives an equal project, and write followed by parse followed by write gives byte-identical text (round-trip stable). Comments other than the header are not preserved. The IDE rewrites the file in this canonical form after every edit it makes (New Project, New Group, New File, Add/Remove file, target membership and Build Settings changes), so hand-written comments and any non-canonical ordering are lost the first time the IDE saves a project.

## Example

This is the full `examples/HelloHaiku/HelloHaiku.hcproj`:

```
# HaikuCode project file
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
	signature application/x-vnd.HaikuCode-HelloHaiku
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

## Known limitations

| Limitation | Detail |
|---|---|
| Paths containing spaces | Not supported in generated Makefiles (a `make` limitation) |
| Absolute source and resource paths | Not supported: `source` and `resource` paths are relative to the project directory (the importer drops an absolute one with a warning). An `include` directory and a `LIBPATHS` word may be absolute |
| `$` in setting values | Passed to `make` unescaped |
| Target-wide setting named like a configuration | Read back as a configuration selector, because the first word after `setting` is a selector when it matches a declared configuration |
| Scheme `argument` whitespace | Leading and trailing whitespace is lost on round trip |
| Quoting and escaping | None in v1, so values cannot contain newlines |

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
| Format evolution | Bump `format`; unknown keys within the same version are warnings so additive changes need no bump |
