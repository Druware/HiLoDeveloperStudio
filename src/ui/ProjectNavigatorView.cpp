/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectNavigatorView.h"

#include <LayoutBuilder.h>
#include <OutlineListView.h>
#include <ScrollView.h>
#include <Window.h>
#include <new>

#include "Messages.h"
#include "ProjectItem.h"


static const char*
BaseName(const std::string& path)
{
	size_t slash = path.rfind('/');
	return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}


ProjectNavigatorView::ProjectNavigatorView()
	:
	BGroupView("projectNavigator", B_VERTICAL, 0)
{
	fListView = new (std::nothrow) BOutlineListView("projectTree");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgNavigatorItemInvoked));

	BScrollView* scrollView = new (std::nothrow) BScrollView(
		"projectTreeScroll", fListView, 0, false, true, B_NO_BORDER);

	BLayoutBuilder::Group<>(this)
		.Add(scrollView);
}


void
ProjectNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(Window());
}


void
ProjectNavigatorView::Clear()
{
	// Removing from the end deletes children before their parents, so every
	// item is removed exactly once.
	for (int32 i = fListView->FullListCountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);
}


void
ProjectNavigatorView::SetProject(const HaikuCode::Project& project)
{
	Clear();

	ProjectItem* root = new (std::nothrow) ProjectItem(project.name.c_str(),
		"", true);
	if (_AddItem(root, NULL))
		_AddGroup(project.rootGroup, root);
}


ProjectItem*
ProjectNavigatorView::ItemAt(int32 index) const
{
	return dynamic_cast<ProjectItem*>(fListView->ItemAt(index));
}


void
ProjectNavigatorView::ToggleExpanded(ProjectItem* item)
{
	if (item->IsExpanded())
		fListView->Collapse(item);
	else
		fListView->Expand(item);
}


void
ProjectNavigatorView::_AddGroup(const HaikuCode::Group& group,
	ProjectItem* parent)
{
	for (const std::string& file : group.files) {
		_AddItem(new (std::nothrow) ProjectItem(BaseName(file), file.c_str(),
			false), parent);
	}

	for (const HaikuCode::Group& child : group.groups) {
		ProjectItem* item = new (std::nothrow) ProjectItem(child.name.c_str(),
			"", true);
		if (_AddItem(item, parent))
			_AddGroup(child, item);
	}
}


// Takes ownership of the item.
bool
ProjectNavigatorView::_AddItem(ProjectItem* item, ProjectItem* parent)
{
	if (item == NULL)
		return false;

	bool added = parent == NULL
		? fListView->AddItem(item) : fListView->AddUnder(item, parent);
	if (!added)
		delete item;
	return added;
}
