/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_AREA_VIEW_H
#define EDITOR_AREA_VIEW_H


#include <GroupView.h>

#include "MarkdownLayout.h"


struct entry_ref;
class BCardView;
class BTabView;
class DocumentView;
class EditorPluginView;
class FindBar;
class ProjectEditorView;


// The editor area: one tab per open document or editor plugin view (see
// EditorPlugin.h), at most one project editor tab, the shared find bar
// above them, and a placeholder while nothing is open.
class EditorAreaView : public BGroupView {
public:
								EditorAreaView();

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
									// Checks every open document for
									// changes on disk.

			status_t			OpenFile(const entry_ref& ref,
									bool readOnly = false);
									// Selects the tab of the file, opening
									// it in a new tab if needed; a tab that
									// is open already keeps its mode. A
									// file an editor plugin handles opens
									// in the plugin's view unless it is
									// read-only or the plugin fails.
			DocumentView*		CurrentDocument() const;
									// NULL while the project editor is
									// selected.
			int32				CountDocuments() const;
			DocumentView*		DocumentAt(int32 index) const;
									// Among the documents only.
			void				CloseDocument(DocumentView* document);
									// Closes without saving.
			bool				AnyModified() const;
									// A document or a plugin view has
									// unsaved changes.
			EditorPluginView*	CurrentPluginView() const;
									// NULL unless a plugin view is
									// selected.
			int32				CountPluginViews() const;
			EditorPluginView*	PluginViewAt(int32 index) const;
									// Among the plugin views only.
			void				ClosePluginView(EditorPluginView* view);
									// Closes without saving.
			void				ShowPluginView(EditorPluginView* view);
									// Adds a ready view, such as a
									// comparison that no single file
									// opens, in a new tab and selects it;
									// the tab owns it from then on.
			void				SelectAdjacentDocument(int32 direction);
									// +1 is the next tab, -1 the previous
									// one; wraps around.
			bool				SelectTab(int32 index);
									// As a click on the tab does; false
									// when there is no such tab.
			void				UpdateTabLabels();
									// Each document tab shows its file's
									// name, a plugin's tab its label,
									// after a bullet when modified.
			void				SetMarkdownPaneLayout(MarkdownLayout layout);
									// The layout of the Markdown documents
									// opened from now on.
			void				SetJsonPaneLayout(MarkdownLayout layout);
									// The layout of the JSON documents
									// opened from now on.

			void				ShowProjectEditor(ProjectEditorView* editor,
									const char* label);
									// Adds the tab if needed and selects it.
			ProjectEditorView*	ProjectEditor() const;
									// NULL while it has no tab.
			bool				IsProjectEditorSelected() const;
			void				CloseProjectEditor();
									// Removes its tab, which deletes it.
			bool				HasTabs() const;
									// A document or the project editor is
									// open.

			const char*			CurrentPath() const;
									// Of the current document; NULL when
									// none is open.
			void				GoToLine(int32 line);
									// In the current document; see
									// DocumentView::GoToLine().
			void				SelectRange(int32 line, int32 column,
									int32 length);
									// In the current document; see
									// DocumentView::SelectRange().
			DocumentView*		DocumentForPath(const char* path) const;
									// The open document of the absolute
									// path, or NULL. A path with "." or
									// ".." components is normalized
									// first.
			bool				SingleLineSelection(BString& text) const;
									// The selection of the current
									// document, when it is not empty and
									// has no newline.
			void				ClearAnnotations();
									// Of every document.

			void				ShowFindBar(const char* initialText);
									// NULL uses the editor selection. The
									// find bar and finding show the editor
									// of a document with a preview in
									// Preview Only.
			void				HideFindBar();
									// And gives the focus back to the
									// editor.
			void				FindNext();
			void				FindPrevious();
									// Both select the next match in the
									// current document, wrapping around,
									// and show "n of m" in the find bar.
			void				FindTextChanged();
									// Searches again from the selection's
									// start, as the user types.
			void				UseSelectionForFind();
									// The selection becomes the find text
									// when it is a single line.

private:
			int32				_IndexOf(const char* path) const;
									// The tab index of the document or
									// plugin view.
			void				_CloseTabOf(BView* view);
			void				_UpdateCard();
			void				_CheckDiskChanges(bool all);
			void				_Find(bool forward);

			BCardView*			fCardView;
			BTabView*			fTabView;
			ProjectEditorView*	fProjectEditor;
			FindBar*			fFindBar;
			bool				fFindBarVisible;
			MarkdownLayout		fMarkdownPaneLayout;
			MarkdownLayout		fJsonPaneLayout;
};


#endif	// EDITOR_AREA_VIEW_H
