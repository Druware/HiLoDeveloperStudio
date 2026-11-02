/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_NAVIGATOR_VIEW_H
#define PROJECT_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include "Project.h"


class BOutlineListView;
class ProjectItem;


class ProjectNavigatorView : public BGroupView {
public:
								ProjectNavigatorView();

	virtual	void				AttachedToWindow();

			void				Clear();
			void				SetProject(const HaikuCode::Project& project);

			ProjectItem*		ItemAt(int32 index) const;
									// Index into the visible items, as in
									// the invocation message.
			void				ToggleExpanded(ProjectItem* item);

private:
			void				_AddGroup(const HaikuCode::Group& group,
									ProjectItem* parent);
			bool				_AddItem(ProjectItem* item,
									ProjectItem* parent);

			BOutlineListView*	fListView;
};


#endif	// PROJECT_NAVIGATOR_VIEW_H
