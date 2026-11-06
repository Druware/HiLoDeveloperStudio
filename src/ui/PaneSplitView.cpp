/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "PaneSplitView.h"

#include <Window.h>

#include "Messages.h"


PaneSplitView::PaneSplitView(orientation orientation, float spacing)
	:
	BSplitView(orientation, spacing)
{
}


// The drag collapses or expands the items as the mouse moves (in
// BSplitLayout::DragSplitter()), so the layout items' visibility is
// already final here; the window reads it when it handles the message.
void
PaneSplitView::MouseUp(BPoint where)
{
	BSplitView::MouseUp(where);
	if (Window() != NULL)
		Window()->PostMessage(kMsgPanesChanged);
}
