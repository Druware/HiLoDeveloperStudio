# Plan: a GUI view designer

Written 2026-11-30. A design for review; nothing in it is implemented and nothing was run on Haiku. The goal is a designer inside HiLo that lays out a `BView` hierarchy with the mouse and produces the C++ that builds it. `docs/roadmap.md` does not mention a designer (the closest items are the editor plugins and the Markdown and JSON previews), so this is a new line of work, sized as a long-term project.

## Recommendation in one paragraph

Do not parse arbitrary C++. Make a small declarative file (`Foo.hlview`, JSON) the source of truth, generate C++ from it the way Qt's `.ui` and `uic` do, keep the generated code in files the user never edits, and show a live preview by instantiating real Haiku views from the model in the IDE's own process. Treat "reading C++" as a separate, best-effort importer for a small subset (`BLayoutBuilder` chains and plain constructors), used to adopt existing code, not to round-trip. The designer is an editor plugin.

## What exists in the repository today

- No C++ parser. A search of `src/` for tokenizer, lexer, highlight and scintilla finds only the display-oriented highlighter: `SyntaxHighlighter` (`src/core/SyntaxHighlighter.h:84`) is a line-based scanner that returns `Token{offset, length, TokenKind}` with kinds `Keyword`, `Type`, `Preprocessor`, `Comment`, `String`, `Number` and others (`SyntaxHighlighter.h:35-56`). It knows comments, strings and raw strings, so an importer can use it to skip them, but it has no notion of expressions, nesting or argument lists. `SymbolScanner` (`src/core/SymbolScanner.h`) builds an outline of functions, classes and macros on top of it and is equally shallow. There is no Scintilla; the editor is a `BTextView` (`src/ui/SourceTextView.cpp:341` runs the highlighter).
- `Json` can carry the model. `JsonValue` (`src/core/Json.h:27`) has object builders, `Set()` and `Append()`, keeps member order, and `ParseJson()` (`Json.h:164`) reports a line and column on failure and records the offset of every value. `Serialize()` (`Json.h:117`) writes compact JSON with no whitespace, which is wrong for a file that people diff and commit: the designer needs a pretty-printing writer (a small addition next to `Serialize()`, or a writer in the new core class). Everything else the model needs is there. `JsonOutline` and `JsonPreviewView` already show JSON structure, which may be reusable for the inspector's raw view.
- `BLayoutBuilder` is used throughout the IDE (for example `src/ui/EditorAreaView.cpp:230-236` uses `Group<>` and `Cards<>`; `FindNavigatorView.cpp:229`, `IssuesNavigatorView.cpp:33`), so the preview interpreter and the generator can be checked against real, working layout code in the repository.
- The plugin interface fits. `EditorPluginView` (`src/ui/EditorPlugin.h`) takes `OpenFile()`, `Label()`, `Path()`, `IsDirty()` and a save hook; `EditorPlugin` entries are matched by extension or MIME type, and the registry is `kEditorPlugins` in `src/plugins/EditorPlugins.cpp:15` (today one entry, the I Have Issues editor; the PatchWork view is shown by a command, not by file type). `docs/editor-plugins.md` "Adding a plugin" lists the steps. A plugin tab does not get the find bar, Go to Line or the Inspector (see "The host" there), which is acceptable for a designer.
- Localization: `B_TRANSLATE` with a context string, and `locales/en.catkeys` and `locales/de.catkeys` checked by `tests/CatkeysTest.cpp`. Generated code that calls `B_TRANSLATE` produces catkeys through the same tooling the IDE's own sources use.
- Tests: CppUnit, one `XxxTest.h/.cpp` pair per core area with a `suite()` (see `tests/JsonTest.h`), gathered by `tests/HiLoTests.cpp` and run with `make -f Makefile.host test` on the host. Fixtures live in `tests/fixtures`. The core must compile off Haiku, so the model, the JSON file and the code generator belong in `src/core/` with no Haiku headers; the preview interpreter and the editor belong in `src/ui/` or `src/plugins/viewdesigner/` and are only syntax-checked on the host (`make -f Makefile.host syntax-check`).
- Build integration: `docs/dependencies-plan.md` (phase 1 is in the working tree) adds target dependencies and an ordered build in `BuildPlanner`. A generate step could later hang off the same mechanism; it is not needed for v1.

## Design

### 1. The `.hlview` file is the source of truth

A JSON document, versioned, a tree of nodes:

```json
{
  "format": 1,
  "class": "ConnectView",
  "base": "BView",
  "root": {
    "type": "Group", "orientation": "vertical", "spacing": "default",
    "insets": [10, 10, 10, 10],
    "children": [
      {"type": "TextControl", "name": "fHost", "label": "Host:", "text": ""},
      {"type": "CheckBox", "name": "fRemember", "label": "Remember", "message": "kMsgRemember"},
      {"type": "Glue"},
      {"type": "Button", "name": "fConnect", "label": "Connect", "message": "kMsgConnect"}
    ]
  }
}
```

Each node has a `type` (one of the control list below), a `name` (the member pointer's name; absent for anonymous nodes such as glue and spacers), type-specific properties, layout properties for its parent (weight, alignment, min/max size, grid cell and span) and `children` where the type is a container. Strings are stored untranslated and are wrapped in `B_TRANSLATE` on output. Unknown keys are preserved on load and written back, so a newer file survives an older IDE the same way `ProjectFile` handles unknown keys (`docs/project-file-format.md`).

The model class (`ViewModel`, `src/core/`) and its file code (`ViewModelFile`) follow the pattern of `Project` and `ProjectFile`: a plain struct tree, a reader returning errors with line and column, a writer producing a canonical order so that save-load-save is byte-stable.

### 2. Code generation

`ViewCodeGenerator` (core, no Haiku headers) turns a model into two or three text outputs. Two shapes are possible (see "Open questions"); the recommendation is a generated **function plus a generated header of names**, because it leaves class design to the user:

```cpp
// ConnectView.Layout.h  -- generated by HiLo from ConnectView.hlview; do not edit
struct ConnectViewControls {
	BTextControl*	fHost;
	BCheckBox*		fRemember;
	BButton*		fConnect;
};
enum { kMsgRemember = 'cvRm', kMsgConnect = 'cvCn' };
void BuildConnectViewLayout(BView* parent, ConnectViewControls& controls);
```

```cpp
// ConnectView.Layout.cpp  -- generated
void
BuildConnectViewLayout(BView* parent, ConnectViewControls& controls)
{
	controls.fHost = new BTextControl("fHost", B_TRANSLATE("Host:"), "", NULL);
	...
	BLayoutBuilder::Group<>(parent, B_VERTICAL)
		.SetInsets(10, 10, 10, 10)
		.Add(controls.fHost)
		.Add(controls.fRemember)
		.AddGlue()
		.Add(controls.fConnect);
}
```

The user's own `ConnectView` (a hand-written file) owns a `ConnectViewControls`, calls the function in its constructor, and sets targets or reads text through the pointers. The generated files carry a header comment saying they are overwritten, are written with `WriteFileAtomically()` (`src/app/AtomicFile.h`), and are only rewritten when the text changed, so timestamps and `make` stay quiet. Message codes are four-character constants derived from the class and control names, collision-checked within the file and overridable per node; a project-wide collision with `src/app/Messages.h`-style constants is the user's to resolve (the same warning `docs/editor-plugins.md` gives plugins).

Generated code is held to a readability bar by golden tests: one tree level per indent, one statement per control, no macros, no helper templates, so that a user who opens the file understands it.

### 3. Importing C++ (a recovery path and an adoption path, not the main loop)

Two importers, both in core, both returning a model plus a list of things not understood (line, text, reason):

1. **Own output.** The generated function is wrapped in marker comments carrying the model's JSON, or at least its hash. Recovery from a lost `.hlview` is then a read of the marker block. This one is exact.
2. **A subset of hand-written C++.** The target is code of the shape this repository already uses: `BLayoutBuilder::Group/Grid/Split/Cards` chains with `.Add(...)`, `.AddGlue()`, `.SetInsets()`, `.AddGroup()` nesting, and constructors of the form `new BButton(name, label, new BMessage(code))`. The importer tokenizes with a small purpose-built scanner (it may borrow comment and string skipping from `SyntaxHighlighter`, which already finds them) and matches a recursive grammar for those few forms. Anything else, such as a loop that adds controls, a call to a helper, a conditional, or a view subclass it has not seen, becomes a labeled placeholder node plus a report entry. No attempt is made to evaluate or preserve the user's surrounding code; the result is a new `.hlview` and the user's old function is left alone.

A general C++ parser is explicitly out of scope: it would be larger than the rest of the designer combined, and round-tripping hand-edited C++ cannot be made reliable in any case.

### 4. Target API

Modern Haiku layout only: `BGroupLayout`, `BGridLayout`, `BSplitView`, `BCardLayout`, layout items, glue and spacers, insets, weights and alignments, via `BLayoutBuilder`. No absolute frames in v1. The model is therefore a tree with a fixed set of container types, and the editor is a tree plus a property inspector, not a canvas that stores coordinates.

### 5. Live preview

The IDE runs on Haiku, so a preview window can build real views from the model with an interpreter of the tree (one function per node type that does what the generated code does). No compile step, so edits show in the next frame. This interpreter and the generator are two implementations of one meaning; a test that builds both from the same model and compares the resulting view tree (class names, labels, layout item order and `ExplicitMinSize()` values) is how they are kept in step, and it can only run on Haiku. Custom view classes the IDE does not link (user's own `BView` subclasses) appear as a labeled placeholder box with the node's name and its min/max size, since there is no way to instantiate them without compiling. Isolation: the preview lives in the IDE process; a bad property (a zero-sized split, a cyclic card) could in principle misbehave. The interpreter validates the model first and refuses to build anything that fails validation; a second process is the fallback if crashes appear in practice (see risks).

### 6. Integration

- The designer is an editor plugin, `src/plugins/viewdesigner/ViewDesignerEditorView`, registered in `kEditorPlugins` for the extension `.hlview` (and a MIME type of its own, installed like the project file type). `IsDirty()` and the save hook write the `.hlview`; saving also runs the generator and writes the generated files next to it. A file that does not parse returns `B_BAD_DATA` from `OpenFile()` and opens as JSON text, which the host already supports.
- Generated files are committed to the repository, so no build-system change is needed in v1: the generated `.cpp` is an ordinary source in the project's target, built by the existing Makefile generator.
- Later, optional: a `BuildPlanner` step that regenerates stale outputs before building (the ordering machinery from `docs/dependencies-plan.md` is the natural place), so that a changed `.hlview` edited outside the IDE does not build stale code.
- Strings use `B_TRANSLATE` with the class name as the context, so the project's own catkeys tooling extracts them; HiLo does not generate or edit the project's catkeys in v1.

### 7. Control coverage for v1

`BStringView`, `BButton`, `BCheckBox`, `BRadioButton`, `BTextControl`, `BTextView` (wrapped in a `BScrollView`), `BListView` and `BOutlineListView` (in a `BScrollView`, items not designed), `BMenuField` and `BPopUpMenu` (menu items as a flat list), `BSlider`, `BStatusBar`, `BColorControl`, `BBox`, `BTabView`, `BSeparatorView`. Containers: Group, Grid, Split, Cards. Menus (`BMenuBar` and nested menus) come in M4.

## Milestones

| Milestone | Work | Exit check | Size (one developer) |
|---|---|---|---|
| M0 Model and generator | `ViewModel`, `ViewModelFile` (pretty-printing JSON writer, canonical order, unknown-key preservation), `ViewCodeGenerator`, validation (unique names, container rules, message-code collisions), all in `src/core/` with no Haiku headers | `ViewModelTest` and `ViewCodeGeneratorTest` in the existing CppUnit style: load-save-load is byte-identical; generated output equals golden files in `tests/fixtures/viewdesigner/` for every control type and every container; invalid models are refused with a line and column; `make -f Makefile.host test` passes. Plus one manual check that a golden `.cpp` compiles on Haiku (add it to `examples/`) | 1.5 to 2 weeks |
| M1 Editor and preview | Plugin tab with tree view and property inspector, add, remove, move and reorder nodes, undo and redo, preview window from the interpreter | Plugin syntax-checks against the Haiku headers; on Haiku a saved `.hlview` of every control type previews, and the preview's view tree matches the compiled golden code (the comparison test above); Save writes the generated files and a second Save writes nothing | 3 to 4 weeks |
| M2 Messages and localization | Message and target wiring (code constants, per-control message, target as member), `B_TRANSLATE` contexts, generated message-constants header | Golden tests extended; a generated example builds and its buttons post the right `what` (checked on Haiku with the example app); `CatkeysTest`-style check that the example's strings are extractable | 1 to 1.5 weeks |
| M3 C++ importer | Marker-block reader (exact) and the subset importer with a "not understood" report | Importer tests: every golden `.cpp` from M0 imports back to its model (the generator and the importer agree); the IDE's own `FindNavigatorView.cpp` and `IssuesNavigatorView.cpp` layouts import with a non-empty report and no crash; fuzz-style test on truncated input returns an error, never loops | 2 to 3 weeks |
| M4 Menus and polish | `BMenuBar`, drag-and-drop palette, alignment, weight and inset editing by handle, keyboard shortcuts in the editor | Manual checklist on Haiku (drag each palette item; a menu bar example builds); unit tests for the menu model and generator | 3 to 4 weeks |

Total: roughly 11 to 15 weeks of focused work, with the model and generator (M0) already a usable command-line-style feature even if the editor is never built.

## Risks

- **Haiku layout quirks.** Weights, `SetExplicitMinSize` against layout min sizes, `BScrollView` and `BTabView` sizing, `BSplitView` collapsibility and `BCardLayout` visibility behave in ways the model cannot get right by reading docs. The mitigation is the M1 comparison test, and sticking to the builder calls the IDE itself uses.
- **Preview and generator drifting apart.** Two implementations of the same semantics. Mitigation: one table of node types in the model that drives both; the comparison test on Haiku; a documented rule that a new control is not done until both exist.
- **Preview isolation.** An in-process preview can bring the IDE down with a layout bug (`BLayout` asserts on some inconsistent states). Mitigation: validate first; keep the interpreter free of user code; if crashes occur in practice, run the preview as a helper process (the IDE already runs processes through `ProcessRunner`), at the cost of a message protocol.
- **Generated code that is unreadable.** Users will read it, grep it and debug it. Mitigation: golden files reviewed as code, no cleverness, one statement per control.
- **Users editing generated files.** They will, despite the header. Mitigation: the header comment, a content hash in a marker line, and a refusal (with a prompt) when the hash does not match on regenerate, so an edit is never silently overwritten. The importer (M3) is the way to bring such an edit back into the model.
- **Scope creep toward a general C++ parser.** Hold the subset line (section 3); anything beyond it is a report entry.

## Alternatives considered

- **Parse and edit arbitrary C++ (Xcode and Visual Studio's old model).** Rejected. It needs a real C++ front end (templates, macros, includes), the round trip must preserve comments and formatting, and any hand-written control flow breaks it. The repository has no tokenizer beyond the display highlighter. Even large IDEs got this wrong for decades.
- **Generated code the user may edit (marker regions inside their own class).** Rejected as the default: regions get edited anyway, and a merge of two hands on one function is the failure the separate-file model avoids. It is, however, the most natural for existing code and could be offered at M4 as an opt-in output mode.
- **Interpret the `.hlview` at run time in the user's application (no generated code).** Attractive (no generator, one implementation), but it adds a runtime library and a data file to every app and makes the layout invisible to the compiler and debugger. Possible as an optional mode later, since the preview interpreter already exists; not v1.
- **Reuse the Haiku `Deskbar`-era `BWindow`/`BView` archive format (`BArchivable`) as the file.** Binary, not diffable, and does not map to the builder calls. Rejected.
- **Absolute-frame layout.** Rejected for v1 by the brief; it also fails Haiku's own guidance (font-sensitive and locale-sensitive sizes), so it should stay out unless a legacy-app need appears.
- **Pretty JSON versus the project file's line format.** `docs/project-file-format.md` uses a line-oriented text format for `.hiloproj`, and the same would diff well here. JSON was chosen because `Json.cpp` exists and the tree is nested; the cost is the pretty-printing writer noted above. If that writer proves awkward, a layout-per-line text format is the fallback.

## Open questions for the owner

1. One generated function with a controls struct (as sketched), or a generated base class that the user's view derives from? The base class gives nicer member names (`fHost` as a real member) and `MessageReceived` stubs; the function is simpler to generate and has no inheritance contract. Recommendation: function first, a base-class output as an option later.
2. File extension: `.hlview` or something shorter or more familiar (`.view`, `.hiloview`)? It needs a MIME type and an icon, like `.hiloproj` has (`docs/architecture.md`, "Project file type and icon").
3. Commit the generated files (recommended: no build change, builds on machines without HiLo) or generate during the build? The second needs the HiLo generator on the build machine, or a standalone command-line tool.
4. Should the generator also emit the localization catkeys entries, or leave extraction to the project's existing tooling?
5. Is a pretty-printing writer in `Json.cpp` acceptable, or should the designer keep its own writer so `Json.h` stays unchanged?
6. How much of the user's own class does the designer own: only the layout function, or also stubs for `MessageReceived` and `AttachedToWindow`?
7. Is the in-process preview acceptable at first, given the crash risk, or should it be a helper process from the start?
