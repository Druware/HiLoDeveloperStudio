/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugNavigatorView.h"

#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <Window.h>
#include <new>

#include "Messages.h"


// "level  function — file:line", with the file's leaf name.
static BString
FrameLabel(const HaikuCode::StackFrame& frame)
{
	BString label;
	label << frame.level << "  "
		<< (frame.function.empty() ? frame.address.c_str()
			: frame.function.c_str());
	if (!frame.file.empty()) {
		size_t slash = frame.file.rfind('/');
		label << " \xE2\x80\x94 "
			<< frame.file.c_str()
				+ (slash == std::string::npos ? 0 : slash + 1)
			<< ":" << frame.line;
	}
	return label;
}


DebugNavigatorView::DebugNavigatorView()
	:
	BGroupView("debugNavigator", B_VERTICAL, 0)
{
	fListView = new (std::nothrow) BListView("frames");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgDebugFrameSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView("framesScroll",
		fListView, 0, false, true, B_FANCY_BORDER);

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(scrollView)
		.End();
}


void
DebugNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(Window());
}


void
DebugNavigatorView::SetFrames(const std::vector<HaikuCode::StackFrame>& frames)
{
	Clear();
	fFrames = frames;
	for (const HaikuCode::StackFrame& frame : fFrames) {
		BStringItem* item = new (std::nothrow) BStringItem(
			FrameLabel(frame).String());
		if (item != NULL && !fListView->AddItem(item))
			delete item;
	}
}


void
DebugNavigatorView::Clear()
{
	for (int32 i = fListView->CountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);
	fFrames.clear();
}


const HaikuCode::StackFrame*
DebugNavigatorView::FrameAt(int32 index) const
{
	if (index < 0 || index >= (int32)fFrames.size())
		return NULL;
	return &fFrames[index];
}
