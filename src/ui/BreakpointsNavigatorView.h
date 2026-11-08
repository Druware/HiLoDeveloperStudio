/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINTS_NAVIGATOR_VIEW_H
#define BREAKPOINTS_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <vector>

#include "BreakpointStore.h"


class BListView;
class BreakpointItem;


// The Breakpoints navigator. Selecting an item posts kMsgBreakpointSelected
// to the window; Delete or Backspace posts kMsgDeleteBreakpoint; a
// double-click posts kMsgEditBreakpointCondition. A right-click offers
// Edit Condition... and Delete Breakpoint.
class BreakpointsNavigatorView : public BGroupView {
public:
								BreakpointsNavigatorView();

	virtual	void				AttachedToWindow();

			void				SetBreakpoints(const std::vector<
									BreakpointStore::Breakpoint>&
										breakpoints,
									const char* projectDirectory);
									// "" while no project is open.
			BreakpointItem*		BreakpointAt(int32 index) const;

private:
			BListView*			fListView;
};


#endif	// BREAKPOINTS_NAVIGATOR_VIEW_H
