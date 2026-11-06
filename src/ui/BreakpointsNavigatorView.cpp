/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointsNavigatorView.h"

#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <Window.h>
#include <new>

#include "BreakpointItem.h"
#include "Messages.h"


// The list deletes the selected breakpoint on Delete or Backspace.
class BreakpointListView : public BListView {
public:
								BreakpointListView();

	virtual	void				KeyDown(const char* bytes, int32 numBytes);
};


BreakpointListView::BreakpointListView()
	:
	BListView("breakpoints")
{
}


void
BreakpointListView::KeyDown(const char* bytes, int32 numBytes)
{
	if (bytes[0] != B_DELETE && bytes[0] != B_BACKSPACE) {
		BListView::KeyDown(bytes, numBytes);
		return;
	}

	BreakpointItem* item
		= dynamic_cast<BreakpointItem*>(ItemAt(CurrentSelection()));
	if (item == NULL || Window() == NULL)
		return;

	BMessage message(kMsgDeleteBreakpoint);
	message.AddString("path", item->Path());
	message.AddInt32("line", item->Line());
	Window()->PostMessage(&message);
}


BreakpointsNavigatorView::BreakpointsNavigatorView()
	:
	BGroupView("breakpointsNavigator", B_VERTICAL, 0)
{
	fListView = new (std::nothrow) BreakpointListView();
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgBreakpointSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView(
		"breakpointsScroll", fListView, 0, false, true, B_FANCY_BORDER);

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(scrollView)
		.End();
}


void
BreakpointsNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(Window());
}


void
BreakpointsNavigatorView::SetBreakpoints(
	const std::vector<BreakpointStore::Breakpoint>& breakpoints,
	const char* projectDirectory)
{
	for (int32 i = fListView->CountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);

	for (const BreakpointStore::Breakpoint& breakpoint : breakpoints) {
		BreakpointItem* item = new (std::nothrow) BreakpointItem(
			breakpoint.path.String(), breakpoint.line, projectDirectory);
		if (item != NULL && !fListView->AddItem(item))
			delete item;
	}
}


BreakpointItem*
BreakpointsNavigatorView::BreakpointAt(int32 index) const
{
	return dynamic_cast<BreakpointItem*>(fListView->ItemAt(index));
}
