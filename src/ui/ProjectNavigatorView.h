/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_NAVIGATOR_VIEW_H
#define PROJECT_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <string>
#include <vector>

#include "Project.h"


class BOutlineListView;
class ProjectItem;


// The Project navigator. Its list posts kMsgNavigatorItemInvoked and
// kMsgNavigatorSelectionChanged to the window, and a secondary click opens
// a menu of the file operations; its Show in Tracker opens the folder of
// the file in Tracker with the file selected.
class ProjectNavigatorView : public BGroupView {
public:
								ProjectNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				Clear();
									// Removes every item, for no project.
			void				SetProject(const HiLo::Project& project);
									// Keeps the collapsed groups when the
									// project directory stays the same.
			std::vector<std::vector<std::string>> CollapsedGroups() const;
									// The paths of the groups shown
									// collapsed, for the settings.
			void				SetCollapsedGroups(
									const std::vector<std::vector<std::string>>&
										groups);
									// By group path, empty for the root;
									// the other groups are expanded.

			ProjectItem*		ItemAt(int32 index) const;
									// Index into the visible items, as in
									// the invocation message.
			ProjectItem*		SelectedItem() const;
									// NULL when nothing is selected.
			std::vector<std::string> SelectedGroupPath() const;
									// The selected group, the group of the
									// selected file, or the root.
			void				SelectFile(const char* relativePath);
			void				SelectGroup(
									const std::vector<std::string>& path);
									// Both select the item and scroll to
									// it, when it is shown.
			void				ToggleExpanded(ProjectItem* item);
									// Of a group item.

private:
			void				_AddGroup(const HiLo::Group& group,
									const std::vector<std::string>& path,
									ProjectItem* parent);
			bool				_AddItem(ProjectItem* item,
									ProjectItem* parent);
			void				_Select(ProjectItem* item);
			void				_ShowInTracker(const char* path);

			BOutlineListView*	fListView;
			std::string			fDirectory;
									// Of the project, for the file icons.
};


#endif	// PROJECT_NAVIGATOR_VIEW_H
