/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PANE_SPLIT_VIEW_H
#define PANE_SPLIT_VIEW_H


#include <SplitView.h>


// A split view of the window's panes. BSplitView reports nothing when a
// drag of its splitter collapses or expands an item, so this one posts
// kMsgPanesChanged to its window when the mouse button is released, after
// a drag or a click on a splitter.
class PaneSplitView : public BSplitView {
public:
								PaneSplitView(orientation orientation,
									float spacing);

	virtual	void				MouseUp(BPoint where);
};


#endif	// PANE_SPLIT_VIEW_H
