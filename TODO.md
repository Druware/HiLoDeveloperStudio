# HiLo Developer Studio to-do list

What is left after 1.0.7-alpha (2026-11-08). The longer record of what is
done and verified is in `docs/roadmap.md`; this list is the work that is
planned next, roughly in order of value for its cost.

## Deferred projects

### Editor colour themes, importable (medium)

Colours for the editor in Settings > Editor, and themes that can be
imported and exported.

- `SyntaxTheme` is static functions over two fixed palettes, light and
  dark, chosen by the document background. A theme model is needed first:
  a colour for each token kind, the current line, the column marker, the
  gutter, the annotations, the diff tints and the change bars.
- A colour section in Settings > Editor, with a preview, built on that
  model; the defaults are today's two palettes.
- A theme file format (in the style of the key map files: one
  `name = #rrggbb` line per colour) with Import... and Export..., and a
  few themes to start from.
- Open tabs keep their old colours after a live change of the system
  colours today; applying a theme would fix that on the way, as
  `SourceTextView::ApplyEditorFont()` does for the font.

### Code folding (high cost; off by default)

The editor is a stock `BTextView`, which cannot hide lines. Folding needs
the hidden text kept outside the view and a mapping between the lines of
the file and those of the view, which the gutter, breakpoints, annotations,
change bars, Find, the jump bar, go-to-line from the navigators and the
Changes view all depend on. Several days and a risk to the editor; to be
planned on its own, or together with a decision on the editor engine (an
own view or a Scintilla port, an open decision in `docs/roadmap.md`).

## Open points of the 1.0.7-alpha work

### To try by hand on Haiku

None of the 1.0.7-alpha features was tried by hand in the running IDE; the
unit tests and, for the debugger, the gdb integration test cover them.

- Settings window: switching sections, a font change reaching open tabs and
  the gutter, the column marker and the current-line highlight, the Chat
  section's Add..., Edit... and Remove Key.
- Conditional breakpoints: the gutter's context menu, the navigator's
  context menu and double-click, a condition following its line when lines
  are inserted above it, a live change during a session.
- Watches: adding before and during a session, expansion, a watch that
  cannot be evaluated, removal while stopped, the watches coming back with
  the project.
- Large values: the "Show 100 more" row in Variables and Watches.
- Key bindings: each preset (F5, F10 and F9 with Visual Studio's), recording
  a binding another command has, Import and Export, function keys still
  reaching programs in the Terminal tab, a change reaching every window.

### Known limitations to fix

- Function-key bindings do not show in the menus: `BMenuItem` displays
  Command shortcuts only. A menu item that draws its own shortcut text
  would fix it.
- Haiku matches shortcuts on the shifted character, so a binding with Shift
  and a key other than a letter (Shift+Cmd+], Shift+Cmd+[) may not fire.
  Check on screen; if it does not, record the shifted character instead, or
  refuse such bindings.
- The Variables and Watches panes are emptied and refilled at every stop;
  `BOutlineListView` gets slow beyond a few thousand rows (10,000 rows take
  about 0.7 s), which "Show 100 more" can reach. Update the rows in place.
- The gutter draws a conditional breakpoint like any other; the editor would
  need to know which lines have conditions to mark them.
- A live condition change, and deleting a breakpoint, during a session do
  not reach a breakpoint that gdb moved to another line than the one asked
  for.
- Members of a local cannot be added to the watches from the Variables
  pane (only locals); `-var-info-path-expression` would give their
  expressions.
- `DebuggerIntegrationTest/ProgramSeesSchemeSettings` timed out once in gdb
  ("setpgrp failed in child") and passed every time after; seen before
  1.0.7-alpha as well.

### Release follow-ups

- Not run for 1.0.7-alpha: `make -f Makefile.host test` and `syntax-check`
  on the Mac, and the package smoke test (step 10 of `docs/releasing.md`).
- The recipe's `CHECKSUM_SHA256` for the tag's source archive (step 12 of
  `docs/releasing.md`).
- The recipe and the docs still name the repository `Druware/HaikuCode`;
  it is `Druware/HiLoDeveloperStudio` now.

