/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectNavigatorView.h"

#include <Catalog.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <OutlineListView.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <Window.h>
#include <new>
#include <string.h>

#include "FileIcons.h"
#include "Messages.h"
#include "ProjectItem.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ProjectNavigatorView"


static const char*
BaseName(const std::string& path)
{
	size_t slash = path.rfind('/');
	return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}


// The outline list with a context menu on the secondary mouse button.
class ProjectOutlineView : public BOutlineListView {
public:
								ProjectOutlineView();

	virtual	void				MouseDown(BPoint where);

private:
			void				_ShowContextMenu(BPoint where);
};


ProjectOutlineView::ProjectOutlineView()
	:
	BOutlineListView("projectTree")
{
}


void
ProjectOutlineView::MouseDown(BPoint where)
{
	int32 buttons = 0;
	BMessage* message = Window() != NULL ? Window()->CurrentMessage() : NULL;
	if (message != NULL)
		message->FindInt32("buttons", &buttons);

	if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
		BOutlineListView::MouseDown(where);
		return;
	}

	int32 index = IndexOf(where);
	if (index >= 0)
		Select(index);
	_ShowContextMenu(where);
}


void
ProjectOutlineView::_ShowContextMenu(BPoint where)
{
	ProjectItem* item = dynamic_cast<ProjectItem*>(
		ItemAt(CurrentSelection()));

	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("context", false,
		false);
	if (menu == NULL)
		return;

	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("New File" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgNewFile)));
	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("Add Files to Project" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgAddFiles)));
	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("New Group" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgNewGroup)));
	menu->AddSeparatorItem();

	BMenuItem* removeItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Remove from Project"),
		new (std::nothrow) BMessage(kMsgRemoveFromProject));
	BMenuItem* deleteGroupItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Delete Group"),
		new (std::nothrow) BMessage(kMsgDeleteGroup));
	if (removeItem != NULL)
		removeItem->SetEnabled(item != NULL && !item->IsGroup());
	if (deleteGroupItem != NULL) {
		deleteGroupItem->SetEnabled(item != NULL && item->IsGroup()
			&& !item->IsRoot());
	}
	menu->AddItem(removeItem);
	menu->AddItem(deleteGroupItem);

	menu->SetTargetForItems(Window());
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


ProjectNavigatorView::ProjectNavigatorView()
	:
	BGroupView("projectNavigator", B_VERTICAL, 0)
{
	fListView = new (std::nothrow) ProjectOutlineView();
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgNavigatorItemInvoked));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgNavigatorSelectionChanged));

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
	fDirectory.clear();
}


void
ProjectNavigatorView::SetProject(const HaikuCode::Project& project)
{
	Clear();
	fDirectory = project.directory;

	const std::vector<std::string> rootPath;
	ProjectItem* root = new (std::nothrow) ProjectItem(project.name.c_str(),
		"", true, rootPath);
	if (root != NULL) {
		// The project file's icon, as Tracker shows it.
		const std::string projectFile = fDirectory + "/" + project.name
			+ ".hcproj";
		root->SetIcon(BEntry(projectFile.c_str()).Exists()
			? FileIcons::ForPath(projectFile.c_str()) : FileIcons::Folder());
	}
	if (_AddItem(root, NULL))
		_AddGroup(project.rootGroup, rootPath, root);
}


ProjectItem*
ProjectNavigatorView::ItemAt(int32 index) const
{
	return dynamic_cast<ProjectItem*>(fListView->ItemAt(index));
}


ProjectItem*
ProjectNavigatorView::SelectedItem() const
{
	return ItemAt(fListView->CurrentSelection());
}


std::vector<std::string>
ProjectNavigatorView::SelectedGroupPath() const
{
	ProjectItem* item = SelectedItem();
	return item != NULL ? item->GroupPath() : std::vector<std::string>();
}


void
ProjectNavigatorView::SelectFile(const char* relativePath)
{
	for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
		ProjectItem* item
			= dynamic_cast<ProjectItem*>(fListView->FullListItemAt(i));
		if (item != NULL && !item->IsGroup()
			&& strcmp(item->RelativePath(), relativePath) == 0) {
			_Select(item);
			return;
		}
	}
}


void
ProjectNavigatorView::SelectGroup(const std::vector<std::string>& path)
{
	for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
		ProjectItem* item
			= dynamic_cast<ProjectItem*>(fListView->FullListItemAt(i));
		if (item != NULL && item->IsGroup() && item->GroupPath() == path) {
			_Select(item);
			return;
		}
	}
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
	const std::vector<std::string>& path, ProjectItem* parent)
{
	// AddUnder() inserts right after the superitem, before its other
	// children, so the subgroups and then the files are added last to first.
	for (size_t i = group.groups.size(); i > 0; i--) {
		const HaikuCode::Group& child = group.groups[i - 1];
		std::vector<std::string> childPath = path;
		childPath.push_back(child.name);
		ProjectItem* item = new (std::nothrow) ProjectItem(child.name.c_str(),
			"", true, childPath);
		if (item != NULL)
			item->SetIcon(FileIcons::Folder());
		if (_AddItem(item, parent))
			_AddGroup(child, childPath, item);
	}

	for (size_t i = group.files.size(); i > 0; i--) {
		const std::string& file = group.files[i - 1];
		ProjectItem* item = new (std::nothrow) ProjectItem(BaseName(file),
			file.c_str(), false, path);
		if (item != NULL) {
			item->SetIcon(FileIcons::ForPath(
				(fDirectory + "/" + file).c_str()));
		}
		_AddItem(item, parent);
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


// Selects a visible item; collapsed groups hide theirs.
void
ProjectNavigatorView::_Select(ProjectItem* item)
{
	int32 index = fListView->IndexOf(item);
	if (index < 0)
		return;

	fListView->Select(index);
	fListView->ScrollToSelection();
}
