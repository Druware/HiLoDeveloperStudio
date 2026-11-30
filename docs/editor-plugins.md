# Editor plugins

An editor plugin shows a file in an editor tab with its own view instead of the text editor. The first one is the I Have Issues plugin, which opens `.issues` documents in the issue list and detail pane of I Have Issues; the next one planned is a Patchwork comparison view. This note describes the interface, the registry, how to add a plugin and how a comparison plugin would fit. Written 2026-11-30; nothing here was run on Haiku (see "Status").

## The interface

`src/ui/EditorPlugin.h` has two parts.

`EditorPluginView` is a `BGroupView` that a plugin subclasses; the editor tab owns it, as it owns a `DocumentView`. The host knows a plugin only through these virtuals:

| Member | Required | Meaning |
|---|---|---|
| `OpenFile(const entry_ref&)` | yes | The entry point for a file the plugin handles, opened from File > Open, a navigator or the command line. The view is already in its tab. An error makes the host close the tab and open the file as text instead, so a plugin should return `B_BAD_DATA` for content it cannot show; the user can then read and repair it. |
| `Label()` | yes | The tab label, without the modified bullet, which the host adds. |
| `Path()` | no, default `NULL` | The one file the tab shows, so that opening that file again selects the tab instead of opening a second one. `NULL` means the tab shows no single file and is never matched by path. |
| `IsDirty()` | no, default `false` | Unsaved changes. The host puts the bullet in the tab label, enables Save and Save All, and saves the view before Close File, before a build, when the project closes and when the window quits. |
| `Save()` | no, default saves nothing | Called only while dirty. `B_OK` when saved, `B_CANCELED` when the user cancelled (the tab then stays open), any other error is logged to the console as for a document. A plugin that writes a file uses `WriteFileAtomically()` from `src/app/AtomicFile.h`, as `DocumentView::Save()` does. |
| `DirtyChanged()` | protected helper | A plugin calls it when `IsDirty()` changes; it posts `kMsgDocumentModified` to the window, which updates the tab labels, as a document does. |

`EditorPlugin` is the registry entry: a name, a `NULL`-terminated list of extensions (with the dot, matched ignoring case), a `NULL`-terminated list of MIME types (matched ignoring case), and a `create` function that returns a new view. `EditorPluginFor(const entry_ref&)` returns the first registered plugin that handles a file by its extension, else by the MIME type in its `BEOS:TYPE` attribute, or `NULL`.

## The host

`EditorAreaView::OpenFile()` asks `EditorPluginFor()` first. A file opened read-only (such as the user guide) never goes to a plugin. Otherwise, when a plugin handles the file, its view is created, added in a tab and given the file; when that fails the tab is removed and the file opens as text. `EditorAreaView` has `CurrentPluginView()`, `CountPluginViews()`, `PluginViewAt()` and `ClosePluginView()` beside the document accessors, counts plugin views in `AnyModified()` and labels their tabs in `UpdateTabLabels()`. `MainWindow` saves a plugin view with `_SavePluginView()` for Save, Save All (so also before a build and at quit), Close File and the tab's close box, and when the project closes. Nothing in the host names a particular plugin; `ProjectEditorView` is not a plugin and keeps its own tab.

What a plugin tab does not get from the host: the find bar, Go to Line, the symbols menu, breakpoints, the Inspector, the Changes view and the check for changes on disk all belong to `DocumentView`, and the chat's change proposals and navigators that jump to a line look for a `DocumentView` only. A plugin that needs one of these has to provide it, or the interface grows a member for it when a second plugin needs the same thing.

## The registry

The plugins are compiled in. `src/plugins/EditorPlugins.cpp` lists them in `kEditorPlugins`, in the order they are asked; the first that matches wins. HiLo does not load add-ons at run time anywhere. Should plugins ever need to ship separately, the upgrade path is Haiku's `load_add_on()` on the images in an add-ons directory, each exporting an `EditorPlugin` by a known symbol name with `get_image_symbol()`, appended to the same list; the interface would then need a version field, and the views would have to be built against the same C++ ABI as HiLo.

## Adding a plugin

1. Put the plugin's own sources in `src/plugins/<name>/`, and vendored code it builds on in `third_party/<name>/` with a `PROVENANCE.md`, as `third_party/ihaveissues` and `third_party/markedly` have.
2. Subclass `EditorPluginView`, implement `OpenFile()` and `Label()`, and the optional members the plugin needs. Define its `EditorPlugin` entry next to it and declare it `extern` in its header.
3. Add the entry to `kEditorPlugins` in `src/plugins/EditorPlugins.cpp`.
4. Add the sources to `SRCS` and the directory to `LOCAL_INCLUDE_PATHS` in `Makefile`, to the HiLo target and the groups of `HiLo.hiloproj`, and the directory to `kSourceDirectories` in `tests/DogfoodProjectTest.cpp`; `Makefile.host syntax-check` picks up `src/plugins/*/*.cpp` by itself. makefile-engine names objects after the source's basename, so no new source may share a basename with any other in the tree.
5. Strings go through `B_TRANSLATE` with the plugin's own context, and into `locales/en.catkeys` and `locales/de.catkeys` (the core tests check both and print the new fingerprint).
6. `what` constants of the plugin must not equal any in `src/app/Messages.h` that could reach the window: a message a view does not handle goes up to its parent views and the window.

## The I Have Issues plugin

`src/plugins/issues/IssuesEditorView` handles `.issues` and the MIME type `application/x-vnd.Druware-issues`. `OpenFile()` reads the file whole and decodes it with the vendored kit (`IssuesJsonCoder`); a file that does not decode opens as JSON text instead. The view then owns the model: the list (Open and Resolved), Add, Edit (the vendored modal `IssueEditWindow`), Delete, and the detail pane's notes, resolution, Resolve As and Reopen change it and mark the view dirty. `Save()` encodes the model and writes it with `WriteFileAtomically()`. Encoding is deterministic and diff-friendly (sorted keys, two-space indentation); `tests/IssuesKitTest` checks that the project's own `HaikuCode.issues` round-trips byte for byte. Keys the format does not know are dropped on save, as I Have Issues itself does. The plugin does not notice when the file changes on disk while it is open, and its Save then overwrites that change. There is no "View as text" toggle: a `.issues` file opened read-only, or one that does not decode, opens as JSON text (`.issues` files are JSON to the syntax highlighter and the JSON preview).

## A Patchwork comparison plugin

A comparison of two revisions of a file (or of two files) fits the same interface without changing it:

- It is read-only, so it keeps the defaults of `IsDirty()` and `Save()`; the host never offers to save it.
- It is opened on two inputs, which `OpenFile()` alone does not give it. Its entry point is its own: the host code that starts a comparison (for example a Compare command in the Source Control navigator) creates the view, gives it both inputs through the plugin's own method (two `entry_ref`s, or a path and two git revisions) and adds it in a tab. That needs one more `EditorAreaView` method, something like `ShowPluginView(EditorPluginView*)`, which adds a ready view in a tab, as `ShowProjectEditor()` does for the project editor. `OpenFile()` stays the entry point for a single file the plugin handles by extension, if any (a `.patch` or `.diff` file, say); a plugin that handles no file by extension has an empty extension list and is never returned by `EditorPluginFor()`.
- `Path()` returns `NULL`, or the path of the file compared, if opening that file again should select the comparison; `Label()` names both sides, such as `main.cpp (HEAD ↔ working copy)`.

None of this is built yet; `ShowPluginView()` is to be added with the first plugin that needs it.

## Status

The plugin interface, the registry, the host changes and the I Have Issues plugin pass `make -f Makefile.host syntax-check` against a Haiku header tree, and the kit round-trip passes in `make -f Makefile.host test` on macOS. They have not been built with makefile-engine or run on Haiku.
