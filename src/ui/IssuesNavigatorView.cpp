/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "IssuesNavigatorView.h"

#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <Window.h>
#include <new>
#include <string.h>

#include "IssueItem.h"
#include "Messages.h"


IssuesNavigatorView::IssuesNavigatorView()
	:
	BGroupView("issuesNavigator", B_VERTICAL, 0)
{
	fListView = new (std::nothrow) BListView("issues");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgIssueSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView("issuesScroll",
		fListView, 0, false, true, B_FANCY_BORDER);

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(scrollView)
		.End();
}


void
IssuesNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(Window());
}


void
IssuesNavigatorView::Clear()
{
	for (int32 i = fListView->CountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);
}


void
IssuesNavigatorView::RemoveIssues(bool fromLanguageServer, const char* path)
{
	for (int32 i = fListView->CountItems() - 1; i >= 0; i--) {
		IssueItem* item = IssueAt(i);
		if (item != NULL
			&& item->IsFromLanguageServer() == fromLanguageServer
			&& (path == NULL || strcmp(item->Path(), path) == 0)) {
			delete fListView->RemoveItem(i);
		}
	}
}


status_t
IssuesNavigatorView::AddIssue(IssueItem* item)
{
	if (item == NULL)
		return B_NO_MEMORY;

	if (!fListView->AddItem(item)) {
		delete item;
		return B_NO_MEMORY;
	}
	return B_OK;
}


IssueItem*
IssuesNavigatorView::IssueAt(int32 index) const
{
	return dynamic_cast<IssueItem*>(fListView->ItemAt(index));
}


int32
IssuesNavigatorView::CountIssues() const
{
	return fListView->CountItems();
}
