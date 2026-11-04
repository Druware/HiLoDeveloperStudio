# HaikuCode user guide

This guide describes HaikuCode 1.0.2 alpha, a native IDE for Haiku OS modeled on the workflow of Xcode: one window with a Navigator, an Editor area, an Inspector and a Debug area. It is organised by task, so each section starts from something you want to do. HaikuCode is early software. It has been built, exercised and packaged on one real Haiku machine (R1/beta6, hrev60299, x86_64, gcc 13.3.0). Where this guide says "not yet verified on Haiku", the code is there but nobody has seen it work on a Haiku machine: that is mostly what needs a physical pointer or a system setting, such as tooltips, real mouse clicks, the keyboard shortcuts themselves and the dark palette. The itemised test results are in the Status table of `README.md`, and the design is in `docs/architecture.md`. The one exception is the Claude chat (see "Chat"): it was added later, on 2026-11-03, and was run on that Haiku machine the same day against a mock of the Anthropic service and, once, in a conversation with the real service (eleven requests), so that section says what was seen and what the code is only meant to do. Later that day the merged tree (the chat, the JSON viewer, the Changes view, the per-project breakpoints and the read-only Help tab together) was built and run once more on the same machine, with scripted messages and no real keystrokes or mouse clicks; the sections say what that showed.

In this guide "Cmd" is Haiku's Command key, which is the Alt key by default on a PC keyboard, and "Opt" is the Option key.

## Getting started

### Install

HaikuCode comes as a package that you build yourself from the source tree, or you can run it straight from its build directory. There is no public download: the binaries are under a commercial licence for now and are provided only to people who have been given access to the repository, which is private, and the HaikuPorts recipe has not been submitted.

To build the package, run `tools/make-package` in the source tree on a Haiku machine that has the development tools (gcc, g++, make and ar). It makes a release build and writes `build/haikucode-<package version>-1-x86_64.hpkg` (`haikucode-1.0.2~alpha-1-x86_64.hpkg` for 1.0.2 alpha). Install that file with `pkgman install`. The package puts the application in `/boot/system/apps/HaikuCode`, a link in the Deskbar menu (Applications), and the guide, the changelog and the licence files in `/boot/system/documentation/packages/haikucode`; `pkgman uninstall haikucode` removes all three. It requires `haiku`, `cmd:make`, `cmd:gcc`, `cmd:g++` and `cmd:ar`, because HaikuCode builds your projects with them, and it does not install gdb, ctags or git (see the table below). Installing it, building and running HelloHaiku from the installed application, opening the installed guide from Help and uninstalling it were verified on Haiku for the 1.0.1 alpha package. For the 1.0.2 alpha package (`haikucode-1.0.2~alpha-1-x86_64.hpkg`, built from the tag on 2026-11-03) the install, About (read as text), the installed guide opened read-only from Help, Build and Run of HelloHaiku, the scheme editor and the uninstall were checked; a Deskbar launch, a double-click in Tracker, Debug from the installed application and the German catalog were not tried.

To run HaikuCode from the source tree instead, build it on a Haiku machine that has the development tools (gcc, g++ and make):

```
make
```

The product is `objects.x86_64-cc13-debug/HaikuCode` (the directory name follows the architecture and compiler of your machine). Start it from Tracker or from a shell. HaikuCode runs as a single instance: starting it again with a file hands the file to the running window. The baseline is R1/beta5 or later with the development tools, but the build was verified on R1/beta6 hrev60299 only.

If you copy the source tree to Haiku from another machine whose clock is ahead of the Haiku machine, file times in the future make the makefile-engine's dependency step loop forever. Copy with `tar -m`, or `touch` the tree first.

HaikuCode itself needs nothing else at run time. The tasks below use other programs, each installed from HaikuPorts with `pkgman` when you want that feature:

| Feature | Program | Install |
|---|---|---|
| Build, Run | gcc, g++, make, and for static libraries ar; for applications with resources rc, xres, mimeset | the development tools of Haiku |
| Debug | gdb | `pkgman install gdb` |
| Symbols navigator (complete index) | ctags | `pkgman install ctags` |
| Source Control navigator | git | `pkgman install git` |
| Unit-test targets | cppunit | `pkgman install cppunit_devel` |
| Chat | curl, a network connection and an Anthropic API key (the chat can be tried without a key against a mock server, which needs Python 3.7 or later) | `pkgman install curl` |

Start with a project from `examples/HelloHaiku/HelloHaiku.hcproj` in the source tree (the examples are not part of the package): open it as described in the next section, press Run, and a "Hello, Haiku!" window appears.

### The window

![The HaikuCode main window at 1401 by 901 pixels with the HaikuCode project open. The toolbar has a green Run button, a red Stop button, a Debug button with a bug icon, the scheme pop-up showing HaikuCode, the activity text Tests Passed in the middle and three pane toggle buttons at the right. On the left the Navigator pane has a strip of eight small icon tabs, with the Project tab selected, above the Project tree, whose groups App and Core are expanded to show their source files. The Editor area has one tab, main.cpp, with a close box. Under the tab is the jump bar, showing the file path and the symbol pop-up reading fn main, and under it the C++ source of main.cpp with line numbers, grey comments and a blue breakpoint tag on line 13. Below the editor the Debug area has a row of five dimmed debug buttons and a round Clear button at the right, an empty Variables list and a Console that reads Build succeeded, Testing CoreTests, Ran 285 tests, 285 passed, 0 failed, 0 errors, with an Input line under it.](screenshots/main-window.png)

HaikuCode has one window with four areas:

- The Navigator, on the left, is a strip of nine icon tabs above the list for the selected tab. In order, the tabs are Project, Source Control, Symbols, Find, Issues, Tests, Debug, Breakpoints and Chat. Hold the pointer over a tab to see its name (the tooltips are not yet verified on Haiku). All nine icons were seen to fit the strip on Haiku on 2026-11-03 (the window size of that run was not noted); the figures in this guide were captured before the Chat tab was added, so they show eight.
- The Editor area, in the middle, has one tab per open file. Above each file's text is the jump bar, which shows the file path and a pop-up of the symbols in the file.
- The Inspector, on the right, shows facts about the selected file: its name, type, full path and which targets include it.
- The Debug area, at the bottom, has a row of icon buttons (Continue, Pause, Step Over, Step Into, Step Out, and Clear at the right), a Variables list and the Console, which shows build, run and debug output. Under the Console is an Input line.

![The Navigator's tab strip, a row of eight small icon tabs, enlarged. From the left: a folder for Project, which is selected and drawn raised, a git branch for Source Control, curly braces for Symbols, a magnifier for Find, a warning triangle for Issues, a diamond with a check mark for Tests, a ladybug for Debug and a blue breakpoint tag for Breakpoints.](screenshots/navigator-tabs.png)

The toolbar holds, from the left: the Build, Run, Stop and Debug icon buttons, the scheme pop-up, the activity text and three pane toggle buttons. Build (the hammer) builds the active scheme without running it, as Product > Build does. Like the other buttons it is never greyed out: when it cannot start (no project is open, something else is running, or a debug session is on) the Console says why. On Haiku the Build button was built and tested on its branch, and on the merged tree the four buttons, read by script, were enabled and 26 x 26 pixels with their icons loaded; it has not been clicked or seen on screen. Run builds the active scheme in its Run configuration and then runs its product, Stop stops whatever is running (a build, a program, a test run or a debug session) and Debug builds its Debug configuration and runs the product under gdb. The scheme pop-up shows "No Scheme" until a project is open, and otherwise lists the schemes with Edit Scheme..., New Scheme... and Delete Scheme under them (see "Schemes and configurations"). The activity text reports what HaikuCode is doing: Ready, Building, Build Succeeded, Build Failed (N errors), Running, Stopped, Debugging, Paused at file:line, Testing, Tests Passed or Tests Failed (N). The three toggle buttons at the right show and hide the Navigator (left), the Debug area (bottom) and the Inspector (right); a pane that is shown has its button drawn pressed. A real mouse click on these buttons, and their tooltips, are not yet verified on Haiku. When you collapse or restore a pane by dragging its splitter, the window is told when you let go of the mouse button and the pane's toggle button follows; dragging a splitter that far has not yet been tried on Haiku, so that is not yet verified.

The View menu does the same with the keyboard. View > Navigators lists the nine navigators, with the current one marked. Hide Navigator, Hide Inspector and Hide Debug Area (the label changes to Show when the pane is hidden) toggle the panes, the three layout items (Editor Only, Editor and Preview and Preview Only) set the layout of a Markdown or JSON tab (see "Markdown" and "JSON"), View > Project Settings opens the Build Settings editor, and View > Chat Settings opens the window for the chat's model and API key (see "Chat").

### Keyboard shortcuts

| Action | Menu | Shortcut |
|---|---|---|
| Show Project, Source Control, Symbols, Find, Issues, Tests, Debug, Breakpoints, Chat navigator | View > Navigators | Cmd+1 to Cmd+9, in that order |
| Send the message in the Chat navigator | none (the Send button does the same) | Enter |
| New line in the message | none | Shift+Enter |
| Hide or show the Navigator | View | Cmd+0 |
| Hide or show the Inspector | View | Opt+Cmd+0 |
| Hide or show the Debug area | View | Shift+Cmd+Y |
| Switch a Markdown or JSON tab between Editor Only and Editor and Preview | View > Editor and Preview | Shift+Cmd+P |
| Show only the preview of a Markdown or JSON tab | View > Preview Only | Opt+Shift+Cmd+P |
| Show or hide the Changes view of the current file | View > Show Changes / Hide Changes | Opt+Cmd+Return |
| New Project | File | Shift+Cmd+N |
| Open | File | Cmd+O |
| Close File | File | Cmd+W |
| Save | File | Cmd+S |
| Save All | File | Shift+Cmd+S |
| Quit | File | Cmd+Q |
| Undo, Redo | Edit | Cmd+Z, Shift+Cmd+Z |
| Cut, Copy, Paste, Select All | Edit | Cmd+X, Cmd+C, Cmd+V, Cmd+A |
| Find (shows the Find bar) | Find | Cmd+F |
| Find in Project | Find | Shift+Cmd+F |
| Find Next, Find Previous | Find | Cmd+G, Shift+Cmd+G |
| Use Selection for Find | Find | Cmd+E |
| Build (also the toolbar's hammer button) | Product | Cmd+B |
| Run | Product | Cmd+R |
| Debug | Product | Opt+Cmd+R |
| Test | Product | Cmd+U |
| Stop | Product | Cmd+. |
| Clean | Product | Shift+Cmd+K |
| Continue | Debug | Ctrl+Cmd+Y |
| Pause | Debug | Ctrl+Cmd+. |
| Step Over | Debug | Shift+Cmd+O |
| Step Into | Debug | Shift+Cmd+I |
| Step Out | Debug | Shift+Cmd+T |
| Next Tab, Previous Tab | Window | Shift+Cmd+], Shift+Cmd+[ |
| Minimize | Window | Cmd+M |

The shortcuts Cmd+1 to Cmd+9, Cmd+U, Shift+Cmd+F, Shift+Cmd+P and Opt+Shift+Cmd+P are not yet verified as keystrokes on Haiku; the menu items and the messages they send were exercised, except those of the Chat navigator (Cmd+9, Enter and Shift+Enter in its message field), which were not exercised as keystrokes on Haiku either: the chat was driven there with scripted messages (see "Chat"). Show Changes was exercised on Haiku through its message, but the Opt+Cmd+Return keystroke itself and the label and enabled state of the menu item were not (see "Changes" under Source control). Editor Only, Stop Debugging, Delete All Breakpoints, Project Settings, Chat Settings, Close Project, Import Makefile or Jamfile, HaikuCode Help and the other menu items not listed here have no shortcut. Opening the Find menu with the mouse is not yet verified on Haiku. One menu entry is a placeholder that is disabled in this release: Navigate > Jump to Definition (File > Open Recent was one too, and lists your recent projects and files now; see "Open a project").

## Open or create a project

A HaikuCode project is one text file named `<Name>.hcproj` in the project directory. It lists the project's targets (what to build), configurations (Debug, Release), schemes (which target the toolbar builds, runs, debugs and tests, in which configurations, with which arguments, environment and working directory) and the groups of files shown in the Project navigator. The exact format is in `docs/project-file-format.md`.

### Create a project

Choose File > New Project (Shift+Cmd+N). The New Project window has a list of templates, three fields and a Choose button:

- Template: Haiku Application, Command-Line Tool, Shared Library or Static Library.
- Name: a letter followed by letters, digits, `_` or `-`.
- Signature: for a Haiku Application only. It fills itself in as `application/x-vnd.<Name>` while you type the name, and stops following the name once you edit it by hand. It is written into the generated `main.cpp` and `.rdef`, and into the project file. For the other templates the field is disabled.
- Location: the parent directory, your home directory at first. Choose opens a directory panel.

Create makes the directory `<Location>/<Name>`, which must not exist yet, writes the sources and `<Name>.hcproj` into it, closes the window and opens the new project. If anything fails, an alert shows the reason and the files already written are removed again. Every template makes a Debug configuration (no optimisation, with debug information) and a Release configuration (optimisation level 2), one target and one scheme named after the project that builds the Debug configuration. An application gets `src/main.cpp`, which shows a window reading "Hello from <Name>!", and `<Name>.rdef`, which carries the signature and version; a command-line tool gets `src/main.cpp`; a library gets `src/<Name>.h` and `src/<Name>.cpp`. A project created this way was built and run on Haiku.

![The New Project window. A list of the four templates, Haiku Application (selected), Command-Line Tool, Shared Library and Static Library, is above three fields: Name, filled in as NoteBoard, Signature, filled in as application/x-vnd.NoteBoard, and Location, filled in as /boot/home with a Choose button beside it. The Cancel and Create buttons are at the bottom right.](screenshots/new-project-window.png)

### Open a project

- File > Open (Cmd+O) shows a file panel where you can choose several files. A file ending in `.hcproj` opens as the project, and any other file opens in an editor tab.
- Drop a `.hcproj` file on the window to open it, or any other file to open it in a tab. The drop was verified with a Haiku drop message; a real drag from Tracker is not yet verified on Haiku.
- Start HaikuCode from a shell with the file as an argument, for example `HaikuCode path/to/Project.hcproj`.

Opening a project closes the project that was open: modified files are saved first, and a file that cannot be saved stays open. File > Close Project closes the project and its tabs without opening another (not yet verified on Haiku). The window title shows the project name.

When you start HaikuCode without a file, it reopens the last project you opened, with the scheme you had selected, if that file still exists. Starting it with a file or by double-clicking a `.hcproj` skips that. Closing a project does not make HaikuCode forget it: the next plain start reopens the project you closed last.

File > Open Recent lists the projects and files you opened lately, newest first, up to ten. Choosing an entry opens it as File > Open does. An entry shows the file name, followed by a dash and the directory when two entries have the same name. Opening an entry again moves it to the top. An entry whose file is gone (deleted, or on a volume that is not mounted) is dropped from the list; the menu item is disabled while the list is empty, and there is no Clear Menu. A project is recorded when it is opened, and so is a file opened with File > Open, Open Recent, from the command line, from Tracker, by a drop on the window, by New Project or Import, or reopened at launch; a file opened from a navigator, a search result or Help is not recorded. The list is kept in the settings and written when you quit, so with two copies of HaikuCode running the one that quits last decides. Seen on Haiku with scripted messages: on the branch, entries in order, a deleted file dropped, two files named `notes.md` labelled with their directories, an entry opening the project and the list surviving a relaunch; on the merged tree, after a project and a file were opened, the list read `notes.txt` and `Probe.hcproj`, newest first, choosing the entry reopened `notes.txt` with its text after its tab was closed, and the settings held the list after quitting. Not seen: the submenu opened with a real mouse, and the empty, disabled state.

Project files have their own file type, `text/x-vnd.Druware-HaikuCode-project`, and a document icon (a sheet with a folded corner over a second sheet, with the toolbox of HaikuCode's icon). HaikuCode installs the type when it starts, and gives a project file the type when it opens it, if the file had none or only text/plain; a project file that you have never opened with this version keeps its old icon until you open it once, or run `mimeset -F` on it. If you choose another icon for the type in FileTypes, yours is used. Seen on Haiku: Tracker showed the icon on an opened project at 16, 32 and 64 pixels on the branch, and Icon-O-Matic showed the icon; on the merged tree two scratch project files, one hand-written and one written by Import, had the type after HaikuCode opened them, and the MIME database held the type with its descriptions, the extension, the sniffer rule and HaikuCode as the preferred application (no Tracker screenshot was taken that time). Not tried: a double-click in Tracker, a launch from the Deskbar, a packaged install, and the German descriptions.


### Import a Makefile or Jamfile

File > Import Makefile or Jamfile turns a build file you already have into a HaikuCode project. A file panel shows folders and the build files HaikuCode accepts: `Makefile`, `makefile`, `GNUmakefile`, `*.mk` and `Jamfile`. Choose one. HaikuCode reads that file only (it runs nothing and reads no other file, but it lists the directories that a `$(wildcard ...)` in a Makefile names), writes `<Name>.hcproj` in the same directory and opens it as File > Open does. `<Name>` is the NAME of a makefile-engine Makefile, the first application of a Jamfile, or else the name of the directory. It never overwrites an existing project file: if `<Name>.hcproj` is already there, an alert says so and nothing is written.

What is imported:

- From a makefile-engine Makefile: NAME, TYPE, APP_MIME_SIG, SRCS, RDEFS and RSRCS, LIBS, LIBPATHS, the include paths, DEFINES, COMPILER_FLAGS and LINKER_FLAGS, with `$(VAR)` references expanded from the file's own text. Of the make functions, `$(wildcard ...)`, `$(filter ...)`, `$(filter-out ...)`, `$(strip ...)`, `$(addprefix ...)` and `$(addsuffix ...)` are evaluated, so a library that the Makefile compiles into the program from another directory, as in `SRCS = $(filter-out %/Skip.cpp,$(wildcard ../lib/src/*.cpp)) src/App.cpp`, comes along with its sources. `$(wildcard ...)` lists the directory of each pattern: only the last component of a pattern may contain wildcards (`*`, `?` and `[...]`), names that begin with a dot are skipped unless the last component of the pattern begins with a dot, and the matches of one pattern are sorted, as GNU make 4.3 and later sorts them. A pattern that matches no file logs the warning "$(wildcard <pattern>) matched no file" and contributes nothing, so a library that is not where the Makefile says shows up as that warning and not only as a link failure later.
- Sources outside the project directory stay relative paths with `..` (`source ../../libs/issueskit/src/IssueModel.cpp`); their groups mirror the directories without the `..` components (here `libs` > `issueskit` > `src`), and the header next to such a source is added when it exists, as for any other. Since 2026-11-03 the chat reads and changes such a source by its listed path (see "Claude chat"; not run on Haiku). An include directory may be absolute (`/boot/system/develop/headers/private/interface`) in a Makefile and in a Jamfile; a source or resource given by an absolute path is still dropped, with the warning "is an absolute path; dropped".
- Libraries and their directories: a word of LIBS that names a library file by its path with the standard name (`../prebuilt/libhelper.a`, `libs/libfoo.so`, `/boot/home/lib/libbar.so`) is imported as the library `helper` (linked as `-lhelper`) and its directory goes into the build setting `LIBPATHS`, which also takes the Makefile's own LIBPATHS (relative directories stay relative to the project directory, absolute ones stay absolute; see "Build Settings"). The linker then searches those directories, whereas the makefile-engine links the named file itself: with `-L../mylib -lmylib` the linker prefers a `libmylib.so` that lies beside a `libmylib.a`. `$(STDCPPLIBS)` is dropped with a warning, because HaikuCode links C++ targets with g++, which adds the C++ standard library. A LIBS word that does not name a library in one of these ways (for example `path/mylib.a` or `_APP_`) is dropped with the warning "is not a library name; dropped".
- From a Jamfile: Application, SharedLibrary, StaticLibrary, Addon, UnitTest, SimpleTest and UnitTestLib targets, AddResources, LinkAgainst, UseHeaders, SubDirHdrs, SubDirSysHdrs and DEFINES. A source is looked for as jam looks for it: in each directory of SEARCH_SOURCE (the value it has at that rule, reset by SubDir), the first one that holds the file wins, then in the Jamfile's own directory; a file found nowhere is a warning, and the SEARCH_SOURCE directories become include directories of the target, except a single one that holds all its sources. SubInclude and HaikuSubInclude are followed: HaikuCode reads the Jamfile of the named directory, when that directory is below the Jamfile you chose (plain directory names only, no "." or ".."), at most once and at most 32 levels deep, and its targets join the project; the warnings of an included Jamfile start with its path, such as `app/Jamfile: line 3: ...`.
- The project gets the Debug and Release configurations of the New Project templates, one scheme with the Debug configuration for every target except unit-test targets (which, like any target without a scheme, get a default scheme in the selector), groups that mirror the directories of the files, and the header next to each source (the same path with the extension `.h`) when it exists, since neither kind of build file lists headers.

What is not imported: everything a project file cannot represent. Each such item is logged in the Console as a warning, `<file>: line N: <message>`, and left out: private headers, catalogs, conditionals, functions other than the six above, includes, recipes and rules, and the makefile-engine's other variables (OPTIMIZE, DEBUGGER, LOCALES, WARNINGS and so on). Conditionals are not evaluated: every `ifeq`, `ifdef` and the like is skipped with the lines it covers, a guard such as `ifeq (...)` around a `$(error ...)` included. The other functions (`$(shell ...)`, `$(patsubst ...)`, `$(subst ...)`, `$(sort ...)`, `$(notdir ...)` and so on) expand to nothing, with a warning, so a source list built with one of them is incomplete. A `$(wildcard ...)` with a wildcard in a directory component, such as `src/*/*.cpp`, is not evaluated either: it logs a warning and expands to nothing. Headers that have no source of the same stem, for example a `Messages.h` without a `Messages.cpp`, are not imported either; add them with Add Files to Project. The warnings are in English. When the file has no target with a C or C++ source, nothing is written and an alert shows why; the unedited makefile-engine template is an example.

The import of a library from a sibling directory is covered by host tests, which pass on the Mac and on Haiku: a fixture with an application and its library in two directories (`tests/fixtures/import/sibling/`) imported through a real directory listing, with the project and the warnings compared in full, and a `make -n` dry run of the Makefile that HaikuCode generates from that imported project.

It was also tried on Haiku on 2026-11-03, on a scratch copy of a real project whose application is in `apps/Haiku` and whose library is in `libs/issueskit`, two directories up; the Makefile compiles 11 of the library's 13 sources into the application, leaving two out with a `$(filter-out ...)`. The import was started with a message, not the file panel. The project file listed the 11 library sources as `../../libs/issueskit/src/*.cpp`, the 12 sources of `src/ui` with their 12 headers, the include directories `src/ui`, `../../libs/issueskit/include` and `/boot/system/develop/headers/private/interface`, and the libraries `be` and `tracker`, with the groups `libs` > `issueskit` > `src` and `src` > `ui`. The Console logged "Imported Makefile as IHaveIssues.hcproj" and four warnings: the skipped `ifeq` guard around the library's sources, `$(STDCPPLIBS)`, and `OPTIMIZE = FULL` and `WARNINGS = ALL`, which are not imported. Product > Build compiled the 23 sources without a warning, linked them and ran rc, xres and mimeset, and the Console ended with "Build succeeded." after about 10 seconds; the program that came out is 4 MB, with debug information. Before this change the same Makefile imported without the library's sources and without the private include directory, and its build stopped at the file that includes Haiku's private `AboutWindow.h`.

![The HaikuCode window after the import of a Makefile and Product > Build, on Haiku. The scheme pop-up in the toolbar reads IHaveIssues and the status reads Build Succeeded. The Project navigator on the left shows the project IHaveIssues, the file IHaveIssues.rdef and two groups. The group libs holds the group issueskit, which holds the group src with the eleven library sources IssueDate.cpp, IssueEnums.cpp, IssueModel.cpp, IssuesError.cpp, IssuesJsonCoder.cpp, IssuesMarkdown.cpp, JsonParser.cpp, JsonValue.cpp, LegacyMarkdownImporter.cpp, StringUtils.cpp and Uuid.cpp. The group src holds the group ui, whose .cpp files and headers are listed from IssuePresentation.cpp to MainWindow.cpp, where the window's bottom edge cuts the list off. The Editor area reads No Editor. The Console at the bottom ends with the rc, xres and mimeset lines and Build succeeded.](screenshots/import-sibling-library.png)

The fixture was imported the same way. Its project had `library helper` and `setting LIBPATHS ../lib/build ../prebuilt`, the generated Makefile had `LIBS := -L$(SRCDIR)/../lib/build -L$(SRCDIR)/../prebuilt -lbe -lhelper`, and the build failed at the link with `ld: cannot find -lhelper: No such file or directory`, as it must because that `libhelper` does not exist; that shows that the `-L` directories and the `-l` flag reach the linker. The Console summed it up as "Build failed (0 errors, 0 warnings).", because HaikuCode counts compiler diagnostics, the linker's undefined references and make's own errors, and this linker line was none of them (see "Known limitations you may meet"). That line is counted since 2026-11-03, after that run: the same build now reads "Build failed (1 error, 0 warnings)." and the Issues navigator lists "error: cannot find -lhelper: No such file or directory" with no file (unit test only, on the Mac; not re-run on Haiku).

Not exercised on Haiku: a physical click or the file panel (the import went through the message), the Build Settings editor showing the `LIBPATHS` row and its German description, running the program that was built, a Release build, the Issues navigator's content after the link failure, linking a real prebuilt sibling library (the fixture only shows that the flags reach the linker), a `LIBS` word next to a `.so`, an absolute `$(wildcard ...)` pattern and paths with spaces.

Jamfiles with sources in subdirectories were not imported before 2026-11-03: `SubInclude TOP src ;` was only a warning, so the import ended with "no target with C or C++ sources was found", and SEARCH_SOURCE was ignored, so the sources were looked for in the wrong directory and the project did not build. A source named with a relative path, such as `src/main.cpp`, always worked. Not handled yet: SEARCH on `<files>`, SEARCH_SOURCE set inside `for` or `if`, Jamrules, jam's own Main rule, and two sources of the same name in one target (the generated build keeps one object directory, so one of them is lost). Covered by host tests, among them a copy of Haiku's own network preferences Jamfile and a fixture whose two Jamfiles are included from a third (`tests/fixtures/import/jam/subdirs`). On Haiku, on the branch, jam bound that fixture exactly as the importer does, File > Import wrote the expected project and both targets built and ran; on the merged tree (scripted, no screenshots) File > Import wrote `SubDirApp.hcproj` with the targets `SubDirApp` (`app/src/main.cpp`, `App.cpp` and `shared/Shared.cpp`, include directories `app`, `app/src` and `shared`) and `subdirtool` (`tool/src/main.cpp`) and two schemes, and both targets built. The limits on SubInclude (plain names, once, 32 levels) were tested on the Mac only.

Importing HaikuCode's own Makefile on Haiku logged "Imported Makefile as HaikuCode.hcproj" and four warnings, opened the project with its `src/app` and `src/core` groups, and Product > Build succeeded. A Jamfile imported and opened too. When a Jamfile's sources are not in the directory, the build fails with make's "No rule to make target" error, which the Issues navigator lists (see "The Issues navigator and inline annotations").

### The Project navigator

The Project navigator (Cmd+1) shows the project as a tree: the project at the top, then groups and files in the order they have in the project file, each with the icon Tracker shows for the file. Groups are only for organising files, like Xcode groups; they do not have to match directories and do not change the build.

- A single click on a file shows it in the Inspector.
- A double-click on a file opens it in a tab. A double-click on a group expands or collapses it. A double-click on the project at the top opens the Build Settings editor (see "Build and run").
- A right-click opens a menu with New File, Add Files to Project, New Group, Remove from Project and Delete Group.

The project commands, from the File menu or the right-click menu, all rewrite the project file in a canonical layout after every change. Comments you wrote by hand in a `.hcproj` are lost the first time HaikuCode saves it.

| Command | What it does |
|---|---|
| New File | Asks for a path relative to the project directory, such as `src/Extra.cpp`. It creates the empty file (and any missing directories, never overwriting an existing file), adds it to the selected group, opens it in a tab and, for a source, header or `.rdef` file, adds it to the active scheme's target. |
| New Group | Asks for a name and adds a group under the selected group. |
| New Unit Test Target | See "Tests". |
| Add Files to Project | Shows a file panel at the project directory and adds the chosen files to the selected group. Only files inside the project directory are accepted; others are refused with a message in the Console. Not yet verified on Haiku. |
| Remove from Project | Removes the selected file from the project and from every target. The file stays on disk. Not yet verified on Haiku. |
| Delete Group | Deletes the selected group, but only when it is empty. Not yet verified on Haiku. |

New File and New Group were verified on Haiku. A file's role in the target follows its extension: `.c`, `.cpp`, `.cc` and `.cxx` are sources, `.h`, `.hpp` and `.hh` are headers and `.rdef` is a resource. Other files are only listed in the group.

## Edit

### Tabs and the jump bar

Each open file has a tab, with a small "x" close box at its right end (a real click on the close box is not yet verified on Haiku). File > Close File (Cmd+W) closes the current tab, and Shift+Cmd+] and Shift+Cmd+[ move to the next and previous tab. Closing a modified file saves it first, without asking (except for the overwrite question under "Files changed on disk"); if the save fails or is cancelled, the tab stays open and the Console says why. Opening a file that is already open selects its tab. An unsaved tab is labelled with a bullet before its name; that marker is not yet verified on Haiku.

Above the text, the jump bar shows the full path of the file and, at its right, a pop-up of the file's symbols: functions, classes, structs, enums, namespaces and macros for C and C++ files, and the headings of a Markdown file. Choosing an entry moves the caret to that line and scrolls it into view. The pop-up's label follows the caret, and it says "No Selection" before the first symbol. The list is a best-effort scan and it is refreshed shortly after you stop typing. It misses some C++ constructs, such as operator overloads. A read-only tab, such as this guide when Help opens it, has "Read Only" at the right end of its jump bar (see "Help and About").

There is no Go to Line command. You reach a line through the jump bar, or by selecting a result in the Issues, Find, Symbols, Breakpoints or Tests navigators.

### The text

C and C++ files (`.c`, `.cpp`, `.cc`, `.cxx`, `.h`, `.hpp`, `.hh`) have a gutter at the left of the text: a narrow column for breakpoints, then right-aligned line numbers, and a tint on the current line, which follows the caret. Clicking a line number selects that line. The gutter widens when the file passes 999 lines. When the file is in a git repository and differs from its committed text, a bar at the left edge of the gutter marks the added lines green and the modified lines blue (see "Changes" under Source control); they were seen on Haiku in the light palette and in a dark one.

Syntax highlighting covers C, C++, `.rdef` resource files (C++ rules plus the resource compiler's keywords), Markdown and JSON. In the light colour scheme comments are grey, `#include` lines brown with the header name red, keywords purple, types teal, strings red and numbers blue. Highlighting follows your edits as you type. A dark palette is chosen when the document background is dark; the editor's dark palette was seen on Haiku once, with the document colours set dark by a test tool, and the rest of a dark desktop (panels, icons) not yet. Other file types are shown without colour.

![The Find navigator of HaikuCode after a search for SetToolTip. The Find field holds SetToolTip, the Replace field is empty, the Match case box is unchecked, and the Find and Replace All buttons are below them. The results are grouped by file, each match as a line number and an excerpt: src/ui/IconButtons.cpp (1) with its match on line 99 selected, src/ui/NavigatorView.cpp (1), src/ui/ProjectEditorView.cpp (2) and third_party/markedly/haiku/src/PreviewView.cpp (3). The status line under the list reads 7 matches in 4 files. The Editor area has four tabs, main.cpp, BuildPlannerTest.cpp, App.h and IconButtons.cpp, and IconButtons.cpp is selected, showing SetToolTip selected on line 99.](screenshots/project-find.png)

### Find in the file

Find (Cmd+F) shows the Find bar above the editor, with the selection as the search text if it is on one line, and puts the cursor in its field. The bar searches the file in the current tab. It offers:

- the Find field, which searches as you type from the start of the current selection;
- a Match case box, which is off by default (case is folded for ASCII letters only);
- Previous and Next buttons, and Find Next (Cmd+G) and Find Previous (Shift+Cmd+G) in the Find menu; Enter in the field also finds the next match, and the search wraps around at the end of the file;
- a status that reads "1 of 3", or "Not found";
- Use Selection for Find (Cmd+E), which copies the selection into the field;
- Done, Hide Find Bar in the Find menu, and Escape in the field, all of which hide the bar and return to the text.

The Find menu is enabled when a file is open. Moving between several matches with Next and Previous is not yet verified on Haiku. The bar only finds; to replace text across files use the Find navigator.

### Save

Save (Cmd+S) saves the current tab and Save All (Shift+Cmd+S) saves every modified tab. HaikuCode saves atomically: it writes a temporary file next to the original, copies the original's permissions and all its BFS attributes (the MIME type among them) onto it, and renames it over the original, so a failed save never leaves a half-written file. Build, Run, Debug and Test save every modified file first, and Quit saves them too; if a save fails or you answer Cancel to the overwrite question below, the build does not start and the window stays open so you can read why in the Console.

### Files changed on disk

HaikuCode notices when another program (a git checkout, another editor) changes or deletes a file that is open in a tab. It looks when the window is activated, when you select the tab and just before a save, by comparing the file's modification time (in whole seconds) and size with the ones it recorded when it loaded or last saved the file. HaikuCode's own saves never trigger it.

- A tab with no unsaved edits reloads silently, and keeps its selection and, as far as the new text allows, its scroll position.
- A tab with unsaved edits asks "<name> was changed on disk. Reload it and discard your edits?" with the buttons Reload and Keep Mine (the default, and what Escape chooses). Keep Mine keeps your text and does not ask again about that version of the file.
- A save after Keep Mine, or of a file that changed since you opened it, asks "<name> was changed on disk since you opened it. Overwrite it?" with Overwrite and Cancel. Overwrite writes your text over the newer file. Cancel writes nothing, leaves the tab modified, logs nothing and stops whatever wanted the save, a build for example.
- A file that was deleted is logged once in the Console ("<path> was deleted on disk; Save recreates it."), and Save writes it again without asking.

The silent reload, both alerts, Keep Mine, Cancel and Overwrite (through Save All), and the deleted-file line were verified on Haiku. The saves before a build, a close or a quit go through the same code.

### The Inspector

The Inspector follows the selected tab, or the file you click in the Project navigator. It shows the file's Name, its Type (the MIME type, or the extension if the file has none) and its Full Path. For a file in the project it also shows Target Membership: one check box per target. Switching a box on or off adds the file to or removes it from that target's source, header or resource list, and saves the project file.

### Resource files

An `.rdef` file opens in a tab with syntax highlighting. When an application target lists `.rdef` files as resources, a build compiles them with `rc`, attaches the result with `xres` and runs `mimeset` on the product. The application's signature is the one in the `.rdef` file: the Signature field of the Build Settings editor edits the project file's own `signature` line, which the build does not use, so keep the two in step by hand.

## Build and run

### Schemes and configurations

A scheme says what the toolbar builds, runs, debugs and tests: one target, and a configuration for each action (Build, Run, Debug and Test), plus the arguments, the environment variables and the working directory that Run and Debug share. A project can have many schemes, for example one for each of its targets, or two for the same target (a Debug and a Release run of a tool with different arguments). The scheme pop-up in the toolbar, and Product > Scheme, select the active scheme, and HaikuCode remembers your choice. The pop-up shows "No Scheme" until a project is open.

![The Edit Scheme window of HaikuCode at 486 by 463 pixels, opened on the default scheme Tool of a command-line tool, with the action Run selected in the list at the left, which also lists Build, Debug and Test. At the top are the fields Name, filled in as Tool, and Target, a pop-up that reads Tool, and under them a grey note that this scheme is made automatically for its target and that OK saves it to the project file. The Run card has a Configuration pop-up that reads Release, an Arguments box with the two lines --first and two words, an Environment box with the line SCHEME_LAB=hello from the scheme and a Working directory field that holds data, with a note that empty means the project directory. Cancel and OK buttons are at the bottom right.](screenshots/scheme-editor-run.png)

#### The scheme selector

Besides the schemes, the pop-up and the menu list three commands under a separator:

- Edit Scheme... opens the editor on the active scheme.
- New Scheme... opens the editor on a new scheme for the active scheme's target, with a name that no other scheme has, such as "Tool 2". The scheme exists only when you press OK.
- Delete Scheme asks "Delete the scheme ... from the project?" and removes the active scheme from the project file. It is disabled for a default scheme.

The commands have no keyboard shortcut. Choosing a command does not mark it and does not change the pop-up's label, which keeps naming the active scheme.

Every target has a scheme in the selector, even when the project file has none for it. A target that no scheme of the file names gets a default scheme: it is named after the target (with " 2", " 3" appended if the name is taken), it builds the configuration Debug if the project has one, else the first configuration, and it has no arguments, environment or working directory. A default scheme looks like any other one in the selector and is not in the `.hcproj` file until you save it from the editor, so opening a project never changes it. It cannot be deleted. When you delete a stored scheme, its target gets its default scheme back, and that becomes the active one. A unit-test target has a default scheme too. A new project is written with one scheme, which builds the Debug configuration, and a target added later has a default scheme. A project with no configuration at all has no schemes: add a configuration first.

#### The Edit Scheme window

The window has the scheme's Name and Target at the top, and the actions Build, Run, Debug and Test in a list on its left; it opens on Run. The card on the right shows the selected action's settings:

- Build: Configuration. Build and Clean use it.
- Run: Configuration, with the choice "Same as Build" (the default), Arguments (one per line), Environment (one NAME=value per line) and Working directory (empty means the project directory; a relative path starts there, and a path that begins with `/` is used as it is).
- Debug: Configuration, with "Same as Build". Debug uses the arguments, environment and working directory of Run.
- Test: Configuration, with "Same as Build". Product > Test builds every unit-test target with it.

OK checks the scheme and saves it, and Cancel throws the changes away. The `.hcproj` file is rewritten, the scheme stays the active one (under its new name if you renamed it), and the Console says "Saved the scheme <Name>." If the scheme cannot be saved, an alert tells you why (for example "The scheme cannot be saved: a scheme named 'Tool' already exists", or "The environment cannot be read: line 2: ..." for a line that is not `NAME=value`) and the window stays open. A name must differ from the name of every other scheme in the selector, the default ones included. In the Name and Working directory fields Enter acts as OK and Escape as Cancel; the window has no default button, because Enter in the Arguments and Environment boxes starts a new line.

Only one Edit Scheme window is open at a time (choosing Edit Scheme... again brings it forward). Closing the project closes it, and so does deleting a scheme.

An argument is one argument: a line `two words` is passed as a single argument, with the blanks at its ends removed, and a blank line is skipped. An environment line is `NAME=value`, where NAME is made of letters, digits and `_` and does not start with a digit; blanks around the name and the value are removed, the value may be empty, and a later line for the same name overrides an earlier one and the variable that HaikuCode itself has.

#### What each action uses

| Action | Configuration | Also uses |
|---|---|---|
| Product > Build, Product > Clean, the Build button, the chat's `build` tool | Build | |
| Product > Run, the Run button | Run | Builds that configuration first, then starts its product with the scheme's arguments, environment (on top of the environment HaikuCode itself has) and working directory |
| Product > Debug, the Debug button | Debug | Builds that configuration first, then starts gdb in the working directory with the environment, so that the program inherits both (gdb runs with the variables too), and passes the arguments to the program |
| Product > Test, the Tests navigator's Run | Test | Every unit-test target is built in the active scheme's Test configuration, whatever the scheme's own target is |

Where Run, Debug or Test have no configuration of their own, they use Build's. If the working directory does not exist, Run fails before anything starts and the Console says why ("cannot change to directory ..."). If the scheme's target is a library (a shared or static library), Run and Debug build it and then the Console says "<Target> is a library: there is nothing to run." and nothing is started; the activity text keeps the result of the build.

![The HaikuCode window at 1401 by 901 pixels after Product > Run on a scheme whose target is a shared library. The scheme pop-up reads Kit, the activity text reads Build Succeeded, and the Console ends with the g++ line that links libKit.so, Build succeeded. and Kit is a library: there is nothing to run. The Tests navigator on the left lists the unit-test target LabTests with one passing test, and the Editor area reads No Editor.](screenshots/scheme-library-run.png)

![The HaikuCode window at 1401 by 901 pixels after Product > Test with the scheme Tool Lab in the pop-up. The Tests navigator lists the unit-test target LabTests, its suite LabTestsTest and its test Example, each with a green mark, the status line reads 1 passed, 0 failed, 0 errors and the activity text reads Tests Passed. The Console ends with Tests: 1 passed, 0 failed, 0 errors and Saved the scheme Tool Lab.](screenshots/scheme-selector-toolbar.png)

#### In the project file

Schemes are `scheme` blocks of the `.hcproj` file (see `docs/project-file-format.md`). The editor writes them in the canonical order, and you can still edit the file by hand. Besides `target`, `configuration` and `argument`, a scheme block can now hold:

```
scheme Tool Release
	target Tool
	configuration Debug
	run-configuration Release
	test-configuration Release
	argument --first
	argument two words
	environment SCHEME_LAB=hello from the scheme
	working-directory data
end
```

`run-configuration`, `debug-configuration` and `test-configuration` name the configuration of those actions (left out, they mean `configuration`), `environment` is repeatable, and `working-directory` is relative to the project directory unless it begins with `/`. A configuration name that the project does not declare is an error that names the line.

These keys need file format version 2. HaikuCode writes `format 2` only for a project in which some scheme uses one of them, and `format 1` otherwise, so a project that does not use them stays as it was, and goes back to `format 1` when the last use is removed. The reason is the 1.0.1 alpha build: it refuses a file that says `format 2`, which keeps it from opening such a project and silently dropping the new keys when it saves, and it opens every project that stays at `format 1`. (This follows from reading 1.0.1 alpha's parser; it was not tried on Haiku.)

#### What was and was not tried on Haiku

On 2026-11-03, between 19:52 and 20:10 EST, the scheme selector and editor were built and driven by script (the `hey` tool; no physical mouse or keyboard) on the machine of the other checks (R1/beta6 hrev60299, x86_64, gcc 13.3.0), with a scratch project that had an application with a stored scheme, a command-line tool, a shared library and, later, a unit-test target. The toolbar pop-up and Product > Scheme listed the same schemes, a separator and the three commands, marked the active scheme only and kept its name on the pop-up after a command; Run of a default scheme built Debug and ran in the project directory; the editor set Release, two arguments, a variable and a working directory and wrote `format 2`, after which Run built Release and the program printed its arguments, the variable and the new directory, Debug did the same under gdb, and a Test configuration of Release made Product > Test build the unit-test target in Release; an environment line without `=` showed the alert, kept the window open and left the file unchanged; renaming a scheme moved the label, the mark and the remembered scheme; deleting a scheme through its alert returned the file to `format 1`; New Scheme... proposed "Tool 2"; Delete Scheme was disabled for a default scheme; and Run on the library built it and logged the library message. The three figures above are screenshots from that machine. Not tried: a physical mouse click on the menu items, the open pop-up on screen, an alert on screen and the German texts. Two changes were made after that run, the removal of a keyboard shortcut that Edit Scheme... had and the closing of the editor when its scheme is deleted. On the merged tree with the version moved to 1.0.2 alpha (2026-11-03, 20:46 to 20:54 EST, driven by script) both were checked: with the editor open, Delete Scheme through its alert closed the editor together with the alert and the file went back to `format 1`, and Edit Scheme... shows its label with no shortcut (`hey` cannot read a menu item's shortcut and a key posted with `hey` does not reach window shortcuts, so the missing shortcut is shown by the source only; a real keystroke was not tried).

### Build, Clean, Run, Stop

- Product > Build (Cmd+B, or the hammer button at the left of the toolbar) generates the Makefile for the active scheme's Build configuration and runs `make` on it, using as many parallel jobs as the machine has processors. The activity text shows "Building <Target>: <Configuration>" and then "Build Succeeded" or "Build Failed (N errors)". A second Build with nothing changed says there is nothing to be done.
- Product > Clean (Shift+Cmd+K) removes the product, the objects and the compiled resources.
- Product > Run (Cmd+R, or the Run button) builds the scheme's Run configuration, and when the build succeeds runs the product with the scheme's arguments, environment and working directory (the project directory, unless the scheme names another). The program's output appears in the Console. For a library target it builds and then says there is nothing to run.
- Product > Stop (Cmd+. or the Stop button) stops a build, a running program, a test run or a debug session. A program gets SIGTERM, and if it is still running 3 seconds later HaikuCode kills it and logs "Process ignored SIGTERM; killed." Quitting HaikuCode does the same.

Build, Run and the others are disabled while something is running; Stop is enabled then. They need an open project and a scheme. HaikuCode never builds more than one thing at a time.

### The generated Makefile

You do not write a Makefile. HaikuCode writes one for each target and configuration at `build/<Target>-<Configuration>/Makefile` in the project directory, rewrites it before every build when its content changed, and builds the objects and the product in the same directory. Do not edit it. It calls `g++` with `-std=c++17` for C++ sources and `gcc` for C sources, `ar rcs` for static libraries, and for applications with resources `rc`, `xres` and `mimeset`. Generated Makefiles do not support paths with spaces. Two sources that would give the same object name (for example `main.c` and `main.cpp`) are refused with a message, and so are sources with an extension other than `.c`, `.cpp`, `.cc` or `.cxx`.

### The Issues navigator and inline annotations

HaikuCode reads the compiler, linker and `make` output as it comes. Errors, warnings and notes go to the Issues navigator (Cmd+5). A failed build shows the Issues navigator for you and logs "Build failed (N errors, M warnings)." Selecting an issue opens its file and selects the offending line.

Errors of make's own count too. When a source file of the target is missing, make stops with "No rule to make target '...', needed by '...'.  Stop.", which names no file of yours, so the Issues navigator lists it as "error: No rule to make target ..." and selecting it opens nothing; an error that names a makefile and a line, such as "Makefile:12: *** missing separator.  Stop.", is listed with them. The line that make adds after a failed command, such as `make: *** [Makefile:20: objects/main.o] Error 1`, is not counted, because the command's own error is listed already; nor is "Waiting for unfinished jobs". On Haiku, a project whose `main.cpp` was missing read "Build Failed (1 error)" with the "No rule to make target" error listed, and selecting that issue did nothing (seen again on the merged tree on 2026-11-03: "Build Failed (1 error)" in the activity text, "Build failed (1 error, 0 warnings)." in the Console after make's "No rule to make target" line, and one item "error: No rule to make target ..." that opened nothing and logged nothing when selected). The chat's `build_issues` tool lists such an error without a file as "error: message" too. The linker's "cannot find" line, such as `ld: cannot find -lhelper: No such file or directory` (also for an object or library named by path), counts as one error and is listed the same way, as "error: cannot find -lhelper: No such file or directory", with no file to open; `collect2: error: ld returned 1 exit status` is not counted, on purpose, because it only repeats that the link failed. This is unit test only, on the Mac; it has not been seen on Haiku. A command that fails without a compiler, linker or make error that HaikuCode recognises (for example a failing `rc` or `xres`) still leaves the activity text at "Build Failed (0 errors)": its output is in the Console.

In the editor, a failed build marks each offending line with a red badge holding the message at the end of the line and a red marker in the gutter. The badges stay attached to their lines as you edit, and they are cleared when the next build starts. Warnings are drawn the same way in yellow, as the figure shows, and notes in blue (a note has not been seen on Haiku).

![The Issues navigator after a failed build of a copy of HelloHaiku, with one error and two warnings. The navigator lists the error, which is selected and reads main.cpp:25 expected ',' or ';' before BLayoutBuilder, and two warnings about unused variables at lines 20 and 24. In the editor tab main.cpp line 25 is selected and ends in a red badge with the error message, with a red marker in the gutter, and lines 20 and 24 end in yellow badges reading unused variable unused and unused variable label, with yellow markers. The toolbar activity text reads Build Failed (1 error), and the Console ends with the compiler's caret line, the make error and the line Build failed (1 error, 2 warnings).](screenshots/issues-navigator.png)

### The Console and its Input line

The Console in the Debug area shows the build commands and their output, the program's output, and HaikuCode's own messages. The Clear button empties it. HaikuCode does not clear it when you switch projects.

The Input line under the Console sends what you type, followed by a newline, to the standard input of the running program (and, during a debug session, to the program through gdb). It works while a program runs under Run or under the debugger; at other times the Console says "No process is running."

### Build Settings

View > Project Settings, or a double-click on the project at the top of the Project navigator, opens a project tab with a Build Settings editor:

- Target (pop-up), Type (pop-up), Signature, Libraries and Include paths of the selected target;
- a Build Settings grid: one row per setting (hold the pointer over a name for a description), a column for All configurations and one column per configuration;
- a Configuration Defaults grid for settings that apply to a whole configuration.

The settings the Makefile generator understands are `OPTIMIZE` (the -O level), `DEBUG` (not 0 adds -g), `DEFINES`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `LIBPATHS` (library directories: each word is passed as `-L<word>` ahead of the `-l` flags, relative to the project directory unless it begins with `/`), `CC` and `CXX`. For the flag, define and library-directory settings the layers add up (configuration, then target, then target-for-configuration); for the others the most specific value wins. A field commits when you press Enter or leave it, the project file is rewritten, and an empty value removes the setting. The editor changes the targets and configurations that exist; it cannot add or remove targets or configurations; schemes have their own editor (see "Schemes and configurations"). An include path that begins with `/` is passed to the compiler as it is (`-I/boot/system/develop/headers/private/interface`); any other is relative to the project directory.

## Debug

HaikuCode debugs through gdb, not through Haiku's own Debugger. Install it with `pkgman install gdb`; without it, starting a debug session logs "gdb not found. Install it with: pkgman install gdb". Use a configuration that has debug information (the Debug configuration of a new project does: its `DEBUG` setting is 1).

### Start and stop

Product > Debug (Opt+Cmd+R, or the Debug button) builds the active scheme in its Debug configuration and, when the build succeeds, starts gdb on the product, sets your breakpoints and runs the program with the scheme's arguments, environment and working directory (gdb is started in that directory with those variables, so the program inherits both). For a library target it builds and says there is nothing to run. The activity text shows "Debugging <Target>", then "Running" or "Paused at main.cpp:15". Only one session can run at a time. Stop Debugging (Debug menu, or Stop) ends the session: it interrupts a program that is running, asks gdb to exit and kills gdb if it has not exited after 2 seconds. When the program itself exits, the Console reports its exit code and the session stays open until you stop it (read from the code; not yet verified on Haiku). Quitting HaikuCode or closing the project during a session also ends it, which is not yet verified on Haiku.

### Breakpoints

Click in the narrow column at the left of the gutter, beside a line, to set or clear a breakpoint: a blue tag appears on the line. Clicking a line number does not set one. The Breakpoints navigator (Cmd+8) lists them as `path:line`, the path relative to the project's directory (such as `src/app/App.cpp:31`) or the full path for a file outside it; selecting one opens the file at the line. The Delete or Backspace key in that list removes the selected breakpoint (not yet verified on Haiku), and Product > Delete All Breakpoints removes all of the open project's breakpoints (exercised on Haiku through the message its menu item sends). Breakpoints are saved in the settings as soon as they change, so they come back after you quit and restart. A breakpoint you set or clear during a session reaches gdb at once (not yet verified on Haiku). If you edit the file and the breakpoint moves, the new position is used from the next session. A breakpoint belongs to the project that was open when you set it: the gutter and the Breakpoints navigator show only the open project's breakpoints, and a debug session sends only those to gdb. A breakpoint set while no project is open belongs to no project and shows only then. Breakpoints saved by HaikuCode 1.0.1-alpha, which kept one list for all projects, belong to no project: File > Close Project shows them, and Delete All Breakpoints there removes them. A project's breakpoints are not tied to a target, so a session still sends one in a file that the program being debugged does not contain (a test target's file, say); gdb then prints "No source file named ..." in the Console and carries on. The figure below was taken before breakpoints were kept per project: the "No source file named ..." line in its Console came from a breakpoint of the HaikuCode project. On the merged tree (2026-11-03, 13:18 to 13:40 EST) a breakpoint set on line 23 of `src/main.cpp` in a scratch copy of HelloHaiku showed in the Breakpoints navigator as `src/main.cpp:23` with the blue gutter tag and was saved in the settings with that project's `.hcproj` path beside the four entries without a project; opening HaikuCode's own `HaikuCode.hcproj` then showed an empty Breakpoints navigator, with neither that breakpoint nor the four without a project.

### Stopped state

When the program stops at a breakpoint, HaikuCode opens the file, marks the line with a green arrow and tint, shows the activity text "Paused at <file>:<line>", and on the first stop of a session shows the Debug navigator (Cmd+7). The Debug navigator lists the stack frames; selecting a frame opens its source line and loads that frame's variables into the Variables list in the Debug area. The Variables list is an outline of the selected frame's locals, each shown as `name = value  (type)`. A struct, class or array has a latch: click it, or select the row and press the right arrow key, to see its members. The members of a class show directly under it, without gdb's public, private and protected groups; a base class is a row of its own, and the elements of an array are shown as `[0]`, `[1]` and so on. The values update when you step in the same function; rows you opened stay open across steps, and open again when you come back to a function you had opened them in (they are remembered per function and call depth). Selecting another frame, stopping in another function or the end of the program starts the list over. There are no pretty printers, so a `std::string` or `BString` shows its raw members, and there are no watch expressions. Seen on Haiku on 2026-11-03 with scripted messages: on the branch, a class, its base class and a member struct were expanded and stayed expanded across a step, and the debugger tests passed against the real gdb; on the merged tree (no screenshots, so only row counts were read) a breakpoint and Debug stopped at the line, opening rows with the right arrow key grew the list (a struct from 3 to 5 rows, a derived class from 5 to 7, its base class from 7 to 8, an int[3] from 8 to 11) and all 11 rows stayed open after a Step Over. Not seen: a mouse click on a latch, the text of the rows on screen, selecting another frame with rows open, and a pointer in a live session. While the program runs, the Variables list and the frames are empty, and they fill again at the next stop.

![HaikuCode paused in a debug session of the HelloHaiku example. The scheme pop-up reads HelloHaiku and the activity text reads Paused at main.cpp:23. The Debug navigator is selected in the Navigator and lists one stack frame, 0 main, main.cpp:23. The Editor area shows HelloHaiku's main.cpp with line 23, the BStringView line, marked by a green execution arrow in the gutter and a green tint across the line. In the Debug area the row of icon buttons has Continue, Step Over, Step Into and Step Out enabled, Pause dimmed and the round Clear button at the right. The Variables list shows application, window and label with their values and types, and the Console shows gdb's message that it has no source file named src/app/main.cpp of the HaikuCode project, followed by the line Breakpoint 1, main () at HelloHaiku's main.cpp:23.](screenshots/debugger-paused.png)

### Continue, pause and step

The row of buttons in the Debug area, and the Debug menu, control a paused program: Continue (Ctrl+Cmd+Y), Step Over (Shift+Cmd+O), Step Into (Shift+Cmd+I) and Step Out (Shift+Cmd+T). Pause (Ctrl+Cmd+.) interrupts a running program; it is enabled only while the program runs, and the others only while it is stopped. Stepping and continuing from the row of buttons is not yet verified on Haiku; the same actions from the Debug menu were exercised, and so were the buttons' enabled states. Pause sends SIGINT to the program alone, not to gdb.

### What the debugger does not do

One session at a time; no watch expressions and no pretty printers; no watchpoints, conditional breakpoints, register or memory views. The debugger's own harmless line "setpgrp failed in child" is filtered from the Console.

## Find in the project and symbols

### Find navigator

The Find navigator (Cmd+4) searches every file listed in the project's groups for a piece of text. Choose Find > Find in Project (Shift+Cmd+F), which needs an open project, to show it with the cursor in the Find field; a one-line selection in the editor becomes the search text. Type the text and press Enter, or click Find. Searching is plain text, not regular expressions, and there is no whole-word option. Match case is off by default and then folds ASCII letters only; Match case on is not yet verified on Haiku. Files that are open in tabs are searched from their editor text, so unsaved edits are found, and files that are on disk but not in the project's groups are not searched.

Results are grouped by file, each as "path (count)" with its matches below it as "line: excerpt", in line order, and the status line says "N matches in M files". Selecting a match opens the file with exactly that match selected.

Replace All replaces the Find text with the Replace text in every file in the results. It searches again first, makes the replacements in the editor, one tab per changed file, and leaves the tabs modified and unsaved, so you can look at them, undo them or save them with Save All. The Console reports "Replaced N occurrences in M files." You cannot replace a subset of the matches.

### Symbols navigator

The Symbols navigator (Cmd+3) lists the functions, classes and other symbols of the project's C and C++ files (`.c`, `.cc`, `.cpp`, `.cxx`, `.h`, `.hh`, `.hpp`, `.hxx`), sorted by name without regard to case. Each entry reads like `MainWindow::_Log — function, MainWindow.cpp:880`. The Filter field narrows the list as you type, matching a part of the name (including its scope) without regard to case, and the status line shows the number of symbols. Selecting an entry opens the file and selects the line.

The index comes from `ctags` (Universal Ctags from HaikuPorts, `pkgman install ctags`) when it is installed. Without it the navigator falls back to the same built-in scanner as the jump bar, says "ctags is not installed; built-in outline" and logs the install hint once per project. Prototypes and declarations are not listed when ctags builds the index. The index is rebuilt when a project opens, after every save and after every change to the project's file list.

![The Symbols navigator of HaikuCode listing 4,040 symbols sorted by name without regard to case, with an empty Filter field above the list. Entries read like MainWindow::_AddFiles, function, followed by the file name and line, and the longer ones are cut off at the right edge of the pane. The status line under the list reads 4,040 symbols. The Editor area has three tabs, main.cpp, BuildPlannerTest.cpp and App.h, and App.h is selected, showing its header comment, include guard and the start of class App, with the jump bar reading No Selection. The Console shows the finished test run, 285 passed.](screenshots/symbols-navigator.png)

## Source control

The Source Control navigator (Cmd+2) shows the state of the git repository that contains the project, and can commit selected files. It runs the `git` command line, so git must be installed (`pkgman install git`).

- The first line shows the branch, its upstream and how far they differ: "Branch: main, up to date with origin/main", "Branch: main, 1 ahead of origin/main", "Branch: main, 1 behind origin/main" or "Branch: main, 1 ahead and 1 behind origin/main". A branch without an upstream shows "Branch: <name>", a branch whose upstream no longer exists shows "Branch: <name>, <upstream> is gone", and a detached head shows "Detached HEAD".
- Below it the changed files are listed, each as a badge letter, two spaces and the path relative to the repository root. A renamed file also shows the old path. You can select several files. HaikuCode asks git for the status at the repository root, so a project in a subdirectory of the repository (the HelloHaiku example inside the HaikuCode checkout, for instance) lists root-relative paths, which open and commit correctly.
- Message is the commit message field. Commit is enabled when the message is not empty and at least one file is selected. It stages the selected files that have changes in the working tree and commits exactly the selected files. git's output goes to the Console, a successful commit clears the message and the list refreshes.
- Refresh reads the status again. The list also refreshes when you open a project, save a file, change the project's file list, reselect the navigator, show it from the View menu or the tab strip, and after a build, a test run or a clean.
- A double-click on a file opens it (a physical double-click is not yet verified on Haiku; the invocation message it sends was exercised). Deleted and ignored files and untracked directories have nothing to open.

| Badge | Meaning |
|---|---|
| M | Modified |
| A | Added |
| D | Deleted |
| R | Renamed |
| C | Copied |
| T | Type changed |
| ? | Untracked |
| U | Unmerged |

M, A, D, R and ? have been seen on Haiku, with the index and working-tree combinations that git reports (modified in both, staged only, unstaged only), for paths with a space or a non-ASCII character in the name, and for an untracked directory; C, T and U have not. The status HaikuCode asks git for does not include ignored files, so the badge `!` that is reserved for them does not normally appear. If the project is not in a repository the navigator says "Not a git repository" (once, without repeating it in the Console); if git is missing it says "git is not installed" and logs the install hint. A commit that git refuses, for example without a configured `user.name`, shows git's message in the Console; those failure paths are not yet verified on Haiku. Commits of several files, of a deletion together with an untracked file and of non-ASCII names were checked on Haiku against `git log --stat`.

This is not a git client. It has the Changes view (see below) but no staging control beyond the selection, and no pull, push, branch, merge or discard.

![The Source Control navigator of HaikuCode. The first line reads Branch: main, up to date with origin/main. Below it the list has two changed files, each with the badge M: README.md and examples/HelloHaiku/src/main.cpp. At the bottom of the pane are an empty Message field, a Refresh button and a dimmed Commit button. The Editor area has six tabs, user-guide.md, setext.md, architecture.md, MainWindow.cpp, README.md and main.cpp, and main.cpp of HelloHaiku is selected, with two added comment lines, // changed and // changed 2, at its end; the Console is empty.](screenshots/source-control-navigator.png)

### Changes

View > Show Changes (Opt+Cmd+Return) replaces the editor of the current tab with a unified diff of the file against its text in the last commit (HEAD), the way Xcode's Code Review shows a change. The same item reads Hide Changes while the view is showing, and brings the editor back where you left it, with the selection and the scroll position unchanged. The item is enabled when the file has changes or while the view is showing. The text that is compared is the text in the editor, so edits you have not saved are included, and a file that is not in the repository yet (untracked or newly added) shows as all added.

![The HaikuCode window with the Changes view of main.cpp of HelloHaiku in the Editor area. The Editor area shows main.cpp in its Changes view with three hunks. Each hunk header row, @@ -10,7 +10,7 @@, @@ -18,9 +18,9 @@ and @@ -29,3 +29,6 @@, is on a blue tint, and each line has its old and its new line number. Removed lines, among them the signature line, the window title "HelloHaiku" and the label "Hello, Haiku!", are on a red tint, and the lines that replace them, with "Hello thereHaiku" in the signature and the window title and "Hello there, Haiku!" in the label, are on a green tint. The last hunk adds three lines on a green tint, a blank one, // added at the end and // and one more. The Source Control navigator on the left reads Branch: master and lists A src/Added.cpp, M src/main.cpp and ? notes.txt. The Console is empty.](screenshots/changes-view.png)

The view lists the changes in blocks, called hunks. Each hunk starts with a header row such as "@@ -10,6 +10,8 @@" and shows the changed lines with up to three unchanged lines around them; hunks that would touch are joined. Each line shows its old and its new line number, a marker (+ for an added line, - for a removed line, a space for an unchanged one) and the text, with tabs shown as 4 columns. Added lines are on a green tint and removed lines on a red one, in darker tints when the document background is dark (seen on Haiku with the document colours set dark). There is no syntax colouring. The view is read-only: it scrolls with the mouse wheel and its scroll bars, not with the keyboard, and the line numbers scroll with the text. When the file has no changes it reads "No changes". Find, Go to Line, opening a search result, an issue, a symbol or a breakpoint, and choosing a Markdown layout all bring the editor back. A Markdown tab and a JSON tab have the view too.

The gutter shows the same changes as a narrow bar at its left edge: green for an added line and blue for a modified one (the added lines of a block in which lines were also removed). Removed lines can only be seen in the Changes view. The bars stay on their lines while you type and are worked out again a moment after you pause. A Markdown tab has no gutter, so no bars; a JSON tab has a gutter and gets them.

In the Source Control navigator, a secondary click on the list shows a menu with Open and Show Changes. Show Changes opens the selected files straight in their Changes view. It works for modified, added and untracked files; deleted and ignored entries and untracked directories open nothing, as with a double-click. A secondary click on a row that is not selected selects it first; on a selected row the menu acts on the whole selection.

HaikuCode asks git for the committed text when a file is opened or reloaded, when you select its tab, after you save, and each time the Source Control navigator has read the status, so after a commit the view and the bars empty. Typing does not run git again: a moment after you pause, your text is compared with the committed text HaikuCode already has. If the file is not in a git repository, or git is not installed, the view reads "No changes" and nothing is logged. Any other git failure is logged once for that file in the Console, and nothing is marked as changed.

On Haiku (2026-11-03) the view was seen working on a scratch repository made from a copy of the HelloHaiku example, driven by scripted messages rather than a physical pointer: the gutter bars, the three hunks of a modified file, Hide Changes returning to the same place, an added file and an untracked file shown as all added, an unsaved edit appearing in the view about a second after it was typed, the view and the bars emptying after a commit, and the dark colours. It was seen again on the merged tree (2026-11-03, 13:18 to 13:40 EST, scripted messages, a scratch repository made from a copy of HelloHaiku with one commit): a line inserted and `window->Show();` deleted in `src/main.cpp` gave a green bar on the inserted line 14, and none for the removed line, as designed; Show Changes (its message) showed two hunks, `@@ -11,6 +11,7 @@` with the added line on green and `@@ -24,7 +25,6 @@` with the removed line on red, with the old and new line numbers; and Hide Changes brought the editor back at the same current line. A JSON tab gets the bars and the view because the editor schedules the comparison before its JSON work; that is what the code does, and it was not tried on Haiku. Not yet verified on Haiku: the Opt+Cmd+Return keystroke itself and the label and enabled state of the menu item (only the message the item sends was tried), a physical secondary click on the navigator's menu (the command it sends was tried), a Markdown tab or a JSON tab in the Changes view, a rewrite of more than 1000 lines, using the view from the keyboard, and the cases where git is not installed or the file is outside any repository.

## Tests

HaikuCode runs unit tests written with CppUnit, in the style of the unit tests of Haiku itself, and shows the result in the Tests navigator. Install CppUnit first with `pkgman install cppunit_devel`. You need it on the machine that builds the tests of any project with unit-test targets, not to run HaikuCode.

### Add a unit-test target

A target of the type `unit-test` is a command-line program linked with `cppunit`. File > New Unit Test Target asks for a name (a letter followed by letters, digits, `_` or `-`) and:

- writes `tests/<Name>/<Name>Test.h`, `tests/<Name>/<Name>Test.cpp` (a test class with one example test, `Example`, and a root suite function `addonTestFunc()`) and `tests/<Name>/TestRunner.cpp` (the runner, generated by HaikuCode);
- adds a target `<Name>` of type unit-test, with `library cppunit`, to the project, and the three files to a group named Tests;
- logs a reminder to install cppunit.

It refuses when the target or any of the files already exists. The generated target was built and run on Haiku at the first attempt.

### The runner and its output

The generated `TestRunner.cpp` is what makes HaikuCode understand your tests, so any test program that speaks the same protocol works. Run with no arguments it runs every test. With `--list` it prints the full name of every test, one per line, and exits. With one or more names it runs the tests whose full name is that name or starts with that name and a `/`. The full name of a test is the names of its suites below the root suite, then its own name, joined with `/` (for a target named KitTests, the example test is `KitTestsTest/Example`). For each test it prints `<name>: OK (<n> us)`, `<name>: FAILED (<n> us)` or `<name>: ERROR (<n> us)`, and after a failed test one detail line per failure, `  <file>:<line>: <message>`. The last line is `Ran N tests, P passed, F failed, E errors`. The exit code is 0 when everything passed, 1 when a test failed and 2 when a name matched no test.

### Run the tests

The Tests navigator (Cmd+6) shows each unit-test target, its suites and its tests, each with a mark: a grey ring when not run, amber while running, green when passed and red when failed or in error. A failed test has its failure lines under it. A target that has not been built yet reads "<Target> (not built yet)", because the navigator learns the test names by running the program with `--list`. A status line summarises the last run (for example "285 passed, 0 failed, 0 errors"), and the Run button runs the selected target, suite or test, or all targets if nothing is selected.

Product > Test (Cmd+U) builds every unit-test target (in the Test configuration of the active scheme, which is its Build configuration unless the scheme names another), lists and runs it, and shows the Tests navigator. The Console gets the failure lines and a summary such as "Tests: 1 passed, 1 failed, 0 errors", and the activity text becomes "Tests Passed" or "Tests Failed (N)". A run that names a test that does not exist counts as failed. The item is enabled when the project has a unit-test target. A double-click on a failure, or on a failed test, opens the file at that line. Stop during the build or the run was verified on Haiku.

What the unusual outcomes look like, all verified on Haiku with `examples/UnitTestDemo` in the source tree:

- A test that crashes: the runner ends without a summary line, and HaikuCode marks the test that was running as ERROR (red) with the detail "The test runner ended while running this test (exit code N).", leaves the tests after it grey and counts it in the status line and in the activity text ("Tests Failed (2)" for one failure and one error). Haiku's own crash handling shows an alert for the crashed runner that blocks the run until you dismiss it.
- A test that never returns and ignores SIGTERM: Stop sends SIGTERM and, 3 seconds later, kills the runner with "Process ignored SIGTERM; killed."
- Several unit-test targets: they run queued, one after the other; each one is built and then run before the next one is built.
- The Release configuration: Product > Test uses the Test configuration of the active scheme. The default scheme of a unit-test target builds Debug; to test in Release, set the Test configuration of a scheme to Release in the Edit Scheme window (see "Schemes and configurations"), or select a scheme of the unit-test target whose Build configuration is Release. On Haiku (2026-11-03) a Test configuration of Release made Product > Test build the unit-test target in Release and pass, and with the target's default scheme active it built Debug; before the scheme editor the same worked through a scheme added to the `.hcproj` by hand, and the target was built with `-O2` and ran.
- A failure opens the file at the line. The file name in a failure of a run started from HaikuCode is an absolute path; `make test` of HaikuCode's own tree prints `tests/<file>`, because its tests are compiled with `-fmacro-prefix-map`.

A unit-test target that fails to build has not been tried on Haiku. Two smaller things were seen and left as they are: after you switch to a scheme whose products are not built, the tree keeps listing the old tests, and after Stop the status line reads "N tests".

![The Tests navigator of HaikuCode after a run of HaikuCode's own tests. The tree shows the unit-test target CoreTests and its suites, among them BuildPlannerTest, CatkeysTest, DebugSessionTest and DiagnosticParserTest, with each suite's tests below it, every one marked with a green dot. The status line under the tree reads 285 passed, 0 failed, 0 errors, and a Run button is at the bottom of the pane. The Editor area has two tabs, main.cpp and BuildPlannerTest.cpp, and BuildPlannerTest.cpp is selected, showing its comment and include lines. The toolbar activity text reads Tests Passed, and the Console ends with Ran 285 tests, 285 passed, 0 failed, 0 errors.](screenshots/tests-navigator.png)

HaikuCode's own tests follow this model: 500 of them now. They are the `CoreTests` unit-test target of `HaikuCode.hcproj` (one CppUnit test case class per area, a root suite in `tests/HaikuCodeTests.cpp` and a `tests/TestRunner.cpp` identical to the generated one), so with HaikuCode's project open Product > Test builds and runs them, as the figure (taken when there were 285) shows; the 285 of the first release passed this way on Haiku, under `-Werror` with gcc 13, and through `make test`, and `make test` on Haiku passed 378 on 2026-11-03, the 93 added with the chat included (the 379th was added after that, and the JSON viewer's 12, the Changes view's 19, the per-project breakpoints' 9 and the 1 for make's own errors had run there only on their branches, before the merges; the Changes view's branch passed all its 304 through `make test` on 2026-11-03, the breakpoints branch all its 294 and the branch of the read-only Help tab all its 286). The merged tree then passed `make test` on Haiku with 420 of 420 on 2026-11-03 (13:18 to 13:40 EST, from a scratch copy of the tree, built with zero warnings; the chat's curl test and the gdb integration test ran for real), which covers all of those; the 421st test, `ChatToolsTest/IssuesTextWithoutFile`, and the four of the import of a library from a sibling directory (`ProjectImportTest/MakefileSiblingLibrary` and `MakefileFunctions`, `MakefileGeneratorTest/IncludeAndLibraryDirectories` and `DryRunsImportedSiblingLibrary`) were added after that run; all 425 then passed `make test` on Haiku on 2026-11-03 (15:10 to 15:18 EST, from a scratch copy of the tree of the sibling-library import, built with zero warnings). The six changes of the author's issue list then added 33 and the scheme selector and editor 26, and all 485 passed `make test` on Haiku on 2026-11-03 (20:46 to 20:54 EST); the chat's reading of listed files outside the project directory then added two (`ChatToolsTest/AllowedPaths` and `ProposalListedPath`), which make 487, and the chat's permission to read outside the project 13 more (`ChatReadAccessTest` and two in `ChatModeTest`), which make 500; those 15 have run on the Mac only, not on Haiku. On the Mac all 500 run with `make -f Makefile.host test`, which needs Homebrew's cppunit. One of the chat's tests, `ChatTransportTest/WithCurl`, runs curl against the mock server of "Chat" and needs curl and `python3` on the PATH; without them it prints a note and passes without running.

## Markdown

A file ending in `.md` or `.markdown` opens in a Markdown tab: the editor on the left and a live preview of the rendered document on the right. The editor wraps long lines at the width of the view and has no gutter and no horizontal scroll bar. It colours headings, markers, emphasis, code spans, fenced code blocks and links, and the jump bar lists the document's headings, indented by level, those written with an underline of `=` or `-` included. The preview is drawn again shortly after you stop typing. Edits are saved like any other file.

![A Markdown tab in HaikuCode showing this guide, user-guide.md, the fifth of five editor tabs. On the left the wrapped editor, with no gutter, shows the source: the heading line # HaikuCode user guide in blue, the opening paragraph, ## Getting started, ### Install and a fenced block holding the word make, with inline code in a different colour. On the right the preview shows the same text rendered, with the large heading HaikuCode user guide, the headings Getting started and Install, a monospace code block and monospace inline code. The jump bar reads HaikuCode user guide, and the Navigator on the left shows the Project tree.](screenshots/markdown-preview.png)

A Markdown tab has three layouts, set from the View menu for the current tab. The three items are enabled when the current tab has a preview, a Markdown or a JSON tab, and act on that tab; each kind remembers its own choice (see "JSON" for the other):

| Item | Shortcut | Layout |
|---|---|---|
| Editor Only | none | The editor has the whole width, and nothing is sent to the preview |
| Editor and Preview | Shift+Cmd+P | The editor and the preview side by side |
| Preview Only | Opt+Shift+Cmd+P | Only the rendered preview |

Shift+Cmd+P switches between Editor Only and Editor and Preview; from Preview Only it brings the editor back. Find, Find Next, and opening an issue, a search result, a symbol or a breakpoint at its line also bring the editor back from Preview Only, because they need it. The layout you choose is kept in the settings and applies to the Markdown tabs you open afterwards, also after a restart; tabs that are already open keep their own layout until you change it. The Shift+Cmd+P and Opt+Shift+Cmd+P keystrokes are not yet verified on Haiku; the menu items and the messages they send were exercised, and so were the three layouts, Find bringing the editor back and the saved layout reaching a new tab after a restart. The saved layout applies to tabs opened from File > Open and the Project navigator; opening a file at a line (Find, the navigators, Go to Line) brings the editor back from Preview Only.

In Editor and Preview the preview follows the caret. When the caret moves, HaikuCode scrolls the preview to the heading the caret is under, and between two headings in proportion to the caret's line. It follows the caret, not the editor's top line. The headings it uses are the ones in the jump bar, so a heading inside a block quote or a list item, which the jump bar does not list, is not used.

A heading written as a line of text underlined with `=` (level 1) or `-` (level 2) is coloured and listed like a `#` heading. The rules are those of the preview's parser (CommonMark 0.31.2): the underline may be indented by up to three spaces, only the last line of a paragraph is the heading, and a `---` after a blank line, a list item or a block quote, or inside a fenced code block, is a thematic break, not a heading. Verified on Haiku: setext headings are coloured and listed with their levels, and a `---` after a blank line is not.

The preview understands CommonMark plus GitHub-style tables, strikethrough, task lists and autolinks. It does not support footnotes, front matter or math. It does not load images: an image is shown as `[Image: alt text]`, so write useful alt text. Links are underlined; a link opens only if it starts with `http`, `https` or `mailto` (clicking links in the preview is not yet verified on Haiku). The preview is read-only styled text, so code blocks have no background. A document over 2 MB is not rendered and the preview says "Preview disabled for large files" (not yet verified on Haiku). The dark theme is not yet verified on Haiku either.

The preview pads each table column to its widest cell, so a table with very long cells shows its rules and the text of its first column wrapped over many lines before the rest of its content; nothing is lost. Keep table cells short, or read that table in the editor. Because the editor's colouring is a simple line-based rule and the preview follows a full Markdown parser, the two can occasionally disagree about what is a heading or a list.

## Chat

The Chat navigator is a conversation with Claude, Anthropic's model, about the project you have open. You ask, Claude answers, and while it answers it can look at your project through a small set of tools that HaikuCode runs for it: it can list and read your files, search them, read the build issues and the Console, and build the project and run its tests. It reads a file outside the project directory only when you allow it, or freely in Auto mode (see "Reading files outside the project"). When Claude wants to change a file it proposes the change; you see it as a diff and choose Apply or Reject, and nothing is written to a file before you apply it (unless you chose Auto mode; see "Modes: Plan, Ask, Allow and Auto"). The chat talks to the Anthropic Messages API over the internet through `curl`, so it needs a network connection, curl and an API key of your own, and what it uses is billed to your Anthropic account.

Status of this feature, plainly: it was added on 2026-11-03 and run the same day on a Haiku machine, in two runs against the mock server described at the end of this section and then in one conversation with the real Anthropic service (five messages, eleven requests, every one answered; it cost about $0.12). Seen there with the real service: Claude reading a file and answering correctly about it, proposing a change that was shown as a diff and applied to the open tab, then building the project and quoting the new comment in its reply, searching the project, reading the build issues, and Stop and New Conversation. The mock runs added Reject, the messages for a missing and a refused key, and storing and removing a key in Chat Settings. The first mock run found five defects, among them the key store's dialog on every request and Edit > Undo selecting the whole file, and they are fixed. The real run found two cosmetic ones, fixed afterwards and not yet seen on Haiku: a "Claude" heading for every step of a turn that calls tools (now one per turn), and the transcript staying at its old end when the proposal panel appeared. On the merged tree (2026-11-03, 13:18 to 13:40 EST) the chat was run once more against the mock server, scripted: a question about `src/main.cpp` got a tool call, the tool's error (the HaikuCode project has no such file, as expected) and a text reply, with nothing but two "Chat:" lines in the Console and no curl process or temporary directory left; Haiku's key store showed its access dialog again on that first send and blocked the window, although "Allow always" had been chosen for HaikuCode earlier that day (see "Set up the key and the model" below). Not exercised: Enter and Shift+Enter in the message field and real mouse clicks (the mock runs were scripted), the tools list_files, build_output and run_tests, Stop during a build or while a proposal waits, Apply to a file that is not open or to a new file, changing the model, a password prompt of the key store. Not exercised in the merged tree's run: Apply and Reject (its mock replies propose no change), a successful `read_file` and a run without the key store dialog. Not tried with the real service: those three tools, Reject, a refusal or the server-side fallback, an error status (401, 429, 529), a long conversation, the other three models and Chat Settings. The real run went through a recording proxy on the machine, which made the connection to api.anthropic.com, so the IDE's own connection to it was not exercised. Expect to find bugs, and read every "not yet verified" below as "not seen on Haiku".

### Set up the key and the model

Choose View > Chat Settings. The window has:

- Model: a pop-up with Claude Opus 5.5 (the default), Claude Sonnet 5.5, Claude Haiku 5.5 and Claude Fable 5.1. The choice is saved, and it applies from the next conversation: a conversation keeps the model it started with, and New Conversation starts one with the model chosen now.
- API key: a field that starts empty and hides what you type. Under it a line says where the key in use comes from: "A key is stored in the key store.", "ANTHROPIC_API_KEY from the environment is used." or "No key is configured." OK stores a key you typed in Haiku's key store (as a password with the identifiers `api.anthropic.com` and `HaikuCode`), replacing the stored one; OK with an empty field leaves the stored key as it is. Remove Key deletes the stored key at once (Cancel does not bring it back) and is enabled only when one is stored. After you click it, the button stays disabled until the key store has answered (it may show its own dialog, see below), and the line under the field then shows what the key store reports: if the key store refused, the line still says that a key is stored and Remove Key is enabled again. After OK stored a key the line is updated the same way. Storing and removing a key were seen working on Haiku in the first run, before the line was changed to follow the key store's answer; that change, and with it the refused removal, was not exercised. Cancel closes the window without changing the model or storing a typed key.

You get an API key from your Anthropic account; HaikuCode cannot make one. Instead of storing a key you can start HaikuCode from a shell where `ANTHROPIC_API_KEY` is set, which is used while no key is stored: a stored key wins over the environment variable, so a wrong stored key hides a right variable. On the Haiku test machine the login shell did not read `/boot/home/.profile`, where the key had been put, so the file was sourced explicitly before HaikuCode was started from that shell.

The key is never shown, written to the Console or put on a command line. HaikuCode hands it to curl in a private configuration file in the system temp directory (readable by you only) that is deleted when the request ends, and the Console says only where the key in use comes from ("Chat: the API key comes from the key store."). If HaikuCode is killed during a request, its directory in the temp directory (named `chat-` and six characters) stays behind with the key in it; delete it. Haiku's key store may ask you to allow HaikuCode to read, add or remove the key: on Haiku it showed an "Application keyring access" window for "Get keys", "Add keys" and "Remove keys", and HaikuCode's window waits until you answer. HaikuCode reads the key store once per run, when the first message needs the key; later messages use the key it kept in memory, and storing or removing a key in Chat Settings makes the next message read the key store again. If no key is found (none stored and no environment variable) nothing is kept, so each message asks again until you store one. Before the fix of 2026-11-03 the key store was asked on every request, which meant a dialog for every step of a turn while HaikuCode had no permanent grant. The dialog can come once per run even when the key is in `ANTHROPIC_API_KEY`, because a stored key is looked up before the environment variable, so the key store is asked first. In the real run on the Haiku test machine it came once, at the first request, and a person at the desktop answered it; it did not come again in the eleven requests, which is what a read once per run predicts. The mock runs could not tell that from a permanent grant that the application had been given on that machine by then. A later run on the merged tree showed that a grant does not always end the dialogs: with "Allow always" chosen for HaikuCode's signature earlier the same day, the "Application keyring access" dialog appeared again on the first message and blocked the window until it was dismissed at the desktop. That time the binary ran from a different directory; whether the key store ties the grant to the executable's location was not established. Expect the dialog to come again, and answer it.

Install curl if it is missing: `pkgman install curl`. Without it a message fails with "curl could not be run. Install it with "pkgman install curl"."

Two things to know before you send anything. First, everything Claude sees is sent to the Anthropic API: your messages, the project's name and directory, and the text of every file, search result, issue list and piece of Console output that a tool returns. Do not use the chat on a project whose files must not leave your machine. Second, every message sends the whole conversation again, with the tool results in it, and asks for a high reasoning effort and up to 64,000 output tokens; HaikuCode shows no token counts and no cost, so watch the usage in your Anthropic account. A conversation that grows past the model's limit presumably fails with the service's own error message, which is shown as it comes; that has not been tried.

### Ask a question

Open a project (the chat needs one), then choose View > Navigators > Chat, press Cmd+9 or click the speech-bubble tab. The pane has the transcript on top, then the message field with the buttons Send, Stop and New Conversation at its right, and a status line at the bottom. Type a question. Enter sends it and Shift+Enter inserts a newline; Send is enabled when the field holds text and nothing is running.

The reply streams into the transcript. Your messages are headed "You" and Claude's answer "Claude", with one "Claude" heading for the whole turn: when Claude calls several tools before it answers, the italic lines for the calls and its texts follow each other under that one heading, until your next message starts a new section (until the fix of 2026-11-03, each step of such a turn had a heading of its own; the fix has not been seen on Haiku). The text is drawn by the same Markdown preview as a Markdown tab, with the same limits: tables are padded, images are not loaded and only `http`, `https` and `mailto` links open. The transcript follows the end of the text while a reply streams, unless you have scrolled up; scroll back down to follow again. It is drawn again at most every 150 ms while text arrives. The status line says what is happening: "Waiting for Claude…", "Claude is replying…", "Calling read_file…", "Building…", "Running tests…", "Waiting for your decision on the proposed change", and "Ready" at the end. Claude's thinking is not shown; the service sent no thinking text in the real run, only the signatures of its thinking blocks, which HaikuCode sends back unchanged.

Between the paragraphs an italic line says what each tool call did, for example "Listed the project's files", "Read src/main.cpp", "Searched for “foo”: 3 matches", "Read the build issues", "Read the Console", "The build succeeded (0 errors, 2 warnings)", "Ran the tests: 12 passed, 0 failed, 0 errors" or "Change to src/main.cpp: applied". A call with an input that does not fit the tool says "<tool> was called with an invalid input". A reply that reached the token limit says "The reply was cut off at the token limit." and runs no tool; one that Claude declined says "Claude declined this request" with the service's category in parentheses (just "Claude declined this request." when the service gave no category, which was seen on Haiku with the mock server), and runs no tool. A failed request says "The request failed:" with the reason, and the Console repeats it as "Chat: <reason>"; the conversation stays as it was, and your next message asks again.

### What Claude can see and do

Claude has these eight tools and nothing else: no shell and no network. It changes nothing outside the project directory except the files the project lists there, by their exact listed paths, and it reads a file outside the project directory only after you allow it (in Auto mode without asking; see "Reading files outside the project").

| Tool | What it does | Limits |
|---|---|---|
| list_files | Lists the files of the project's groups, each with the targets it belongs to | Only files that are in the Project navigator, not every file in the directory |
| read_file | Returns a file's text, or a range of lines. Unsaved edits in an open tab are included | Any path inside the project directory, in a group or not, or a file the project lists outside its directory, such as a library source compiled in from a sibling directory (`../../libs/issueskit/src/IssueModel.cpp`), by any spelling; or a file outside that you allow when asked, named by an absolute path or a path with `..` components (since 2026-11-04; not run on Haiku). Symbolic links are followed before the check, so a link inside the project that points outside it asks too. Not files over 16 MB, not files that are not UTF-8 text; a result over 200 KB is cut, with a note, and Claude reads the rest by line range |
| search_project | Plain-text search over the project, like the Find navigator, unsaved edits included | Files of the project's groups, listed files outside the project directory included (their unsaved edits too, since 2026-11-03; not run on Haiku); at most 200 matches are listed |
| build_issues | The errors, warnings and notes of the last build, as the Issues navigator lists them: compiler diagnostics, the linker's errors (undefined references, a library or file it cannot find) and make's own errors (a make or linker error without a file reads "error: message") | None |
| build_output | The end of the Console, for a command that failed without a diagnostic | The last 64 KB |
| build | Builds the active scheme's target, or cleans it | See "Build and tests from the chat" |
| run_tests | Builds and runs every unit-test target | See "Build and tests from the chat" |
| propose_change | Proposes a change to a file, or a new file | See "Proposed changes: Apply and Reject"; the path is checked as for read_file: inside the project directory, or exactly a path `list_files` prints |

Claude does not see your project in advance; it asks for what it wants, and each call and its result are part of the conversation. Files that are not text, or are too large, come back as an error that Claude reads and can work around.

### Proposed changes: Apply and Reject

When Claude calls propose_change, a panel appears between the transcript and the message field. Its title reads "Proposed change to <path> (+added -removed)", under it are Claude's one-sentence description and the change as a unified diff in the fixed font (the lines with `-` are removed and those with `+` added, with three lines of context), and below are Reject and Apply. The diff area is sized for about ten lines but shows nine on Haiku (the fixed font's line height is computed one pixel short; seen again in the real run), and a longer diff scrolls. While it is there the status line says "Waiting for your decision on the proposed change" and Send is disabled. When the panel appears or goes away while the transcript is at its end, the transcript follows its new end once the window has laid itself out again, so your last message and the note about the call stay in view; if you had scrolled up, it is not moved. This is the fix for the real run, where the transcript stayed at its old end when the panel appeared and those lines were above the visible part; it has not been seen on Haiku. If one reply proposes several changes they come one after another, in the order Claude called them, and the tools called after a proposal run once you have decided.

- Reject tells Claude "The user rejected this change." and nothing changes.
- Apply makes the change:
  - If the file is open in an editor tab, only the part of the text that differs is replaced: HaikuCode takes what the old and the new text share at the start and at the end and replaces what lies between. The tab comes to the front with the caret at the start of the changed part, and it is modified and unsaved: save it with Cmd+S, or take it back with Edit > Undo (Cmd+Z), which undoes the whole change in one step and selects the changed part again (for text that was only inserted, an empty selection at that place). Undo goes to the view that has the keyboard focus, which is still the message field after a click on Apply, so click into the editor text first. Seen on Haiku with the mock server: Apply changed the open tab and Edit > Undo restored the original text byte for byte; the first version left the whole file selected after Undo, and after the fix the selection was the empty changed range of an insertion. In those runs the Undo was sent to the editor directly, so the click into the editor was not tried. In the real run Apply put the proposed comment into the open tab with the caret at the changed line.
  - If the file exists but is not open, it is rewritten at once, atomically, as Save does (permissions and BFS attributes are kept). There is no Undo for it; the Source Control navigator shows the change and git or your own copy is the way back. Not exercised on Haiku.
  - If the file is new, it is created (with any missing directories), added to the project's root group and, if it is a source, header or `.rdef` file, to the default target, the project file is saved, the file is selected in the Project navigator and it opens in a tab. Not exercised on Haiku.
- Apply refuses when the file is no longer as it was when the change was proposed, because you edited that tab in the meantime, another program changed the file, or a new file has appeared. Nothing is written; the Console says "Could not apply the change to <path>:" with the reason ("The file changed after the change was proposed; it was not applied.") and Claude is told, so that it can propose again. It refuses in the same way when the write fails.

Claude is told what happened to every proposal (applied, rejected, invalid or failed) and has been instructed never to claim a change that was not applied.

### Build and tests from the chat

Claude can build the project and run its tests to check a change. These go through the normal Product actions, so the output is in the Console and the activity text in the toolbar changes as usual, but HaikuCode does not switch to the Issues or Tests navigator: you stay in the conversation, and Claude reads the issues and the Console through its tools.

- A build saves every modified tab first, as Product > Build does, so an unsaved change you applied (and any other unsaved edit) is written to disk by it. A clean does not save anything.
- Both are refused, with the reason, when no project or scheme is open, when a debug session or another action is running, or (for tests) when the project has no unit-test target. Only one action runs at a time; the chat waits for it to end and then goes on.
- The build uses the active scheme's Build configuration. The tests are all unit-test targets, as Product > Test runs them, in the active scheme's Test configuration.

### Modes: Plan, Ask, Allow and Auto

The Mode pop-up in the bottom row of the Chat navigator sets how much Claude may do without asking you. The choice is remembered (in the settings, for every project) and applies from the next thing Claude does.

- Plan: Claude may only read: it can list and read files, search the project and read the build issues and the Console. If it calls build, run_tests or propose_change, the call is not run, Claude is told that Plan mode does not allow it, and the transcript says "<tool> was refused: the chat is in Plan mode". Use it to get a plan or an explanation and be sure nothing is built or changed. A read outside the project asks you first.
- Ask: a panel asks before each build, clean or test run ("Claude wants to build the project", "… clean the project" or "… run the tests") with the buttons Deny and Run, and the status line says "Waiting for your approval". Deny tells Claude "The user denied this build." (or "… this clean.", "… this test run."). Changes are shown as a diff for Apply or Reject, as always. A read outside the project asks you first.
- Allow, the default and how the chat worked before the modes: builds and test runs start without asking, and every change waits for your Apply or Reject. A read outside the project asks you first.
- Auto: builds and test runs start without asking, and every change Claude proposes is applied at once, as if you had pressed Apply, with no diff to review. The transcript says "Change to <path> (+a −r): applied automatically". In a file that is open in a tab the change is unsaved and Edit > Undo takes it back in one step; a file that is not open is written to disk at once and has no Undo, so use Auto only for a project under version control or with a copy. Claude also reads any file your account can read, anywhere on the computer, without asking, and what it reads is sent to the Anthropic service; each such read is logged in the Console as "Chat: Claude read <path> (outside the project)".

Choosing Auto in the pop-up first shows an alert, "Use Auto Mode?", which says what Auto lets Claude do and that any code generated by the LLM cannot be committed to the Haiku core project under current rules, with the buttons Use Auto and Cancel. Cancel is the default button and Escape chooses it too; the pop-up keeps showing the mode in force until you answer. The alert comes every time you choose Auto; there is no checkbox to stop it. If Auto was kept in the settings from an earlier run, there is no alert when HaikuCode starts, but the first Send of the window shows it: Use Auto sends your message, Cancel switches to Allow and leaves your text in the message field.

Changing the mode while a call waits for you decides that call under the new mode: a build waiting in Ask runs at once if you switch to Allow or Auto, a change waiting for Apply is applied if you switch to Auto, and either is refused if you switch to Plan. A build or test run that already runs goes on. Stop during an approval answers the call as not run.

### Reading files outside the project

When Claude asks for a file outside the project directory (by an absolute path such as `/boot/home/notes.txt` or a path with `..` components) that the project does not list, Plan, Ask and Allow mode show a panel above the message field: "Claude wants to read a file outside the project (read_file)", the full path of the file that would be read (with symbolic links resolved, so it may differ from what Claude wrote), and three buttons. The status line says "Waiting for your permission", and nothing is sent to Claude until you choose.

- Deny: Claude is told that you denied reading the file and not to ask for it again unless you say so. The transcript says "You denied reading <path>".
- Allow Once: the file is read this one time; the next request for it asks again.
- Allow for This Chat: the file is read now and, without asking, every later time in this conversation. It is that exact file, not its folder: another file of the same folder asks again.

You are asked whether the file exists or not, so that Claude cannot find out which files exist by asking. A read that you allowed shows in the transcript as "Read <path> (outside the project)". Several such reads in one reply are asked about one after the other. Stop while the panel is up ends the turn without reading; switching to Auto reads the file at once; switching to another mode leaves the panel up. A symbolic link inside the project that points outside it asks too; before this change it was read without asking.

Status, plainly: written and unit tested on the Mac on 2026-11-04; nothing of it has been compiled, linked or run on Haiku, so the panel, the alert and the reads themselves have not been seen working.

How Claude learns the mode: the chat does not change its tools or instructions when the mode changes (the service checks that a conversation's earlier thinking still fits them, so changing them midway would make requests fail or lose the service's cache). Instead HaikuCode adds a short note to your next message saying which mode now holds; the transcript does not show it. A mode you change in the middle of a turn therefore reaches Claude only through the refusals in Plan, until you send the next message. The note also says how reading outside the project works in that mode, and that this replaces what the read_file tool's own description says about refusing such paths; a denied read tells Claude so in its result.

Status, plainly: written and unit tested on 2026-11-03 (the policy table, the notes and the way the note is added to a message). On Haiku, the branch passed its tests (432 of 432) and the merged tree showed the Mode pop-up with the four modes, Allow marked by default, and choosing Ask moved the mark and the label and was kept in the settings after quitting. No message was sent in either run, because the key store's dialog blocks a scratch build's first send, so no mode has been seen working on Haiku: the approval panel, Deny, Plan's refusal and Auto's apply are untried there.

### Stop and New Conversation

Stop is enabled whenever Claude's turn is in progress, and it ends the turn in every state: it stops the request (and the reply that was streaming), stops a build or test run the chat started the way Product > Stop does, or, when a proposal is waiting, drops it without applying it. The transcript then says "Stopped." in italics for a stopped request (and the Console "Chat: Stopped."), "The build was stopped" or "The test run was stopped" for those, and "Change to <path>: stopped" for a proposal; the status line reads Stopped. A stop is a plain note, not a failure. The reply that was streaming disappears from the transcript and is not kept in the conversation, because a partial reply cannot be sent back to the service. Stop during a streaming reply was seen on Haiku, with the mock server and again with the real service, where it was used five seconds into a long reply (no curl process and no request directory were left); Stop during a build or test run and while a proposal waits was not exercised. There is no overall time limit on a request, only 30 seconds to connect, so Stop is how you end a reply that stalls. Your next message continues the conversation.

New Conversation (enabled once there are messages) stops whatever is running and forgets the conversation: the transcript, any waiting proposal and everything Claude knew. The next message starts a new conversation with the model chosen in Chat Settings.

### What is not saved

A conversation belongs to the open project in the window. It is kept while the project is open (also when you save it or change its files), and it is lost when you start New Conversation, close the project, open another project or quit. HaikuCode does not save or export conversations. The files you allowed with Allow for This Chat are forgotten at the same times, and are never stored in the settings. The model is saved in the settings and the key in the key store; the text in the message field is not saved.

### Try it without a key

The repository has a mock of the Anthropic endpoint, `tools/mock-claude-server.py`, which answers with canned replies so that you can see the chat work without a key and without spending anything. It needs Python 3.7 or later (standard library only). It ignores what you ask: the n-th request gets the n-th fixture and the last one repeats.

1. In a shell, in the source tree, start the mock with a reply that reads a file followed by a plain text reply:

```
python3 tools/mock-claude-server.py --port 8089 --fixture tests/fixtures/chat/tool-use-reply.sse --fixture tests/fixtures/chat/text-reply.sse
```

It prints "listening on 8089" and logs each request to the shell.

2. Quit HaikuCode if it is running (it is a single instance, so a new start would hand the work to the running window, which has the old environment). Start it from a shell with the two variables set; the key can be any text:

```
ANTHROPIC_BASE_URL=http://127.0.0.1:8089 ANTHROPIC_API_KEY=mock /boot/system/apps/HaikuCode
```

(Use the path of your own build, such as `objects.x86_64-cc13-debug/HaikuCode`, if HaikuCode is not installed from the package.)

Open a project, for example `examples/HelloHaiku/HelloHaiku.hcproj`, and send any message. The Console says "Chat: the API key comes from the environment variable ANTHROPIC_API_KEY." and "Chat: requests go to http://127.0.0.1:8089 (ANTHROPIC_BASE_URL)." (the Console showed these two lines on Haiku, with another port); the transcript shows "I'll read the file.", the line "Read src/main.cpp" and then "Hello! I can read, search and edit the files of this project."

A key stored in the key store is used before `ANTHROPIC_API_KEY`, and it would be sent to the mock; choose Remove Key in Chat Settings first if you do not want that (the mock listens on the loopback address only). The key goes to whatever `ANTHROPIC_BASE_URL` names, so set that variable only for a server you trust.

Other fixtures are in `tests/fixtures/chat/`: `error-event.sse` makes a message fail with "overloaded_error: Overloaded", `refusal.sse` shows a declined request, `two-tool-uses.sse` a search followed by a file read, `max-tokens-tool-use.sse` a reply cut off at the token limit, and `thinking-reply.sse` a reply with a thinking block. `--status 401 --fixture tests/fixtures/chat/auth-error.json` makes the mock answer with an HTTP error body. None of the fixtures proposes a change, so you cannot see the Apply panel with them as they are; copy `tool-use-reply.sse` and replace the tool call to make one. The fixtures show the stream format the code expects. The real service's streams, recorded in one run, had the same event order and the code handled them, but they carry fields the fixtures do not have (and thinking blocks without any thinking text), so the fixtures are not a copy of what the service sends.

## JSON

A file ending in `.json` opens in a JSON tab: the editor on the left, with line numbers and unwrapped lines as in a C++ file, and on the right a tree of the document's values. The JSON viewer is new. It was built and tried on Haiku on 2026-11-03, but not everything was exercised (the end of this section says what), so expect rough edges and tell us about them (see "Report a problem").

![A JSON tab in HaikuCode showing sample.json, in the light palette. On the left the Project navigator lists the project IHaveIssues. In the Editor area the tab sample.json is selected; the editor, with line numbers, shows the sample unwrapped, with the keys in teal, the strings in red, the numbers in blue, true, false and null in purple, and the braces and punctuation in grey. On the right the preview lists the document's values as rows, among them the whole document as a row with its member count, name, city, price, negativeZero, emptyObject {0 members}, emptyArray [0 items], mixed [5 items] with its five elements, outer {2 members}, and middle {3 members} and the three entries of people, collapsed with their latches. The jump bar reads No Symbols.](screenshots/json-preview.png)

The editor colours keys (a string followed by a colon on the same line) in teal green, other strings in the string colour, numbers, `true`, `false` and `null`, and the punctuation `{ } [ ] : ,` in grey. JSON has no comments, so a `//` or `/* */` is not coloured. In the dark palette keys are mint, strings salmon, numbers pale yellow, and `true`, `false` and `null` pink, with the punctuation grey; the preview list itself keeps the system's list colours (black text on white) there. A key whose colon is on the next line is coloured as an ordinary string. The jump bar's symbol pop-up is empty for JSON.

The preview has one row per value. A member of an object reads `key: value` for a number, string, `true`, `false` or `null`, `key {3 members}` for an object and `key [2 items]` for an array. An element of an array reads `[0]: value`, `[0] {3 members}` or `[0] [2 items]`. The first row is the whole document: `{N members}`, `[N items]` or the bare value. Strings are shown in quotes, written as JSON writes them, and numbers as you wrote them (`1.50e2` stays `1.50e2`). Click the latch beside an object or an array to expand or collapse it. The document and its direct children start expanded and deeper levels collapsed. When you edit, a container that is still in the document keeps its state.

The preview follows what you type. About a tenth of a second after you start typing, HaikuCode reads the text again and rebuilds the tree. If the text is not valid JSON, the preview shows only the message, such as `line 3, column 5 (offset 21): ...` with the reason, instead of a half tree, and the editor shows the same message at that line the way a build error is shown. Both go away when the text is valid again.

Click a row, or walk the tree with the arrow keys, and the editor's caret moves to the first character of that value (the opening quote of a string) and the editor scrolls to it. Focus stays in the list, so the arrow keys keep walking the tree with the caret following. In Preview Only the editor is hidden and nothing moves.

A JSON tab has the same three layouts as a Markdown tab, from the View menu: Editor Only, Editor and Preview (Shift+Cmd+P switches between these two) and Preview Only (Opt+Shift+Cmd+P). Find, Find Next and opening a file at a line bring the editor back from Preview Only. The layout is remembered separately from the Markdown one (the field is `json_layout` in the settings), applies to the JSON tabs you open afterwards, also after a restart, and defaults to Editor and Preview; a tab that is already open keeps its layout. The saved layout applies to tabs opened from File > Open and the Project navigator; opening a file at a line (Find, the Find, Issues, Symbols, Source Control and Tests navigators, Go to Line) brings the editor back from Preview Only, as for Markdown, because those need the editor. Editor Only is not affected by that. On Haiku on 2026-11-03 a first check seemed to show that a new tab did not open in Preview Only; it had been opened at a line, which does this by design. A second run opened files the plain way and found the saved Preview Only layout applied to a reopened tab, to the first tab after a restart, to a later tab opened behind another and to a Markdown tab. Nothing was changed in the code for it.

What it does not do: the preview is read-only, so you edit in the editor. It does not limit the size of the document, so a very large JSON file is read and listed in full and HaikuCode may stop answering for a moment while it does; a very long string is one long row, cut off at the width of the pane; and because the tree is rebuilt after each edit, the list may scroll to another place. As for every language, the editor's colours are applied when the text is highlighted, so after you change the system colours the tabs that are already open keep the old ones until you close and reopen them. Once, after a parse error and its repair, two containers came back with each other's expanded state; it was seen once and not reproduced in six later error cycles. Tried on Haiku: the colours in both palettes, the rows, the update after typing, a parse error and its repair, the caret following a row, and the three layouts; and again on the merged tree (2026-11-03, 13:18 to 13:40 EST, scripted): a 39-line sample opened in Editor and Preview with the editor coloured and the value tree in the preview, the View menu's three layouts switched the tab, a stray character at line 4 made the preview show only "line 4, column 2 (offset 47): expected a string key" with a red badge on line 4 and the tab's unsaved bullet, the tree came back with the same expanded states after the repair, and Save All left the file unchanged (after the scripted delete the editor was left with a selection from 0 to 47, which was not investigated and may come from the scripted route). Not tried: clicking the latches to expand and collapse by hand (so keeping the state across an edit, which was only seen with the default states, is unchecked), keeping the focus in the list while the arrow keys walk it, large files, the German texts, and switching from the light to the dark palette while a JSON tab is open.

## Settings, files and troubleshooting

### Settings

HaikuCode keeps its settings in `~/config/settings/HaikuCode/settings` (`B_USER_SETTINGS_DIRECTORY/HaikuCode/settings`). It is a flattened `BMessage`, not a file to edit by hand. It is written when you quit, and the breakpoints are also written each time they change. It holds:

- the window frame, restored exactly after a quit and restart;
- whether the Navigator, the Inspector and the Debug area are shown (restoring these panes across a restart is not recorded as verified on Haiku);
- the Markdown layout (Editor Only, Editor and Preview or Preview Only; the field is `markdown_layout`, and a settings file from before the layouts, which has only an on/off value for the preview, is still read);
- the JSON layout, with the same three values and its own field, `json_layout`;
- the path of the last project you opened and the name of the last scheme you selected (a default scheme's name too), which are used to reopen the project at the next start;
- your breakpoints, as file paths and line numbers, each with the project file it belongs to;
- the projects and files of File > Open Recent (the field is `recent_paths`, most recent first, up to ten) and the chat's mode (the field is `chat_mode`: `plan`, `ask`, `allow` or `auto`; the default is Allow), both written when you quit.
- the model of new chat conversations (the field is `chat_model`, an id such as `claude-opus-5-5`; the default is Claude Opus 5.5). The chat's API key is not in this file: it is in Haiku's key store (see "Chat").

Nothing else is remembered: open tabs, the selected navigator, the Console text, the Find fields and the chat conversation are not saved. Delete the settings file while HaikuCode is not running to go back to the defaults (a window of 1000 x 650 pixels with every pane shown).

### Known limitations you may meet

- The editor is a plain text view with a gutter beside it: no code folding and no completion. A change to a file on disk is noticed by its modification time (whole seconds) and size, when the window is activated, when you select the tab and before a save.
- Syntax highlighting is approximate: a block comment that starts inside a preprocessor line ends that line, a `//` comment continued with a backslash is not continued, and text being composed with an input method stays plain until you confirm it.
- The Find bar is about 600 px wide and can squeeze the side panes in a window of 1000 px.
- Project-wide Find runs on the window's own thread and is meant for small projects.
- The Console is not cleared when you switch projects.
- Generated Makefiles do not support paths with spaces.
- The Changes view compares lines, not bytes, so a difference only in the final newline is not shown, and it compares only with HEAD: no word-level marks, no staging or discarding from the view. git's stderr is merged with its output, so a warning that git prints while reading the committed text would show up as a committed line. A rewrite of more than 1000 lines shows as one block of removals and additions. The view cannot be scrolled with the keyboard. A Markdown tab or a JSON tab in the Changes view and the 1000-line cap have not been tried on Haiku (see "Changes").
- The Source Control navigator is not a git client (see above). If git prints a warning while HaikuCode reads the status, the navigator shows "git failed" and the lines are in the Console.
- The tooltips of the icon buttons and tabs, and real mouse clicks on the toolbar buttons, tab close boxes and navigator tabs, are not yet verified on Haiku.
- Open Recent is written when you quit, so two running copies of HaikuCode share the list and the last to quit wins; files opened from the navigators, search results or Help are not recorded. The Build button, the Open Recent submenu, the latches of the Variables list and the Mode pop-up have not been used with a real mouse on Haiku, and the chat modes have not been seen working there. In Auto mode a change to a file that is not open has no Undo.
- Breakpoints saved by 1.0.1-alpha belong to no project and show only while no project is open, and a project's breakpoints are not tied to a target (see "Breakpoints").
- The preview shows a table with very long cells wrapped over many lines, and its scroll sync follows the caret, not the editor's top line (see "Markdown"). Headings inside block quotes and list items are not coloured or listed.
- In the Tests navigator a crashed runner makes Haiku show an alert that blocks the run, and a unit-test target that fails to build has not been tried (see "Tests").
- Schemes: one target for each scheme, so a project that runs two programs needs two schemes; Run and Debug share their arguments, environment and working directory; an environment value or an argument cannot start or end with a blank or hold a line break; the editor shows one scheme at a time and has no way to duplicate one (New Scheme... starts from the default scheme of the active scheme's target); a physical mouse click on the selector's items and the alerts were not tried on Haiku (see "Schemes and configurations"). A project that uses the new scheme keys is written as `format 2`, which 1.0.1 alpha refuses to open.
- The JSON viewer was tried on Haiku in two runs, but not the latches by hand, the keys, the arrow keys walking the list, large files, the German texts, a live switch to the dark palette or opening a file from the command line; the preview has no limit on the size of the document, a very long string is one clipped row, the list may scroll after an edit, the tabs already open keep the old syntax colours after a live colour change, and two containers swapped their expanded states once after a parse error and its repair, which was not reproduced (see "JSON").
- File > Import leaves out what a project file cannot represent, and a Jamfile whose sources are missing does not build. For a Jamfile, SEARCH on `<files>`, SEARCH_SOURCE set inside `for` or `if`, Jamrules and jam's Main rule are not handled, and two sources of the same name in one target lose one. For a Makefile, conditionals are not evaluated and make functions other than `$(wildcard)`, `$(filter)`, `$(filter-out)`, `$(strip)`, `$(addprefix)` and `$(addsuffix)` expand to nothing, so a source list built with them is incomplete (read the warnings in the Console); a library given as `-L<dir> -l<name>` is linked by the linker's search, which prefers a `.so` to a `.a`; sources and resources given by an absolute path are dropped (see "Import a Makefile or Jamfile").
- A build command that fails without a compiler, linker or make error that HaikuCode recognises reads "Build Failed (0 errors)"; its output is in the Console (see "The Issues navigator and inline annotations"). The linker's `ld: cannot find -l<name>` line is recognised since 2026-11-03: it counts as one error and is listed with no file, while `collect2: error: ld returned 1 exit status` is not counted, on purpose (unit test only, on the Mac; not seen on Haiku, where the line was still only in the Console text when the sibling-library fixture was built on 2026-11-03, before this change).
- Only English and German are translated. About 40 error messages from the portable core and the warnings of File > Import are English only whatever the language. The chat's system prompt, tool descriptions and tool results are English on purpose, because Claude reads them.
- The chat was run on Haiku against the mock server in two runs and, once, in a conversation of five messages with the real service and once more on the merged tree, scripted (see "Chat" for what was and was not exercised and tried; the two fixes that run led to have not been seen on Haiku). The nine navigator tabs were seen to fit, but the window size of that run was not noted; the proposal panel's diff area shows nine lines, not the ten it is sized for.
- Chat: it needs curl, a network connection and your own API key, and shows no token counts or cost. A conversation is kept only while the project is open and is not saved or exported. The model cannot be changed within a conversation. One proposed change is shown at a time. Claude has eight tools and nothing else; `list_files` and `search_project` see only files in the project's groups; `read_file` and `propose_change` stay inside the project directory except for the files the project itself lists outside it, such as a library source compiled in from a sibling directory (`../../libs/issueskit/src/IssueModel.cpp`), which they read and change by exactly that listed path and by no other spelling, while every other path with a `..` component and every absolute path is refused (added on 2026-11-03, host tests only, not run on Haiku); files over 16 MB and files that are not UTF-8 are not read; a file result over 200 KB is cut, a search lists 200 matches at most and `build_output` the last 64 KB of the Console. A chat build saves every modified tab, as Product > Build does. A change written to a file that was not open has no Undo. A reply that is stopped while it streams is dropped from the conversation. The key store is read once per run, also when the key comes from `ANTHROPIC_API_KEY`, and HaikuCode's window waits while a dialog of the key store is up; on the merged tree's run the dialog came again on the first message although "Allow always" had been chosen earlier the same day. Everything a tool returns is sent to the Anthropic API. There is no overall time limit on a request, only 30 seconds to connect (Stop ends a stalled one). If HaikuCode is killed while a request runs, the private directory with the request stays in the system temp directory.

### Troubleshooting

| You see | What to do |
|---|---|
| "No project is open." or "No scheme is selected." | Open a project, and choose a scheme in the toolbar. Every target has a scheme in the selector, even when the project file has no `scheme` block; only a project with no configuration has none, so add a configuration. |
| "<Target> is a library: there is nothing to run." | Run and Debug build a shared or static library and then stop. Select the scheme of an application or command-line tool to run something. |
| "cannot change to directory ..." when you press Run | The scheme's working directory does not exist (relative to the project directory unless it begins with `/`). Create it or change the field in the Edit Scheme window. |
| An alert "The environment cannot be read" or "The scheme cannot be saved" in the Edit Scheme window | Read the reason: a line that is not `NAME=value`, a name that another scheme has, or a configuration that does not exist. The window stays open with your text. |
| 1.0.1 alpha says "unsupported format version 2" | The project uses the scheme keys of format 2 (a Run, Debug or Test configuration, an environment or a working directory). Open it with a newer HaikuCode. |
| "Build failed: target ..." before anything runs | The project is not valid for building: see "The generated Makefile" for what is refused. |
| Build errors in the Issues navigator | Select an issue to open the line. The full output is in the Console. |
| "gdb not found. Install it with: pkgman install gdb" | Install gdb. |
| The Symbols navigator says "ctags is not installed; built-in outline" | Optional: `pkgman install ctags`. |
| "git is not installed" or "Not a git repository" | Install git, or use a project that is in a repository. |
| A unit-test target fails to link with `-lcppunit` | Install cppunit: `pkgman install cppunit_devel`. |
| A target in the Tests navigator reads "(not built yet)" | Run Product > Test, or build the target. |
| A test run stops and Haiku shows an alert about the test runner | A test crashed. Dismiss the alert; HaikuCode marks the test as ERROR (see "Tests"). |
| "<Name>.hcproj already exists" after File > Import | Nothing was written; open the existing project, or move it away and import again. |
| "No rule to make target ..." in the Issues navigator | A source file of the target is missing: restore it, or remove it from the project. After File > Import, the build file's sources may not be in that directory (see "Import a Makefile or Jamfile"). |
| A link error about undefined references, or `cannot find -l<name>`, after File > Import | Sources or libraries that the build file compiled in were left out of the project. Read the import warnings in the Console: a `$(wildcard <pattern>) matched no file` (the library is not where the Makefile says), a function that is not evaluated, or a conditional that was skipped (see "Import a Makefile or Jamfile"). A `cannot find -l<name>` from the linker is listed in the Issues navigator as "error: cannot find -l<name>: No such file or directory" (no file to jump to) and the build reads "Build failed (1 error, 0 warnings)." (unit test only, on the Mac; not seen on Haiku, where the build read "Build failed (0 errors, 0 warnings)." before this change); the library's directory belongs in the build setting `LIBPATHS`. |
| "Build Failed (0 errors)" | A build command failed without an error HaikuCode recognises: read the Console. |
| gdb prints "No source file named ..." | A breakpoint of the open project names a file that the program being debugged does not contain, such as another target's file or a file that was moved or deleted. Harmless; delete it in the Breakpoints navigator. |
| Help > HaikuCode Help shows nothing | The Console lists the four places that were tried (see "Help and About"). |
| "... was changed on disk" | Another program changed or deleted the file: see "Files changed on disk". |
| In the chat: "No API key is configured. Set one in View > Chat Settings… or export ANTHROPIC_API_KEY." | Store a key in View > Chat Settings, or start HaikuCode from a shell where `ANTHROPIC_API_KEY` is set (see "Set up the key and the model"). |
| In the chat: "curl could not be run. Install it with "pkgman install curl"." | Install curl: `pkgman install curl`. |
| Haiku asks whether HaikuCode may use a key from the key store | That is Haiku's key store (the "Application keyring access" window) asking for permission to get, add or remove the key, and HaikuCode's window waits until you answer. The chat reads the key store once per run, when the first message needs the key, and again after you store or remove a key in Chat Settings, so it should not ask for every message; allow it. The dialog was seen on Haiku; in the real run it came once, at the first request, although the key was in the environment variable (a stored key is looked up first), and not again in eleven requests. It can come again: on the merged tree it appeared on the first message of a new run although "Allow always" had been chosen for HaikuCode earlier that day (the binary ran from a different directory; whether that matters was not established). |
| In the chat: "The request failed: HTTP 401", or "authentication_error" | The service refused the key. Check it in View > Chat Settings; remember that a key in the key store is used before `ANTHROPIC_API_KEY`, so a wrong stored key hides a right variable (Remove Key). |
| In the chat: "The request failed: curl: (6) Could not resolve host: api.anthropic.com", or "The connection ended without a response." | The network or DNS is not reachable from the machine; the chat needs a connection. |
| In the chat: the status stays at "Waiting for Claude…" | Press Stop. A request has no time limit once connected. |
| In the chat: "The file changed after the change was proposed; it was not applied." | You edited the tab, or another program changed the file, after the proposal. Ask Claude to propose it again. |

### Help and About

Help > HaikuCode Help opens this guide in a read-only Markdown tab, beside its live preview. Its jump bar says "Read Only" at the right: typing does nothing, the tab never gets the unsaved bullet, Save and Save All leave it alone, and Replace All in the Find navigator leaves it unchanged and says so in the Console. You can still select and copy text, use the Find bar and the jump bar, and switch the Markdown layouts. It looks in four places, in this order, and opens the first file that exists:

1. `/boot/system/documentation/packages/haikucode/user-guide.md`, where the package installs it;
2. `haikucode/user-guide.md` in your non-packaged documentation directory (`~/config/non-packaged/documentation`);
3. `docs/user-guide.md` one directory above the executable's directory, which is the `docs/` directory of a source checkout that was built in place (the executable is in `objects.x86_64-cc13-debug`);
4. `docs/user-guide.md` in the executable's own directory.

When none exists, the Console lists all four paths. Both the checkout and the installed package were verified on Haiku, the read-only tab included: a key event sent to the guide's text view by script changed nothing, Save All left the file alone and the three layouts switched. A real keystroke at the keyboard has not been tried. On the merged tree (2026-11-03, 13:18 to 13:40 EST, from the checkout, no package installed) it was seen again: "Read Only" at the right of the jump bar, a key event for "x" posted to the guide's text view changed nothing (the text still began with the heading, the caret stayed at the start and the tab label got no bullet) while the same event posted to the Console's input field inserted an x, so the event was delivered, and Save All left the file's size, modification time and checksum unchanged; Replace All on the Help tab was not exercised. Because the preview does not load images, the figures show as their descriptions there; the files are in `docs/screenshots/` of the source tree (and in the package's documentation directory). The tab is read-only from a source checkout too. To edit `docs/user-guide.md` there, close the Help tab first and then open the file with File > Open: opening a file that is already open selects its tab as it is, read-only or not. Help > About HaikuCode shows a short box that reads "HaikuCode 1.0.2 alpha" (the About window of 1.0.2 alpha was not opened on Haiku; `version -n` on the binary printed 1.0.2 alpha) and says that HaikuCode's own code is MIT and that the Markdown preview includes Markedly's code under its own licence. The version is read from the application's own resources.

### Language

HaikuCode is translated into English and German. It follows the system language: choose it in the Locale preferences, then start HaikuCode again. The menus, navigators, alerts, About box, project settings, New Project window and the counts are translated, and counts use the plural rules of the language ("1 Symbol", "3.516 Symbole", "2 Treffer in 1 Datei" in German; "1 error" and "2 errors" in English). About 40 error messages that come from HaikuCode's portable core (for example when a project file cannot be read) and the warnings of File > Import stay English, because that code cannot use the translation system. The German menus, navigators, About box, project settings, New Project window and count strings were seen on Haiku with the system language switched to German; the German tooltips and the German plurals of the build-failed and running-tests messages were not.

### Report a problem

Report problems and suggestions at `https://github.com/Druware/HaikuCode/issues`. The project is not yet public: the repository is private today, so that page can be opened only by people who have been given access. Say which Haiku version you use and what you did, and include the Console text if there is any.

### Version and licence

This is HaikuCode 1.0.2 alpha (Help > About HaikuCode shows it). HaikuCode's own code is MIT (`LICENSE`). The Markdown preview uses code from Markedly, a Markdown editor by the same author, which is kept under its own licence, GPLv3 or commercial, and not under MIT; its Markdown parser, md4c, is MIT. A binary that contains both therefore cannot be distributed under MIT terms alone, and the binaries Druware Software Designs distributes include the Markedly code under Markedly's commercial licence (decided on 2026-11-03, for now; its terms are not yet published). `docs/licensing.md` has the details and lists which licence covers which part of the tree and what follows from that. Nothing in this guide is legal advice.
