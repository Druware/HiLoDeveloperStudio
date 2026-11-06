/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DIFF_VIEW_H
#define DIFF_VIEW_H


#include <String.h>
#include <View.h>

#include <vector>

#include "LineDiff.h"


// The Changes view of a document: a read-only unified diff of the editor's
// text against HEAD, one text line per row. Hunk headers have a row of
// their own; a line row shows the old and the new line number, the marker
// and the text, on a tint for added and removed lines. It manages the
// scroll bars of its BScrollView itself.
class DiffView : public BView {
public:
								DiffView();

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				FrameResized(float newWidth, float newHeight);

	virtual	BSize				MinSize();
	virtual	BSize				MaxSize();
	virtual	BSize				PreferredSize();

			void				SetDiff(const HiLo::LineDiff& diff);
			void				Clear();
									// Shows "No changes".

private:
			enum RowKind {
				kHunkRow,
				kContextRow,
				kRemovedRow,
				kAddedRow
			};

			struct Row {
				RowKind			kind;
				BString			oldNumber;
				BString			newNumber;
				BString			text;
					// The hunk header, or the line with its tabs
					// expanded.
			};

			void				_UpdateScrollBars();
			float				_TextLeft() const;

			std::vector<Row>	fRows;
			float				fRowHeight;
			float				fAscent;
			float				fNumberWidth;
				// Of one line number column.
			float				fDataWidth;
				// Of the widest row.
};


#endif	// DIFF_VIEW_H
