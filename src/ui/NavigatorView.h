/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAVIGATOR_VIEW_H
#define NAVIGATOR_VIEW_H


#include <GroupView.h>


class BCardView;
class IssuesNavigatorView;
class ProjectNavigatorView;


enum {
	kProjectNavigator = 0,
	kFindNavigator,
	kIssuesNavigator,
	kNavigatorCount
};


class NavigatorView : public BGroupView {
public:
								NavigatorView();

			void				ShowNavigator(int32 index);
			int32				VisibleNavigator() const;

			ProjectNavigatorView* ProjectNavigator() const;
			IssuesNavigatorView* IssuesNavigator() const;

private:
			BCardView*			fCardView;
			ProjectNavigatorView* fProjectNavigator;
			IssuesNavigatorView* fIssuesNavigator;
};


#endif	// NAVIGATOR_VIEW_H
