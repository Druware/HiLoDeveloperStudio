/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DOCUMENT_VIEW_H
#define DOCUMENT_VIEW_H


#include <Entry.h>
#include <GroupView.h>
#include <Path.h>

#include <set>
#include <vector>

#include "MarkdownLayout.h"
#include "SourceTextView.h"
#include "SymbolScanner.h"


class BDirectory;
class BMenuField;
class BMessageRunner;
class BPopUpMenu;
class BSplitView;
class BStringView;
class MarkdownPreviewView;


// One open file in an editor tab: the jump bar (path and symbols), the
// gutter and the source text view. A Markdown document has no gutter, wraps
// its lines and shows its rendered preview beside the text in a split; its
// pane layout shows the text, the preview or both.
class DocumentView : public BGroupView {
public:
								DocumentView(bool markdown = false);
	virtual						~DocumentView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			status_t			OpenFile(const entry_ref& ref);
			status_t			Save();
			bool				IsModified() const;
			const char*			CurrentPath() const;
									// NULL until a file is open.
			const entry_ref&	Ref() const;
			void				GoToLine(int32 line);
									// Lines are numbered from 1; selects
									// the line without its newline.
			void				SelectRange(int32 line, int32 column,
									int32 length);
									// The column is a byte offset from 0
									// within the 1-based line; a length
									// of 0 places the caret.
			void				SetAnnotations(const std::vector<
									SourceTextView::Annotation>&
										annotations);
			void				ClearAnnotations();
			void				SetBreakpointLines(
									const std::set<int32>& lines);
			void				SetExecutionLine(int32 line);
									// 1-based; 0 for none.
			SourceTextView*		TextView() const;

			bool				HasPreview() const;
									// True for a Markdown document.
			void				SetPaneLayout(MarkdownLayout layout);
									// Does nothing without a preview.
			MarkdownLayout		PaneLayout() const;
									// kEditorOnly without a preview.
			bool				IsPreviewVisible() const;
									// False without a preview.
			void				RevealEditor();
									// Preview Only becomes Editor and
									// Preview; for what acts on the text.

			void				TextChanged();
			void				CaretMoved();
			void				BreakpointsMoved();
									// All called by the text view.

private:
			status_t			_WriteTemporaryFile(
									const BDirectory& directory,
									const char* name);
			void				_ScrollToLine(int32 line);
			void				_RescanSymbols();
			void				_MarkSymbol();
			void				_RenderPreview();
			bool				_IsSplitItemVisible(int32 index) const;

			BStringView*		fPathView;
			BPopUpMenu*			fSymbolMenu;
			BMenuField*			fSymbolField;
			SourceTextView*		fTextView;
			BSplitView*			fPreviewSplit;
			MarkdownPreviewView* fPreview;
									// Both NULL unless Markdown.
			entry_ref			fRef;
			BPath				fPath;
			HaikuCode::SourceLanguage fLanguage;
			std::vector<HaikuCode::Symbol> fSymbols;
			BMessageRunner*		fRescanRunner;
			bool				fReportedModified;
};


#endif	// DOCUMENT_VIEW_H
