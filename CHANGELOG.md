# Changelog

All notable changes to HaikuCode are listed here, newest first. Version numbers follow the `VERSION` file at the repository root (`MAJOR.MIDDLE.MINOR[-VARIETY[.INTERNAL]]`, see `docs/releasing.md`); `tools/bump-version` starts a new section.

## 1.0.1-alpha - 2026-11-02

The first release: a native, Xcode-style IDE for Haiku written against the public Haiku API, built and checked on one Haiku R1/beta6 machine (hrev60299, x86_64, gcc 13.3.0).

### Added

- One window in Xcode's layout: Navigator, tabbed Editor area, Inspector and a Debug area with the console; a toolbar with Run, Stop and Debug buttons, the scheme pop-up, the activity text and Navigator, Debug Area and Inspector toggles. The window frame, the last project, breakpoints and the Markdown preview setting are kept in the settings file, and the last project is reopened at launch.
- Projects in a documented text format (`.hcproj`, `docs/project-file-format.md`): the Project navigator; File > New Project with Haiku Application, Command-Line Tool, Shared Library and Static Library templates; New Group, New File, Add Files to Project, Remove from Project and Delete Group; target membership in the Inspector; a Build Settings editor per configuration. HaikuCode builds itself from its own `HaikuCode.hcproj`.
- Product > Build, Clean, Run and Stop through a generated Makefile run with `make -j<cores>`, with the output streamed to the console, the compiler's errors and warnings in the Issues navigator and as inline annotations, Stop escalating from SIGTERM to SIGKILL after 3 seconds, and a console input field that writes to the program's standard input.
- Source editor: line-number gutter, current-line highlight, syntax colouring for C and C++ (raw strings included), rdef and Markdown, a light and a dark palette, multiple tabs with close boxes, a jump bar of the file's symbols, a Find bar (Find Next and Previous, Use Selection for Find, Match case) and atomic saves that keep the file's permissions and attributes.
- Debugging with gdb through its machine interface (Product > Debug): breakpoints set in the gutter and listed in the Breakpoints navigator, stack frames in the Debug navigator, local variables, Continue, Pause, Step Over, Step Into, Step Out and Stop Debugging, from the Debug menu and from icon buttons in the Debug area.
- Navigators in Xcode's order behind an icon tab strip: Project, Source Control, Symbols, Find, Issues, Tests, Debug, Breakpoints (Cmd+1 to Cmd+8).
- Find navigator: project-wide find and replace in plain text, including the unsaved text of open files; Replace All leaves its edits unsaved in tabs.
- Symbols navigator: a project-wide index from Universal Ctags with a filter field, falling back to the built-in outline when ctags is not installed.
- Source Control navigator (git on the command line): the branch with its upstream and ahead and behind counts, the changed files with status badges, and a commit of the selected files with a message.
- Unit-test targets: the `unit-test` target type linked with CppUnit, File > New Unit Test Target, the Tests navigator with per-test results and failure lines that open the failing assertion, and Product > Test (Cmd+U).
- Markdown tabs with a live preview, using the Markdown kit and preview of Markedly (CommonMark plus GitHub tables, strikethrough, task lists and autolinks), and View > Hide/Show Markdown Preview.
- A vector application icon in the Haiku icon style, icons for the navigator tabs, toolbar and Debug area, and Tracker file icons in the Project and Find navigators.
- A user guide (`docs/user-guide.md`) and two example projects, `examples/HelloHaiku` and `examples/UnitTestDemo`.
- A single version number: the `VERSION` file, this changelog, the `app_version` resource kept equal to it by the core tests, `tools/bump-version` to move to the next version, and an About box that reads the version from the application's own resources.

### Changed

- The application signature is `application/x-vnd.Druware-HaikuCode`; it replaces `application/x-vnd.HaikuCode` of the development builds and stays fixed from this release on.
- The version moved from 0.1.0 (development) to 1.0.1 alpha.
- The About box states that HaikuCode's own code is under the MIT License and that the Markdown preview includes Markedly's code under its own licence (GPLv3 or commercial); see `docs/licensing.md`.

### Known limitations

- Built and run on one Haiku machine only. Tooltips and real pointer clicks on the toolbar, Debug area, navigator tabs and tab close boxes, the dark palette, and Add Files, Remove from Project and Delete Group have not been exercised on Haiku.
- A binary built from this tree combines MIT code with Markedly's GPLv3-or-commercial code and cannot be distributed under the MIT terms alone (`docs/licensing.md`).
- The editor does not notice files changed on disk.
- Find works on plain text only: no regular expressions or whole-word option, and Replace All replaces every match.
- The debugger shows variables as a flat list: no expanding of structures or pointers, no watchpoints, conditional breakpoints, register or memory views, and a breakpoint moved by editing applies from the next session.
- Source Control has no diff view and no pull, push, branch or discard.
- The Symbols index is rebuilt for the whole project on every save and does not list prototypes and declarations.
- Markdown: no preview-only mode or scroll sync, setext headings are not coloured or listed in the jump bar, images show as `[Image: alt]`, and wide tables are padded to their widest cell.
- One unit-test runner runs at a time.

Earlier versions were not released.
