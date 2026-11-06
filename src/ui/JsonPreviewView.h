/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef JSON_PREVIEW_VIEW_H
#define JSON_PREVIEW_VIEW_H


#include <GroupView.h>

#include <map>
#include <string>
#include <vector>

#include "JsonOutline.h"


class BHandler;
class BOutlineListView;


// The structured preview of a JSON document: its value tree in an outline
// list in a scroll view, sized so that it can be one side of a split, or the
// parse error as the only row.
class JsonPreviewView : public BGroupView {
public:
								JsonPreviewView(BHandler* target);
									// Gets kMsgJsonRowSelected when the
									// selection changes.
	virtual						~JsonPreviewView();

	virtual	void				AttachedToWindow();
									// The list can only target a handler
									// with a looper.

			void				SetRows(const std::vector<
									HiLo::JsonOutlineRow>& rows);
									// Replaces the tree. A container keeps
									// its expanded state by its path; a
									// path not seen before is expanded at
									// depth 0 and 1 and collapsed below.
			void				SetError(const char* message);
									// Shows the message as the only row.
									// The expanded states are kept for the
									// next SetRows().
			int32				SelectedOffset() const;
									// The text offset of the selected row's
									// value, or -1 (no selection, or the
									// error row).

private:
			void				_RememberExpandedStates();
			void				_EmptyList();

			BHandler*			fTarget;
			BOutlineListView*	fListView;
			std::map<std::string, bool> fExpanded;
									// By path, of every container shown
									// so far.
};


#endif	// JSON_PREVIEW_VIEW_H
