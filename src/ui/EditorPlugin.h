/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_PLUGIN_H
#define EDITOR_PLUGIN_H


#include <GroupView.h>
#include <String.h>


struct entry_ref;


// The view of an editor plugin in an editor tab, which owns it. The host
// (EditorAreaView and MainWindow) knows a plugin only through this class:
// it opens a file with OpenFile(), labels the tab with Label(), and saves
// and closes it with IsDirty() and Save(). A plugin that shows something
// other than one writable file, such as a read-only view or a comparison
// of two revisions, keeps the defaults of Path(), IsDirty() and Save().
// See docs/editor-plugins.md.
class EditorPluginView : public BGroupView {
public:
								EditorPluginView(const char* name);
	virtual						~EditorPluginView();

	virtual	status_t			OpenFile(const entry_ref& ref) = 0;
									// For a file the plugin handles, opened
									// from File > Open or a navigator; the
									// view is already in its tab. On an
									// error the host closes the tab and
									// opens the file as text instead.
	virtual	const char*			Path() const;
									// The file shown, so that opening it
									// again selects this tab; NULL (the
									// default) for no single file.
	virtual	BString				Label() const = 0;
									// Of the tab, without the modified
									// bullet the host adds.
	virtual	bool				IsDirty() const;
									// False by default.
	virtual	status_t			Save();
									// Only called while dirty; B_CANCELED
									// when the user cancels. The default
									// saves nothing.

protected:
			void				DirtyChanged();
									// Tells the window, which updates the
									// tab label and the menus.
};


// A plugin as the registry lists it: the files it handles and how to make
// its view.
struct EditorPlugin {
	const char*			name;
	const char* const*	extensions;
							// With the dot, matched ignoring case, ending
							// with NULL; or NULL for none.
	const char* const*	mimeTypes;
							// Ending with NULL; or NULL for none.
	EditorPluginView*	(*create)();
};


const EditorPlugin*		EditorPluginFor(const entry_ref& ref);
							// The first registered plugin that handles the
							// file by its extension, else by its MIME
							// type; NULL when none does.


#endif	// EDITOR_PLUGIN_H
