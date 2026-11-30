# Provenance of third_party/ihaveissues

This directory holds a vendored copy of part of **I Have Issues**, the user's own issue tracker by Druware Software Designs: the part of its portable C++17 core `issueskit` that reads, models and writes the `.issues` JSON document format (the model, its enums and dates, the JSON reader and writer, the document coder, string helpers and UUIDs), and the issue views of its Haiku application (the issue list row, the read-only issue detail text, the detail pane with the notes and resolution editors and the Resolve As / Reopen actions, the modal add/edit window, the type and priority badges, and the `what` constants they send; public Haiku API, namespace `ihaveissues`). HiLo uses them for its I Have Issues editor plugin, `src/plugins/issues/IssuesEditorView.{h,cpp}`, which opens `.issues` files in an editor tab (see `docs/editor-plugins.md`). It is kept as close to the original as possible so that it can be synced with I Have Issues later: namespaces, file names, API names and coding style are I Have Issues', not HiLo's, and HiLo's coding guidelines do not apply here.

## Origin

| | |
|---|---|
| Repository | `/Users/arsatori/Sources/repos/Druware/I-have-issues` (local checkout) |
| Commit | `fe3d470` (`fe3d470e749390742a7c98fb0c05a1ce7922d745`, "Reworked a handful fo UI bugs. Added Package build.", 2026-11-04); `git status` showed no uncommitted changes anywhere in the checkout when the files were copied |
| Date copied | 2026-11-30 |

## Licence

Two licences apply, and they differ; see "Open licence question" below.

- `kit/` (from `libs/issueskit`) is covered by the repository's top-level licence: GPLv3 or a commercial licence, at the licensee's choice, Copyright 2026 Druware Software Designs. `COPYING` here is that statement of the choice and `LICENSE` the full GPLv3 text, both byte-for-byte copies of the repository's top-level files.
- `haiku/` (from `apps/Haiku`) is covered by that directory's own `LICENSE`, copied as `haiku/LICENSE`: its source code is MIT (Part A); official binary distributions built by Druware are under the Druware Commercial Binary License (Part B); the names "I Have Issues" and "Druware", the icon and the application signature are not licensed.

The kit and the Haiku views use no third-party code. The repository's `NOTICE` lists only components of its Windows application and was not copied.

### Open licence question

HiLo's own sources are MIT, and the vendored Markedly code was relicensed by its owner to MIT or commercial (see `third_party/markedly/PROVENANCE.md` and `docs/licensing.md`). The issueskit part here is GPLv3 or commercial. As it stands, a HiLo binary built from this tree contains GPLv3-or-commercial code and can be distributed by anyone other than Druware only under the GPLv3. Druware owns I Have Issues and can resolve this the way it did for Markedly (a relicensing of the vendored kit recorded under "Local edits", or a decision that Druware's binaries take the kit under the commercial option); that decision has not been made, and `docs/licensing.md` has not been updated for it.

## Copied files

Paths on the left are relative to this directory, on the right relative to the I Have Issues repository. Every file is a byte-for-byte copy of the file at the commit above (checked with `cmp`).

| Here | In I Have Issues |
|---|---|
| `COPYING` | `COPYING` |
| `LICENSE` | `LICENSE` |
| `kit/include/issueskit/IssueDate.h` | `libs/issueskit/include/issueskit/IssueDate.h` |
| `kit/include/issueskit/IssueEnums.h` | `libs/issueskit/include/issueskit/IssueEnums.h` |
| `kit/include/issueskit/IssueModel.h` | `libs/issueskit/include/issueskit/IssueModel.h` |
| `kit/include/issueskit/IssuesError.h` | `libs/issueskit/include/issueskit/IssuesError.h` |
| `kit/include/issueskit/IssuesJsonCoder.h` | `libs/issueskit/include/issueskit/IssuesJsonCoder.h` |
| `kit/include/issueskit/JsonParser.h` | `libs/issueskit/include/issueskit/JsonParser.h` |
| `kit/include/issueskit/JsonValue.h` | `libs/issueskit/include/issueskit/JsonValue.h` |
| `kit/include/issueskit/StringUtils.h` | `libs/issueskit/include/issueskit/StringUtils.h` |
| `kit/include/issueskit/Uuid.h` | `libs/issueskit/include/issueskit/Uuid.h` |
| `kit/src/IssueDate.cpp` | `libs/issueskit/src/IssueDate.cpp` |
| `kit/src/IssueEnums.cpp` | `libs/issueskit/src/IssueEnums.cpp` |
| `kit/src/IssueModel.cpp` | `libs/issueskit/src/IssueModel.cpp` |
| `kit/src/IssuesError.cpp` | `libs/issueskit/src/IssuesError.cpp` |
| `kit/src/IssuesJsonCoder.cpp` | `libs/issueskit/src/IssuesJsonCoder.cpp` |
| `kit/src/JsonParser.cpp` | `libs/issueskit/src/JsonParser.cpp` |
| `kit/src/JsonValue.cpp` | `libs/issueskit/src/JsonValue.cpp` |
| `kit/src/StringUtils.cpp` | `libs/issueskit/src/StringUtils.cpp` |
| `kit/src/Uuid.cpp` | `libs/issueskit/src/Uuid.cpp` |
| `haiku/LICENSE` | `apps/Haiku/LICENSE` |
| `haiku/src/ui/AppMessages.h` | `apps/Haiku/src/ui/AppMessages.h` |
| `haiku/src/ui/IssueDetailPane.cpp` | `apps/Haiku/src/ui/IssueDetailPane.cpp` |
| `haiku/src/ui/IssueDetailPane.h` | `apps/Haiku/src/ui/IssueDetailPane.h` |
| `haiku/src/ui/IssueDetailView.cpp` | `apps/Haiku/src/ui/IssueDetailView.cpp` |
| `haiku/src/ui/IssueDetailView.h` | `apps/Haiku/src/ui/IssueDetailView.h` |
| `haiku/src/ui/IssueEditWindow.cpp` | `apps/Haiku/src/ui/IssueEditWindow.cpp` |
| `haiku/src/ui/IssueEditWindow.h` | `apps/Haiku/src/ui/IssueEditWindow.h` |
| `haiku/src/ui/IssueListItem.cpp` | `apps/Haiku/src/ui/IssueListItem.cpp` |
| `haiku/src/ui/IssueListItem.h` | `apps/Haiku/src/ui/IssueListItem.h` |
| `haiku/src/ui/IssuePresentation.cpp` | `apps/Haiku/src/ui/IssuePresentation.cpp` |
| `haiku/src/ui/IssuePresentation.h` | `apps/Haiku/src/ui/IssuePresentation.h` |

`kit/` stands for I Have Issues' `libs/issueskit/` and `haiku/` for its `apps/Haiku/`; below them the layout is I Have Issues'. Not copied: of the kit, `GitHubSyncService`, `HttpClient.h` and `TokenStore` (GitHub sync, which the Haiku application leaves out as well), `IssuesMarkdown` and `LegacyMarkdownImporter` (Markdown export and import, which only the application window uses), the kit's `README.md`, `check-portable.sh` and tests; of the Haiku application its `MainWindow` (the document window, whose list and detail wiring was ported into HiLo's plugin instead, see below), `IHaveIssuesApp`, `ProjectSettingsWindow`, `ClaudeSkill`, the Help and Feedback windows, `FeedbackMessage`, the icons, `IHaveIssues.rdef`, `Makefile`, `README.md` and the packaging; and the Apple, Windows, GNOME, KDE and Android applications, `NOTICE`, `Docs/` and `Media/`.

The copied sources all start with I Have Issues' own header comment, so no provenance line was added to them.

## Derived files outside this directory

| HiLo | Derived from |
|---|---|
| `src/plugins/issues/IssuesEditorView.cpp` and `.h` | The list and detail wiring of `apps/Haiku/src/ui/MainWindow.cpp` (`_BuildLayout`, `_EmptyList`, `_RebuildList`, `_SelectionChanged`, `_SelectedIssue`, `_AddIssue`, `_EditIssue`, `_DeleteIssue`, `_ApplyIssue`, `_HandleIssueEdited`, `_IssueFromMessage`, `_HandleTextEdited`, `_HandleStatusChange`, `_ShowError`, and the reading part of `_ReadFile`), moved from a `BWindow` into an editor plugin view, with B_TRANSLATE strings and HiLo's atomic save. The window's menus, Save As, Markdown export and import, file watching and reload, project settings, feedback and its count of open dialogs were not ported. It is under the MIT licence of I Have Issues' Haiku source (`haiku/LICENSE`, Part A) and starts with a provenance comment instead of HiLo's MIT header, as the ported Markedly tests do. |
| `tests/IssuesKitTest.cpp` and `.h` | New, HiLo's own: round-trips `HaikuCode.issues` through the kit. |

## Build notes

The kit is included as `<issueskit/X.h>` (`kit/include` is on both the local and the system include paths, as Markedly's kit is) and the Haiku views as `"IssueDetailPane.h"` (`haiku/src/ui` on the local include path). makefile-engine names objects after the source's basename; none of the copied sources shares a basename with any other source in HiLo (checked against every file in the tree). The vendored `AppMessages.h` declares the identifiers `kMsgSave`, `kMsgCancel`, `kMsgIssueSelected`, `kMsgShowHelp`, `kMsgWindowClosed` and `kApplicationSignature`, which HiLo's `src/app/Messages.h` and `src/app/App.h` declare too, so no translation unit may include both; only the vendored views and `IssuesEditorView.cpp` include it. Of its `what` values only `'save'` (`kMsgSaveDocument`) equals one of HiLo's (`kMsgSave`); none of the copied views sends it.

## Local edits

None. Any future edit to a file in this directory must be listed here.
