/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAVIGATOR_VIEW_H
#define NAVIGATOR_VIEW_H


#include <GroupView.h>


class BCardView;
class BreakpointsNavigatorView;
class DebugNavigatorView;
class IssuesNavigatorView;
class ProjectNavigatorView;


enum {
	kProjectNavigator = 0,
	kFindNavigator,
	kIssuesNavigator,
	kBreakpointsNavigator,
	kDebugNavigator,
	kNavigatorCount
};


class NavigatorView : public BGroupView {
public:
								NavigatorView();

			void				ShowNavigator(int32 index);
			int32				VisibleNavigator() const;

			ProjectNavigatorView* ProjectNavigator() const;
			IssuesNavigatorView* IssuesNavigator() const;
			BreakpointsNavigatorView* BreakpointsNavigator() const;
			DebugNavigatorView*	DebugNavigator() const;

private:
			BCardView*			fCardView;
			ProjectNavigatorView* fProjectNavigator;
			IssuesNavigatorView* fIssuesNavigator;
			BreakpointsNavigatorView* fBreakpointsNavigator;
			DebugNavigatorView*	fDebugNavigator;
};


#endif	// NAVIGATOR_VIEW_H
