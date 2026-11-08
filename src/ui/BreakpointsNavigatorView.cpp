/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointsNavigatorView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <Window.h>
#include <new>

#include "BreakpointItem.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BreakpointsNavigatorView"


// A message about the item's breakpoint: string "path", int32 "line".
static BMessage*
BreakpointMessage(uint32 what, const BreakpointItem* item)
{
	BMessage* message = new (std::nothrow) BMessage(what);
	if (message != NULL) {
		message->AddString("path", item->Path());
		message->AddInt32("line", item->Line());
	}
	return message;
}


// The list deletes the selected breakpoint on Delete or Backspace, edits
// its condition on a double-click, and offers both in a context menu.
class BreakpointListView : public BListView {
public:
								BreakpointListView();

	virtual	void				KeyDown(const char* bytes, int32 numBytes);
	virtual	void				MouseDown(BPoint where);
	virtual	status_t			Invoke(BMessage* message = NULL);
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

	BMessage* message = BreakpointMessage(kMsgDeleteBreakpoint, item);
	if (message != NULL)
		Window()->PostMessage(message);
	delete message;
}


void
BreakpointListView::MouseDown(BPoint where)
{
	int32 buttons = 0;
	if (Window() != NULL && Window()->CurrentMessage() != NULL)
		Window()->CurrentMessage()->FindInt32("buttons", &buttons);
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
		BListView::MouseDown(where);
		return;
	}

	const int32 index = IndexOf(where);
	BreakpointItem* item = dynamic_cast<BreakpointItem*>(ItemAt(index));
	if (item == NULL)
		return;
	Select(index);

	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("breakpoint", false,
		false);
	if (menu == NULL)
		return;
	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("Edit Condition" B_UTF8_ELLIPSIS),
		BreakpointMessage(kMsgEditBreakpointCondition, item)));
	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("Delete Breakpoint"),
		BreakpointMessage(kMsgDeleteBreakpoint, item)));
	menu->SetTargetForItems(Window());
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


// A double-click, or Enter, edits the condition of the selected breakpoint.
status_t
BreakpointListView::Invoke(BMessage*)
{
	BreakpointItem* item
		= dynamic_cast<BreakpointItem*>(ItemAt(CurrentSelection()));
	if (item == NULL || Window() == NULL)
		return B_BAD_VALUE;

	BMessage* message = BreakpointMessage(kMsgEditBreakpointCondition, item);
	if (message == NULL)
		return B_NO_MEMORY;
	const status_t status = Window()->PostMessage(message);
	delete message;
	return status;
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
	// BreakpointListView::Invoke() sends its own message.
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgEditBreakpointCondition));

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
			breakpoint.path.String(), breakpoint.line,
			breakpoint.condition.String(), projectDirectory);
		if (item != NULL && !fListView->AddItem(item))
			delete item;
	}
}


BreakpointItem*
BreakpointsNavigatorView::BreakpointAt(int32 index) const
{
	return dynamic_cast<BreakpointItem*>(fListView->ItemAt(index));
}
