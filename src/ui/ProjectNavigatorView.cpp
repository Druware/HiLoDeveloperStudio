/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectNavigatorView.h"

#include <Beep.h>
#include <Catalog.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <Messenger.h>
#include <Node.h>
#include <OutlineListView.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <ScrollView.h>
#include <Window.h>
#include <algorithm>
#include <new>
#include <string.h>

#include "FileIcons.h"
#include "Messages.h"
#include "ProjectFile.h"
#include "ProjectItem.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ProjectNavigatorView"


enum {
	kMsgShowInTracker		= 'pnST'
		// string "path", relative to the project directory or absolute
};


static const char* const kTrackerSignature = "application/x-vnd.Be-TRAK";


static const char*
BaseName(const std::string& path)
{
	size_t slash = path.rfind('/');
	return path.c_str() + (slash == std::string::npos ? 0 : slash + 1);
}


// The outline list with a context menu on the secondary mouse button. Its
// items go to the window, except Show in Tracker, which goes to target.
class ProjectOutlineView : public BOutlineListView {
public:
								ProjectOutlineView(BHandler* target);

	virtual	void				MouseDown(BPoint where);

private:
			void				_ShowContextMenu(BPoint where);

			BHandler*			fTarget;
};


ProjectOutlineView::ProjectOutlineView(BHandler* target)
	:
	BOutlineListView("projectTree"),
	fTarget(target)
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

	// For a file that opens in another application, such as an image.
	BMessage* textMessage = new (std::nothrow) BMessage(kMsgOpenAsText);
	BMenuItem* textItem = NULL;
	if (textMessage != NULL) {
		if (item != NULL)
			textMessage->AddString("path", item->RelativePath());
		textItem = new (std::nothrow) BMenuItem(B_TRANSLATE("Open as Text"),
			textMessage);
		if (textItem == NULL)
			delete textMessage;
	}
	if (textItem != NULL) {
		textItem->SetEnabled(item != NULL && !item->IsGroup());
		menu->AddItem(textItem);
		menu->AddSeparatorItem();
	}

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
	menu->AddSeparatorItem();

	BMessage* showMessage = new (std::nothrow) BMessage(kMsgShowInTracker);
	BMenuItem* showItem = NULL;
	if (showMessage != NULL) {
		if (item != NULL)
			showMessage->AddString("path", item->RelativePath());
		showItem = new (std::nothrow) BMenuItem(
			B_TRANSLATE("Show in Tracker"), showMessage);
		if (showItem == NULL)
			delete showMessage;
	}
	if (showItem != NULL) {
		showItem->SetEnabled(item != NULL && !item->IsGroup());
		menu->AddItem(showItem);
	}

	menu->SetTargetForItems(Window());
	if (showItem != NULL)
		showItem->SetTarget(fTarget);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


ProjectNavigatorView::ProjectNavigatorView()
	:
	BGroupView("projectNavigator", B_VERTICAL, 0)
{
	fListView = new (std::nothrow) ProjectOutlineView(this);
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgNavigatorItemInvoked));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgNavigatorSelectionChanged));

	BScrollView* scrollView = new (std::nothrow) BScrollView(
		"projectTreeScroll", fListView, 0, false, true, B_FANCY_BORDER);

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(scrollView)
		.End();
}


void
ProjectNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(Window());
}


void
ProjectNavigatorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgShowInTracker:
		{
			const char* path;
			if (message->FindString("path", &path) == B_OK)
				_ShowInTracker(path);
			break;
		}

		default:
			BGroupView::MessageReceived(message);
			break;
	}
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
ProjectNavigatorView::SetProject(const HiLo::Project& project)
{
	// A rebuilt tree of the same project shows the groups as they were.
	std::vector<std::vector<std::string>> collapsedGroups;
	if (fDirectory == project.directory)
		collapsedGroups = CollapsedGroups();

	Clear();
	fDirectory = project.directory;

	const std::vector<std::string> rootPath;
	ProjectItem* root = new (std::nothrow) ProjectItem(project.name.c_str(),
		"", true, rootPath);
	if (root != NULL) {
		// The project file's icon, as Tracker shows it, of the .hiloproj or
		// else of the .hcproj that HaikuCode wrote.
		const std::string base = fDirectory + "/" + project.name + ".";
		std::string projectFile = base + HiLo::kProjectFileExtension;
		if (!BEntry(projectFile.c_str()).Exists())
			projectFile = base + HiLo::kLegacyProjectFileExtension;
		root->SetIcon(BEntry(projectFile.c_str()).Exists()
			? FileIcons::ForPath(projectFile.c_str()) : FileIcons::Folder());
	}
	if (_AddItem(root, NULL))
		_AddGroup(project.rootGroup, rootPath, root);
	SetCollapsedGroups(collapsedGroups);
}


std::vector<std::vector<std::string>>
ProjectNavigatorView::CollapsedGroups() const
{
	std::vector<std::vector<std::string>> groups;
	for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
		ProjectItem* item
			= dynamic_cast<ProjectItem*>(fListView->FullListItemAt(i));
		if (item != NULL && item->IsGroup() && !item->IsExpanded())
			groups.push_back(item->GroupPath());
	}
	return groups;
}


void
ProjectNavigatorView::SetCollapsedGroups(
	const std::vector<std::vector<std::string>>& groups)
{
	// From the end, so that each group is collapsed while its parent still
	// shows it.
	for (int32 i = fListView->FullListCountItems() - 1; i >= 0; i--) {
		ProjectItem* item
			= dynamic_cast<ProjectItem*>(fListView->FullListItemAt(i));
		if (item == NULL || !item->IsGroup())
			continue;

		const bool collapse = std::find(groups.begin(), groups.end(),
			item->GroupPath()) != groups.end();
		if (collapse && item->IsExpanded())
			fListView->Collapse(item);
		else if (!collapse && !item->IsExpanded())
			fListView->Expand(item);
	}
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
ProjectNavigatorView::_AddGroup(const HiLo::Group& group,
	const std::vector<std::string>& path, ProjectItem* parent)
{
	// AddUnder() inserts right after the superitem, before its other
	// children, so the subgroups and then the files are added last to first.
	for (size_t i = group.groups.size(); i > 0; i--) {
		const HiLo::Group& child = group.groups[i - 1];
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


// Opens the folder of the file in Tracker with the file selected, as
// Tracker's own Show in Tracker does: B_REFS_RECEIVED with the folder and
// the file's node_ref as "nodeRefToSelect". Tracker is launched with the
// message when it does not run. A file that is gone only beeps.
void
ProjectNavigatorView::_ShowInTracker(const char* path)
{
	const std::string fullPath = path[0] == '/' ? std::string(path)
		: fDirectory + "/" + path;
	BEntry entry(fullPath.c_str());
	BEntry parent;
	entry_ref folderRef;
	node_ref fileNode;
	if (!entry.Exists() || entry.GetParent(&parent) != B_OK
		|| parent.GetRef(&folderRef) != B_OK
		|| entry.GetNodeRef(&fileNode) != B_OK) {
		beep();
		return;
	}

	BMessage message(B_REFS_RECEIVED);
	message.AddRef("refs", &folderRef);
	message.AddData("nodeRefToSelect", B_RAW_TYPE, &fileNode,
		sizeof(node_ref));

	BMessenger tracker(kTrackerSignature);
	if (tracker.IsValid())
		tracker.SendMessage(&message);
	else
		be_roster->Launch(kTrackerSignature, &message);
}
