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

#include "SourceTextView.h"
#include "SymbolScanner.h"


class BDirectory;
class BMenuField;
class BMessageRunner;
class BPopUpMenu;
class BStringView;


// One open file in an editor tab: the jump bar (path and symbols), the
// gutter and the source text view.
class DocumentView : public BGroupView {
public:
								DocumentView();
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
			void				SetAnnotations(const std::vector<
									SourceTextView::Annotation>&
										annotations);
			void				ClearAnnotations();
			void				SetBreakpointLines(
									const std::set<int32>& lines);
			void				SetExecutionLine(int32 line);
									// 1-based; 0 for none.
			SourceTextView*		TextView() const;

			void				TextChanged();
			void				CaretMoved();
			void				BreakpointsMoved();
									// All called by the text view.

private:
			status_t			_WriteTemporaryFile(
									const BDirectory& directory,
									const char* name);
			void				_RescanSymbols();
			void				_MarkSymbol();

			BStringView*		fPathView;
			BPopUpMenu*			fSymbolMenu;
			BMenuField*			fSymbolField;
			SourceTextView*		fTextView;
			entry_ref			fRef;
			BPath				fPath;
			HaikuCode::SourceLanguage fLanguage;
			std::vector<HaikuCode::Symbol> fSymbols;
			BMessageRunner*		fRescanRunner;
			bool				fReportedModified;
};


#endif	// DOCUMENT_VIEW_H
