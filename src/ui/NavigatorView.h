/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAVIGATOR_VIEW_H
#define NAVIGATOR_VIEW_H


#include <GroupView.h>


class BCardView;
class BPopUpMenu;
class BreakpointsNavigatorView;
class DebugNavigatorView;
class FindNavigatorView;
class IssuesNavigatorView;
class ProjectNavigatorView;
class SourceControlNavigatorView;
class SymbolsNavigatorView;


enum {
	kProjectNavigator = 0,
	kSourceControlNavigator,
	kSymbolsNavigator,
	kFindNavigator,
	kIssuesNavigator,
	kDebugNavigator,
	kBreakpointsNavigator,
	kNavigatorCount
};


class NavigatorView : public BGroupView {
public:
								NavigatorView();

	virtual	void				AttachedToWindow();

			void				ShowNavigator(int32 index);
			int32				VisibleNavigator() const;

			ProjectNavigatorView* ProjectNavigator() const;
			SourceControlNavigatorView* SourceControlNavigator() const;
			SymbolsNavigatorView* SymbolsNavigator() const;
			FindNavigatorView*	FindNavigator() const;
			IssuesNavigatorView* IssuesNavigator() const;
			BreakpointsNavigatorView* BreakpointsNavigator() const;
			DebugNavigatorView*	DebugNavigator() const;

private:
			BPopUpMenu*			fSelectorMenu;
			BCardView*			fCardView;
			ProjectNavigatorView* fProjectNavigator;
			SourceControlNavigatorView* fSourceControlNavigator;
			SymbolsNavigatorView* fSymbolsNavigator;
			FindNavigatorView*	fFindNavigator;
			IssuesNavigatorView* fIssuesNavigator;
			BreakpointsNavigatorView* fBreakpointsNavigator;
			DebugNavigatorView*	fDebugNavigator;
};


#endif	// NAVIGATOR_VIEW_H
