# Provenance of third_party/patchwork

This directory holds a vendored copy of part of **PatchWork**, the user's own FileMerge-style compare-and-merge tool for Haiku by Druware: its diff model `DiffModel` (pure C++17, no Be API: runs `diff`, parses its normal output into hunks, builds the merge for each difference's choice, maps lines between the sides) and `RunProcess` (runs a program with fork/execvp, never through a shell, with stdout and stderr drained together). HiLo uses them for its PatchWork comparison plugin, `src/plugins/patchwork/CompareEditorView.{h,cpp}`, which shows a comparison of two files in an editor tab (File > Compare Files, and Compare with HEAD in the Source Control navigator), and for File > Apply Patch (see `docs/editor-plugins.md`). It is kept as close to the original as possible so that it can be synced with PatchWork later: file names, API names and coding style are PatchWork's, not HiLo's, and HiLo's coding guidelines do not apply here.

## Origin

| | |
|---|---|
| Repository | `/Users/arsatori/Sources/repos/Druware/PatchWork` (local checkout) |
| Commit | `841cef5` (`841cef52d5c7bb4da559787c9f0add5a4fd5e15c`, "Save merges and patches atomically via temp file and rename", 2026-11-14); `git status` showed no uncommitted changes anywhere in the checkout when the files were copied |
| Date copied | 2026-11-30 |

## Licence

MIT, Copyright (c) 2026 Druware; `LICENSE` is a byte-for-byte copy of the repository's `LICENSE`. It is PatchWork's own grant, separate from HiLo's (MIT as well). PatchWork uses no third-party code.

## Copied files

Paths on the left are relative to this directory, on the right relative to the PatchWork repository. Every file is a byte-for-byte copy of the file at the commit above (checked with `cmp`).

| Here | In PatchWork |
|---|---|
| `LICENSE` | `LICENSE` |
| `src/DiffModel.cpp` | `src/DiffModel.cpp` |
| `src/DiffModel.h` | `src/DiffModel.h` |
| `src/RunProcess.cpp` | `src/RunProcess.cpp` |
| `src/RunProcess.h` | `src/RunProcess.h` |

Not copied: `src/App.cpp` (the application: Tracker refs and argv, window count, Apply Patch, About), `src/CompareWindow.*` (the opener window), `src/MergeWindow.*` (the merge window, whose panes, gutter, merge pane, choices and Save Patch were ported into HiLo's plugin instead, see below), `src/AppMessages.h` (the application's message codes and `ShowAlert()`, used only by those), `PatchWork.rdef`, `Makefile`, `README.md`, `icon/`, `sample/`, `docs/` and `tests/test_hvif.py`. PatchWork's `tests/DiffModelTest.cpp` and `tests/RunProcessTest.cpp` were ported into HiLo's test harness (see below).

The copied sources have no header comment in PatchWork, and none was added, so that they stay byte-for-byte copies; this file is their provenance.

## Derived files outside this directory

| HiLo | Derived from |
|---|---|
| `src/plugins/patchwork/CompareEditorView.cpp` and `.h` | `src/MergeWindow.cpp` and `.h`: the `DiffTextView` and `GutterView` classes (in a `patchwork` namespace here, as HiLo has a `GutterView` class of its own), `Tint`, `LineTop`, `ScrollClamped`, `ScrollToLine`, `Join`, `PaneScrolled`, `_Select`, `_SetChoice`, `_Regenerate`, `_UpdateStatus`, `_MergeText` and `_SavePatch`, moved from a `BWindow` into an editor plugin view, with B_TRANSLATE strings. Changes: messages are posted to the view instead of the window; Next and Previous Difference and Save Patch are buttons beside the Actions pop-up, as the tab has no menu bar (no Alt+arrow shortcuts); Save is Save Merge without its panel, writing the right file with HiLo's `WriteFileAtomically()`; a `MergeTextView` reports edits so that the tab shows the modified bullet; Save Patch labels a comparison with HEAD `a/<path>` and `b/<path>` (diff's `--label`) instead of the temporary file's name, and writes with `WriteFileAtomically()`. The menus, the close prompt (HiLo's window asks), the Compare window and the save panel of Save Merge were not ported. Under PatchWork's MIT licence; it starts with a provenance comment instead of HiLo's MIT header. |
| `src/ui/MainWindow.cpp` (`_ApplyPatch`) | `src/App.cpp`'s Apply Patch: a patch file, then the file to patch, `patch -N target patchfile`; patch's output goes to HiLo's console instead of an alert, a file open with unsaved changes is refused first, and open files are reloaded afterwards. |
| `src/core/CompareCommands.cpp` and `.h` | New, HiLo's own: the argument vectors of Save Patch (`diff -u` with optional `--label`s) and Apply Patch, and the text of a file in HEAD written to a temporary file, all run with `RunProcess()`. |
| `tests/DiffModelTest.cpp`, `tests/RunProcessTest.cpp` and their `.h` | PatchWork's `tests/DiffModelTest.cpp` and `tests/RunProcessTest.cpp`: the same checks, with `assert()` turned into CppUnit assertions and the temporary directory below HiLo's test scratch directory. |
| `tests/CompareCommandsTest.cpp` and `.h` | New, HiLo's own. |

## Build notes

The model is included as `"DiffModel.h"` and `"RunProcess.h"` (`src` on the local include path; in `tests/Makefile` on `-I`). makefile-engine names objects after the source's basename; none of the copied or derived sources shares a basename with any other source in HiLo (checked against every file in the tree).

PatchWork's `AppMessages.h` has the same name as I Have Issues' `third_party/ihaveissues/haiku/src/ui/AppMessages.h`, and both directories would be quote-include paths. It is not vendored (nothing copied here includes it), so `"AppMessages.h"` still names only I Have Issues' file. The message codes of `MergeWindow.cpp` that the port keeps (`'slct'`, `'nxdf'`, `'pvdf'`, `'chos'`, `'dscr'`, `'svpt'`, `'pttg'`) are local to `CompareEditorView.cpp`, sent to the view only, and equal none in `src/app/Messages.h` or I Have Issues' `AppMessages.h`.

`DiffModel.h` declares `Choice`, `Hunk`, `Comparison`, `SplitLines()`, `ParseNormalDiff()`, `CompareFiles()`, `BuildMerge()` and `MapLine()` in the global namespace, and `RunProcess.h` `RunProcess()`. HiLo has a `HiLo::SplitLines()` and file-local `SplitLines()` functions, none global, so they do not clash; nothing else in the tree uses these names.

## Local edits

None. Any future edit to a file in this directory must be listed here.
