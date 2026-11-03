# HaikuCode user guide

This guide describes HaikuCode 1.0.1 alpha, a native IDE for Haiku OS modeled on the workflow of Xcode: one window with a Navigator, an Editor area, an Inspector and a Debug area. It is organised by task, so each section starts from something you want to do. HaikuCode is early software. It has been built and exercised on one real Haiku machine (R1/beta6, hrev60299, x86_64, gcc 13.3.0), and part of what this guide describes has never been tried on Haiku. Everything marked "not yet verified on Haiku" is honest about the state of testing: the code is there, but nobody has seen it work on a Haiku machine yet. The itemised test results are in the Status table of `README.md`, and the design is in `docs/architecture.md`.

In this guide "Cmd" is Haiku's Command key, which is the Alt key by default on a PC keyboard, and "Opt" is the Option key.

## Getting started

### Install

There is no package yet. You build HaikuCode from its source tree on a Haiku machine that has the development tools (gcc, g++ and make):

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

Start with a project from `examples/HelloHaiku/HelloHaiku.hcproj` in the source tree: open it as described in the next section, press Run, and a "Hello, Haiku!" window appears.

### The window

![The HaikuCode main window with the HaikuCode project open. The toolbar at the top has a green Run button, a red Stop button, a Debug button with a bug icon, the scheme pop-up showing HaikuCode, the activity text Ready, and three pane toggle buttons at the right. On the left the Navigator pane has a strip of small icon tabs, with a tooltip reading Debug over one of them, above the Project tree whose groups App and Core are expanded to show their source files. The Editor area has one tab, main.cpp, with a close box. Under the tab is the jump bar, showing the file path and a symbol pop-up labelled No Selection, and under it the C++ source with line numbers and grey comments. Below the editor is the Debug area, with a row of dimmed debug buttons and a Clear button, a Variables list and a Console with an Input field.](screenshots/main-window.png)

This screenshot was taken with an earlier build: the Debug area's buttons were text buttons then and are icon buttons now, and the navigator strip had seven tabs and now has eight.

HaikuCode has one window with four areas:

- The Navigator, on the left, is a strip of eight icon tabs above the list for the selected tab. In order, the tabs are Project, Source Control, Symbols, Find, Issues, Tests, Debug and Breakpoints. Hold the pointer over a tab to see its name (the tooltips are not yet verified on Haiku).
- The Editor area, in the middle, has one tab per open file. Above each file's text is the jump bar, which shows the file path and a pop-up of the symbols in the file.
- The Inspector, on the right, shows facts about the selected file: its name, type, full path and which targets include it.
- The Debug area, at the bottom, has a row of icon buttons (Continue, Pause, Step Over, Step Into, Step Out, and Clear at the right), a Variables list and the Console, which shows build, run and debug output. Under the Console is an Input line.

<!-- figure to add: close-up of the navigator tab strip with all eight icon tabs at the default 1000 x 650 frame, one tab selected -->

The toolbar holds, from the left: the Run, Stop and Debug icon buttons, the scheme pop-up, the activity text and three pane toggle buttons. Run builds the active scheme and then runs its product, Stop stops whatever is running (a build, a program, a test run or a debug session) and Debug builds and runs the product under gdb. The scheme pop-up shows "No Scheme" until a project is open. The activity text reports what HaikuCode is doing: Ready, Building, Build Succeeded, Build Failed (N errors), Running, Stopped, Debugging, Paused at file:line, Testing, Tests Passed or Tests Failed (N). The three toggle buttons at the right show and hide the Navigator (left), the Debug area (bottom) and the Inspector (right); a pane that is shown has its button drawn pressed. A real mouse click on these buttons, and their tooltips, are not yet verified on Haiku. If you collapse a pane by dragging its splitter, its button catches up only at the next toggle.

The View menu does the same with the keyboard. View > Navigators lists the eight navigators, with the current one marked. Hide Navigator, Hide Inspector and Hide Debug Area (the label changes to Show when the pane is hidden) toggle the panes, View > Hide/Show Markdown Preview toggles the Markdown preview, and View > Project Settings opens the Build Settings editor.

### Keyboard shortcuts

| Action | Menu | Shortcut |
|---|---|---|
| Show Project, Source Control, Symbols, Find, Issues, Tests, Debug, Breakpoints navigator | View > Navigators | Cmd+1 to Cmd+8, in that order |
| Hide or show the Navigator | View | Cmd+0 |
| Hide or show the Inspector | View | Opt+Cmd+0 |
| Hide or show the Debug area | View | Shift+Cmd+Y |
| Hide or show the Markdown preview | View | Shift+Cmd+P |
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
| Build | Product | Cmd+B |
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

The shortcuts Cmd+1 to Cmd+8, Cmd+U, Shift+Cmd+F and Shift+Cmd+P are not yet verified as keystrokes on Haiku; the menu items and the messages they send were exercised. Stop Debugging, Delete All Breakpoints, Project Settings, Close Project and the other menu items not listed here have no shortcut. Opening the Find menu with the mouse is not yet verified on Haiku. Two menu entries are placeholders that are disabled in this release: File > Open Recent and Navigate > Jump to Definition.

## Open or create a project

A HaikuCode project is one text file named `<Name>.hcproj` in the project directory. It lists the project's targets (what to build), configurations (Debug, Release), schemes (which target in which configuration the toolbar builds and runs) and the groups of files shown in the Project navigator. The exact format is in `docs/project-file-format.md`.

### Create a project

Choose File > New Project (Shift+Cmd+N). The New Project window has a list of templates, three fields and a Choose button:

- Template: Haiku Application, Command-Line Tool, Shared Library or Static Library.
- Name: a letter followed by letters, digits, `_` or `-`.
- Signature: for a Haiku Application only. It fills itself in as `application/x-vnd.<Name>` while you type the name, and stops following the name once you edit it by hand. It is written into the generated `main.cpp` and `.rdef`, and into the project file. For the other templates the field is disabled.
- Location: the parent directory, your home directory at first. Choose opens a directory panel.

Create makes the directory `<Location>/<Name>`, which must not exist yet, writes the sources and `<Name>.hcproj` into it, closes the window and opens the new project. If anything fails, an alert shows the reason and the files already written are removed again. Every template makes a Debug configuration (no optimisation, with debug information) and a Release configuration (optimisation level 2), one target and one scheme named after the project that builds the Debug configuration. An application gets `src/main.cpp`, which shows a window reading "Hello from <Name>!", and `<Name>.rdef`, which carries the signature and version; a command-line tool gets `src/main.cpp`; a library gets `src/<Name>.h` and `src/<Name>.cpp`. A project created this way was built and run on Haiku.

<!-- figure to add: the New Project window with the four templates listed, a name entered and the signature filled in -->

### Open a project

- File > Open (Cmd+O) shows a file panel where you can choose several files. A file ending in `.hcproj` opens as the project, and any other file opens in an editor tab.
- Drop a `.hcproj` file on the window to open it, or any other file to open it in a tab. The drop was verified with a Haiku drop message; a real drag from Tracker is not yet verified on Haiku.
- Start HaikuCode from a shell with the file as an argument, for example `HaikuCode path/to/Project.hcproj`.

Opening a project closes the project that was open: modified files are saved first, and a file that cannot be saved stays open. File > Close Project closes the project and its tabs without opening another (not yet verified on Haiku). The window title shows the project name.

When you start HaikuCode without a file, it reopens the last project you opened, with the scheme you had selected, if that file still exists. Starting it with a file or by double-clicking a `.hcproj` skips that. Closing a project does not make HaikuCode forget it: the next plain start reopens the project you closed last.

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

Each open file has a tab, with a small "x" close box at its right end (a real click on the close box is not yet verified on Haiku). File > Close File (Cmd+W) closes the current tab, and Shift+Cmd+] and Shift+Cmd+[ move to the next and previous tab. Closing a modified file saves it first, without asking; if the save fails, the tab stays open and the Console says why. Opening a file that is already open selects its tab. An unsaved tab is labelled with a bullet before its name; that marker is not yet verified on Haiku.

Above the text, the jump bar shows the full path of the file and, at its right, a pop-up of the file's symbols: functions, classes, structs, enums, namespaces and macros for C and C++ files, and the headings of a Markdown file. Choosing an entry moves the caret to that line and scrolls it into view. The pop-up's label follows the caret, and it says "No Selection" before the first symbol. The list is a best-effort scan and it is refreshed shortly after you stop typing. It misses some C++ constructs, such as operator overloads.

There is no Go to Line command. You reach a line through the jump bar, or by selecting a result in the Issues, Find, Symbols, Breakpoints or Tests navigators.

### The text

C and C++ files (`.c`, `.cpp`, `.cc`, `.cxx`, `.h`, `.hpp`, `.hh`) have a gutter at the left of the text: a narrow column for breakpoints, then right-aligned line numbers, and a tint on the current line, which follows the caret. Clicking a line number selects that line. The gutter widens when the file passes 999 lines.

Syntax highlighting covers C, C++, `.rdef` resource files (C++ rules plus the resource compiler's keywords) and Markdown. In the light colour scheme comments are grey, `#include` lines brown with the header name red, keywords purple, types teal, strings red and numbers blue. Highlighting follows your edits as you type. A dark palette is chosen when the document background is dark; that palette is not yet verified on Haiku. Other file types are shown without colour.

![The Find navigator of HaikuCode searching for the word unverified, with the Find field filled in, an empty Replace field, an unchecked Match case box and Find and Replace All buttons. Below them the results are grouped by file: docs/architecture.md with 3 matches on lines 13, 186 and 188, and docs/roadmap.md with 2 matches on lines 3 and 49. The status line under the list reads 5 matches in 2 files. In the editor area, four tabs are open, README.md, md-sample.md, main.cpp and roadmap.md, and roadmap.md is selected. It is shown as a Markdown document with the source on the left, where the matched word is selected, and the rendered preview on the right.](screenshots/project-find.png)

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

Save (Cmd+S) saves the current tab and Save All (Shift+Cmd+S) saves every modified tab. HaikuCode saves atomically: it writes a temporary file next to the original, copies the original's permissions and all its BFS attributes (the MIME type among them) onto it, and renames it over the original, so a failed save never leaves a half-written file. Build, Run, Debug and Test save every modified file first, and Quit saves them too; if a save fails, the build does not start and the window stays open so you can read why in the Console.

HaikuCode does not notice that a file changed on disk: an open tab keeps the text it loaded.

### The Inspector

The Inspector follows the selected tab, or the file you click in the Project navigator. It shows the file's Name, its Type (the MIME type, or the extension if the file has none) and its Full Path. For a file in the project it also shows Target Membership: one check box per target. Switching a box on or off adds the file to or removes it from that target's source, header or resource list, and saves the project file.

### Resource files

An `.rdef` file opens in a tab with syntax highlighting. When an application target lists `.rdef` files as resources, a build compiles them with `rc`, attaches the result with `xres` and runs `mimeset` on the product. The application's signature is the one in the `.rdef` file: the Signature field of the Build Settings editor edits the project file's own `signature` line, which the build does not use, so keep the two in step by hand.

## Build and run

### Schemes and configurations

A scheme names one target and one configuration, plus optional command-line arguments for Run. The scheme pop-up in the toolbar (or Product > Scheme) selects the active one, and HaikuCode remembers your choice. A new project has one scheme, which builds the Debug configuration. HaikuCode has no scheme editor: to build another configuration, add a scheme to the `.hcproj` file with a text editor, after the target and the configuration it names, and open the project again. For example:

```
scheme MyAppRelease
	target MyApp
	configuration Release
end
```

A `scheme` block may also contain `argument` lines, one per command-line argument for Run.

### Build, Clean, Run, Stop

- Product > Build (Cmd+B) generates the Makefile for the active scheme and runs `make` on it, using as many parallel jobs as the machine has processors. The activity text shows "Building <Target>: <Configuration>" and then "Build Succeeded" or "Build Failed (N errors)". A second Build with nothing changed says there is nothing to be done.
- Product > Clean (Shift+Cmd+K) removes the product, the objects and the compiled resources.
- Product > Run (Cmd+R, or the Run button) builds, and when the build succeeds runs the product from the project directory with the scheme's arguments. The program's output appears in the Console.
- Product > Stop (Cmd+. or the Stop button) stops a build, a running program, a test run or a debug session. A program gets SIGTERM, and if it is still running 3 seconds later HaikuCode kills it and logs "Process ignored SIGTERM; killed." Quitting HaikuCode does the same.

Build, Run and the others are disabled while something is running; Stop is enabled then. They need an open project and a scheme. HaikuCode never builds more than one thing at a time.

### The generated Makefile

You do not write a Makefile. HaikuCode writes one for each target and configuration at `build/<Target>-<Configuration>/Makefile` in the project directory, rewrites it before every build when its content changed, and builds the objects and the product in the same directory. Do not edit it. It calls `g++` with `-std=c++17` for C++ sources and `gcc` for C sources, `ar rcs` for static libraries, and for applications with resources `rc`, `xres` and `mimeset`. Generated Makefiles do not support paths with spaces. Two sources that would give the same object name (for example `main.c` and `main.cpp`) are refused with a message, and so are sources with an extension other than `.c`, `.cpp`, `.cc` or `.cxx`.

### The Issues navigator and inline annotations

HaikuCode reads the compiler and linker output as `make` produces it. Errors, warnings and notes go to the Issues navigator (Cmd+5). A failed build shows the Issues navigator for you and logs "Build failed (N errors, M warnings)." Selecting an issue opens its file and selects the offending line.

In the editor, a failed build marks each offending line with a red badge holding the message at the end of the line and a red marker in the gutter. The badges stay attached to their lines as you edit, and they are cleared when the next build starts. Warnings (yellow) and notes (blue) are drawn the same way but have not been seen yet on Haiku, so those colours are not yet verified.

<!-- figure to add: a failed build showing the Issues navigator with an error selected and the red badge on the offending line in the editor -->

### The Console and its Input line

The Console in the Debug area shows the build commands and their output, the program's output, and HaikuCode's own messages. The Clear button empties it. HaikuCode does not clear it when you switch projects.

The Input line under the Console sends what you type, followed by a newline, to the standard input of the running program (and, during a debug session, to the program through gdb). It works while a program runs under Run or under the debugger; at other times the Console says "No process is running."

### Build Settings

View > Project Settings, or a double-click on the project at the top of the Project navigator, opens a project tab with a Build Settings editor:

- Target (pop-up), Type (pop-up), Signature, Libraries and Include paths of the selected target;
- a Build Settings grid: one row per setting (hold the pointer over a name for a description), a column for All configurations and one column per configuration;
- a Configuration Defaults grid for settings that apply to a whole configuration.

The settings the Makefile generator understands are `OPTIMIZE` (the -O level), `DEBUG` (not 0 adds -g), `DEFINES`, `CFLAGS`, `CXXFLAGS`, `LDFLAGS`, `CC` and `CXX`. For the flag and define settings the layers add up (configuration, then target, then target-for-configuration); for the others the most specific value wins. A field commits when you press Enter or leave it, the project file is rewritten, and an empty value removes the setting. The editor changes the targets and configurations that exist; it cannot add or remove targets, configurations or schemes.

## Debug

HaikuCode debugs through gdb, not through Haiku's own Debugger. Install it with `pkgman install gdb`; without it, starting a debug session logs "gdb not found. Install it with: pkgman install gdb". Use a configuration that has debug information (the Debug configuration of a new project does: its `DEBUG` setting is 1).

### Start and stop

Product > Debug (Opt+Cmd+R, or the Debug button) builds the active scheme and, when the build succeeds, starts gdb on the product with the scheme's arguments, sets your breakpoints and runs the program. The activity text shows "Debugging <Target>", then "Running" or "Paused at main.cpp:15". Only one session can run at a time. Stop Debugging (Debug menu, or Stop) ends the session: it interrupts a program that is running, asks gdb to exit and kills gdb if it has not exited after 2 seconds. When the program itself exits, the Console reports its exit code and the session stays open until you stop it (read from the code; not yet verified on Haiku). Quitting HaikuCode or closing the project during a session also ends it, which is not yet verified on Haiku.

### Breakpoints

Click in the narrow column at the left of the gutter, beside a line, to set or clear a breakpoint: a blue tag appears on the line. Clicking a line number does not set one. The Breakpoints navigator (Cmd+8) lists them as `file:line`; selecting one opens the file at the line. The Delete or Backspace key in that list removes the selected breakpoint, and Product > Delete All Breakpoints removes them all (both not yet verified on Haiku). Breakpoints are saved in the settings as soon as they change, so they come back after you quit and restart. A breakpoint you set or clear during a session reaches gdb at once (not yet verified on Haiku). If you edit the file and the breakpoint moves, the new position is used from the next session.

### Stopped state

When the program stops at a breakpoint, HaikuCode opens the file, marks the line with a green arrow and tint, shows the activity text "Paused at <file>:<line>", and on the first stop of a session shows the Debug navigator (Cmd+7). The Debug navigator lists the stack frames; selecting a frame opens its source line and loads that frame's variables into the Variables list in the Debug area. The Variables list shows each local as `name = value (type)`. It is a flat list: there are no expandable structs or pointers. While the program runs, the Variables list and the frames are empty, and they fill again at the next stop.

![HaikuCode paused in a debug session. The Debug navigator is selected in the Navigator and lists six stack frames: 0 _kern_port_buffer_size_etc, 1 BLooper::ReadRawFromPort, 2 BLooper::ReadMessageFromPort, 3 BLooper::task_looper, 4 BApplication::Run and 5 main in main.cpp at line 29. The activity text in the toolbar reads Paused. The Editor area shows No Editor, because the program was interrupted inside system code. In the Debug area a row of icon buttons has Continue, Step Over, Step Into and Step Out enabled, Pause dimmed, and the round Clear button at the right. The Console shows that the program HelloHaiku received signal SIGINT. A small window reading Hello, Haiku! from the debugged program overlaps the top left of the screenshot.](screenshots/debugger-paused.png)

### Continue, pause and step

The row of buttons in the Debug area, and the Debug menu, control a paused program: Continue (Ctrl+Cmd+Y), Step Over (Shift+Cmd+O), Step Into (Shift+Cmd+I) and Step Out (Shift+Cmd+T). Pause (Ctrl+Cmd+.) interrupts a running program; it is enabled only while the program runs, and the others only while it is stopped. Stepping and continuing from the row of buttons is not yet verified on Haiku; the same actions from the Debug menu were exercised, and so were the buttons' enabled states. Pause sends SIGINT to the program alone, not to gdb.

### What the debugger does not do

One session at a time; no expandable variables; no watchpoints, conditional breakpoints, register or memory views. The debugger's own harmless line "setpgrp failed in child" is filtered from the Console.

## Find in the project and symbols

### Find navigator

The Find navigator (Cmd+4) searches every file listed in the project's groups for a piece of text. Choose Find > Find in Project (Shift+Cmd+F), which needs an open project, to show it with the cursor in the Find field; a one-line selection in the editor becomes the search text. Type the text and press Enter, or click Find. Searching is plain text, not regular expressions, and there is no whole-word option. Match case is off by default and then folds ASCII letters only; Match case on is not yet verified on Haiku. Files that are open in tabs are searched from their editor text, so unsaved edits are found, and files that are on disk but not in the project's groups are not searched.

Results are grouped by file, each as "path (count)" with its matches below it as "line: excerpt", in line order, and the status line says "N matches in M files". Selecting a match opens the file with exactly that match selected.

Replace All replaces the Find text with the Replace text in every file in the results. It searches again first, makes the replacements in the editor, one tab per changed file, and leaves the tabs modified and unsaved, so you can look at them, undo them or save them with Save All. The Console reports "Replaced N occurrences in M files." You cannot replace a subset of the matches.

### Symbols navigator

The Symbols navigator (Cmd+3) lists the functions, classes and other symbols of the project's C and C++ files (`.c`, `.cc`, `.cpp`, `.cxx`, `.h`, `.hh`, `.hpp`, `.hxx`), sorted by name without regard to case. Each entry reads like `MainWindow::_Log — function, MainWindow.cpp:880`. The Filter field narrows the list as you type, matching a part of the name (including its scope) without regard to case, and the status line shows the number of symbols. Selecting an entry opens the file and selects the line.

The index comes from `ctags` (Universal Ctags from HaikuPorts, `pkgman install ctags`) when it is installed. Without it the navigator falls back to the same built-in scanner as the jump bar, says "ctags is not installed; built-in outline" and logs the install hint once per project. Prototypes and declarations are not listed when ctags builds the index. The index is rebuilt when a project opens, after every save and after every change to the project's file list.

![The Symbols navigator of HaikuCode showing 2044 symbols sorted by name, with the Filter field above the list. Entries read like ProjectEditorView::_AddField, function, followed by the file name, and the status line under the list reads 2044 symbols. The Editor area shows App.h open next to main.cpp, with a header comment and include lines, and the toolbar activity text reads Building HaikuCode: Debug.](screenshots/symbols-navigator.png)

## Source control

The Source Control navigator (Cmd+2) shows the state of the git repository that contains the project, and can commit selected files. It runs the `git` command line, so git must be installed (`pkgman install git`).

- The first line shows "Branch: <name>", or "Detached HEAD".
- Below it the changed files are listed, each as a badge letter, two spaces and the path relative to the repository root. A renamed file also shows the old path. You can select several files.
- Message is the commit message field. Commit is enabled when the message is not empty and at least one file is selected. It stages the selected files that have changes in the working tree and commits exactly the selected files. git's output goes to the Console, a successful commit clears the message and the list refreshes.
- Refresh reads the status again. The list also refreshes when you open a project, save a file, change the project's file list, or show the navigator from the View menu or the tab strip.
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

Only M and ? have been seen on Haiku. The status HaikuCode asks git for does not include ignored files, so the badge `!` that is reserved for them does not normally appear. If the project is not in a repository the navigator says "Not a git repository"; if git is missing it says "git is not installed" and logs the install hint. A commit that git refuses, for example without a configured `user.name`, shows git's message in the Console; those failure paths are not yet verified on Haiku.

This is not a git client. It has no diff view, no staging control beyond the selection, and no pull, push, branch, merge or discard.

<!-- figure to add: the Source Control navigator with a branch line, several changed files with M and ? badges, a commit message and the Commit button enabled -->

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

The Tests navigator (Cmd+6) shows each unit-test target, its suites and its tests, each with a mark: a grey ring when not run, amber while running, green when passed and red when failed or in error. A failed test has its failure lines under it. A target that has not been built yet reads "<Target> (not built yet)", because the navigator learns the test names by running the program with `--list`. A status line summarises the last run, and the Run button runs the selected target, suite or test, or all targets if nothing is selected.

Product > Test (Cmd+U) builds every unit-test target (in the configuration of the active scheme), lists and runs it, and shows the Tests navigator. The Console gets the failure lines and a summary such as "Tests: 1 passed, 1 failed, 0 errors", and the activity text becomes "Tests Passed" or "Tests Failed (N)". A run that names a test that does not exist counts as failed. The item is enabled when the project has a unit-test target. A double-click on a failure, or on a failed test, opens the file at that line. Stop during the build or the run was verified on Haiku. The Release configuration, a target that fails to build, a crashing test (the ERROR path) and several unit-test targets queued one after another are not yet verified on Haiku.

![The Tests navigator of HaikuCode after a run with one failure. The tree shows the target KitTests, its suite KitTestsTest and two tests: Example, marked red, with a selected failure line below it that reads KitTestsTest.cpp:36 equality assertion failed, and Second, marked green. The status line reads 1 passed, 1 failed, 0 errors, and a Run button is at the bottom of the pane. The Editor area shows KitTestsTest.cpp with line 36, the CPPUNIT_ASSERT_EQUAL line, selected. The toolbar activity text reads Tests Failed 1, and the Console shows Ran 2 tests, 1 passed, 1 failed, 0 errors.](screenshots/tests-navigator.png)

HaikuCode's own tests are being converted to the same CppUnit model, as a `CoreTests` unit-test target of `HaikuCode.hcproj`.

## Markdown

A file ending in `.md` or `.markdown` opens in a Markdown tab: the editor on the left and a live preview of the rendered document on the right. The editor wraps long lines at the width of the view and has no gutter and no horizontal scroll bar. It colours headings, markers, emphasis, code spans, fenced code blocks and links, and the jump bar lists the document's headings, indented by level (a heading underlined with `===` or `---` is not listed). The preview is drawn again shortly after you stop typing. Edits are saved like any other file.

![A Markdown tab in HaikuCode. The editor on the left shows the source of a sample document: a heading, a paragraph with inline code, a link, bold and emphasis, a bullet list with a nested bullet, a numbered list, a small table, a fenced code block, a block quote and a long paragraph that wraps, with the markers coloured. The preview on the right shows it rendered, with a large heading, the link underlined, bullets with a hollow nested bullet, numbers, the table in monospace type with column bars, the code block in monospace type and the quote with a bar at its left. The jump bar reads Sample heading one, and the Navigator on the left is showing the empty Breakpoints list.](screenshots/markdown-preview.png)

Use View > Hide Markdown Preview (Shift+Cmd+P) to give the editor the whole width, and View > Show Markdown Preview to bring the preview back. The item is enabled when the current tab is a Markdown tab. Your choice is remembered in the settings and applies to the Markdown tabs you open afterwards; tabs that are already open keep their own state until you toggle them. The Shift+Cmd+P keystroke is not yet verified on Haiku. There is no preview-only mode and the editor and the preview do not scroll together.

The preview understands CommonMark plus GitHub-style tables, strikethrough, task lists and autolinks. It does not support footnotes, front matter or math. It does not load images: an image is shown as `[Image: alt text]`, so write useful alt text. Links are underlined; a link opens only if it starts with `http`, `https` or `mailto` (clicking links in the preview is not yet verified on Haiku). The preview is read-only styled text, so code blocks have no background. A document over 2 MB is not rendered and the preview says "Preview disabled for large files" (not yet verified on Haiku). The dark theme is not yet verified on Haiku either.

The preview pads each table column to its widest cell, so a table with very long cells shows as many wrapped rule lines before its text; nothing is lost. Keep table cells short, or read that table in the editor. Because the editor's colouring is a simple line-based rule and the preview follows a full Markdown parser, the two can occasionally disagree about what is a heading or a list.

## Settings, files and troubleshooting

### Settings

HaikuCode keeps its settings in `~/config/settings/HaikuCode/settings` (`B_USER_SETTINGS_DIRECTORY/HaikuCode/settings`). It is a flattened `BMessage`, not a file to edit by hand. It is written when you quit, and the breakpoints are also written each time they change. It holds:

- the window frame, restored exactly after a quit and restart;
- whether the Navigator, the Inspector and the Debug area are shown (restoring these panes across a restart is not recorded as verified on Haiku);
- whether Markdown previews are shown;
- the path of the last project you opened and the name of the last scheme you selected, which are used to reopen the project at the next start;
- your breakpoints, as file paths and line numbers.

Nothing else is remembered: open tabs, the selected navigator, the Console text and the Find fields are not saved. Delete the settings file while HaikuCode is not running to go back to the defaults (a window of 1000 x 650 pixels with every pane shown).

### Known limitations you may meet

- The editor is a plain text view with a gutter beside it: no code folding and no completion. The editor does not reload a file that changed on disk.
- Syntax highlighting is approximate: a block comment that starts inside a preprocessor line ends that line, a `//` comment continued with a backslash is not continued, and text being composed with an input method stays plain until you confirm it.
- The Find bar is about 600 px wide and can squeeze the side panes in a window of 1000 px.
- Project-wide Find runs on the window's own thread and is meant for small projects.
- The Console is not cleared when you switch projects.
- Generated Makefiles do not support paths with spaces.
- The Source Control navigator is not a git client (see above). If git prints a warning while HaikuCode reads the status, the navigator shows "git failed" and the lines are in the Console.
- The tooltips of the icon buttons and tabs, and real mouse clicks on the toolbar buttons, tab close boxes and navigator tabs, are not yet verified on Haiku.

### Troubleshooting

| You see | What to do |
|---|---|
| "No project is open." or "No scheme is selected." | Open a project, and choose a scheme in the toolbar. A project file without a `scheme` block cannot be built. |
| "Build failed: target ..." before anything runs | The project is not valid for building: see "The generated Makefile" for what is refused. |
| Build errors in the Issues navigator | Select an issue to open the line. The full output is in the Console. |
| "gdb not found. Install it with: pkgman install gdb" | Install gdb. |
| The Symbols navigator says "ctags is not installed; built-in outline" | Optional: `pkgman install ctags`. |
| "git is not installed" or "Not a git repository" | Install git, or use a project that is in a repository. |
| A unit-test target fails to link with `-lcppunit` | Install cppunit: `pkgman install cppunit_devel`. |
| A target in the Tests navigator reads "(not built yet)" | Run Product > Test, or build the target. |
| Help > HaikuCode Help shows nothing | The Console says where the guide was looked for. |
| An edit made outside HaikuCode does not show | Close the tab and open the file again. |

### Help and About

Help > HaikuCode Help opens this guide in a Markdown tab, beside its live preview. Because the preview does not load images, the figures show as their descriptions there; the files are in `docs/screenshots/` of the source tree. Help > About HaikuCode shows a short box with the copyright line of HaikuCode's own code.

### Report a problem

Report problems and suggestions at `https://github.com/Druware/HaikuCode/issues`. The project is not yet public: the repository is private today, so that page can be opened only by people who have been given access. Say which Haiku version you use and what you did, and include the Console text if there is any.

### Version and licence

This is HaikuCode 1.0.1 alpha. HaikuCode's own code is MIT (`LICENSE`). The Markdown preview uses code from Markedly, a Markdown editor by the same author, which is kept under its own licence, GPLv3 or commercial, and not under MIT; its Markdown parser, md4c, is MIT. A binary that contains both therefore cannot be distributed under MIT terms alone, and which licence a distributed binary will carry is an open decision. `docs/licensing.md` lists which licence covers which part of the tree and what follows from that. Nothing in this guide is legal advice.
