/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_AREA_VIEW_H
#define EDITOR_AREA_VIEW_H


#include <GroupView.h>


struct entry_ref;
class BCardView;
class BTabView;
class DocumentView;
class FindBar;


// The editor area: one tab per open document, the shared find bar above
// them, and a placeholder while nothing is open.
class EditorAreaView : public BGroupView {
public:
								EditorAreaView();

			status_t			OpenFile(const entry_ref& ref);
									// Selects the tab of the file, opening
									// it in a new tab if needed.
			DocumentView*		CurrentDocument() const;
			int32				CountDocuments() const;
			DocumentView*		DocumentAt(int32 index) const;
			void				CloseDocument(DocumentView* document);
									// Closes without saving.
			bool				AnyModified() const;
			void				SelectAdjacentDocument(int32 direction);
									// +1 is the next tab, -1 the previous
									// one; wraps around.
			void				UpdateTabLabels();

			const char*			CurrentPath() const;
									// Of the current document; NULL when
									// none is open.
			void				GoToLine(int32 line);
			void				ClearAnnotations();

			void				ShowFindBar(const char* initialText);
									// NULL uses the editor selection.
			void				HideFindBar();
			void				FindNext();
			void				FindPrevious();
			void				FindTextChanged();
			void				UseSelectionForFind();

private:
			int32				_IndexOf(const char* path) const;
			void				_UpdateCard();
			bool				_SingleLineSelection(BString& text) const;
			void				_Find(bool forward);

			BCardView*			fCardView;
			BTabView*			fTabView;
			FindBar*			fFindBar;
			bool				fFindBarVisible;
};


#endif	// EDITOR_AREA_VIEW_H
