/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAVIGATOR_VIEW_H
#define NAVIGATOR_VIEW_H


#include <GroupView.h>


class BreakpointsNavigatorView;
class ChatNavigatorView;
class DebugNavigatorView;
class FindNavigatorView;
class IssuesNavigatorView;
class NavigatorTabView;
class ProjectNavigatorView;
class SourceControlNavigatorView;
class SymbolsNavigatorView;
class TestsNavigatorView;


enum {
	kProjectNavigator = 0,
	kSourceControlNavigator,
	kSymbolsNavigator,
	kFindNavigator,
	kIssuesNavigator,
	kTestsNavigator,
	kDebugNavigator,
	kBreakpointsNavigator,
	kChatNavigator,
	kNavigatorCount
};


class NavigatorView : public BGroupView {
public:
								NavigatorView();

			void				ShowNavigator(int32 index);
			int32				VisibleNavigator() const;

			ProjectNavigatorView* ProjectNavigator() const;
			SourceControlNavigatorView* SourceControlNavigator() const;
			SymbolsNavigatorView* SymbolsNavigator() const;
			FindNavigatorView*	FindNavigator() const;
			IssuesNavigatorView* IssuesNavigator() const;
			TestsNavigatorView*	TestsNavigator() const;
			BreakpointsNavigatorView* BreakpointsNavigator() const;
			DebugNavigatorView*	DebugNavigator() const;
			ChatNavigatorView*	ChatNavigator() const;

private:
			NavigatorTabView*	fTabView;
			ProjectNavigatorView* fProjectNavigator;
			SourceControlNavigatorView* fSourceControlNavigator;
			SymbolsNavigatorView* fSymbolsNavigator;
			FindNavigatorView*	fFindNavigator;
			IssuesNavigatorView* fIssuesNavigator;
			TestsNavigatorView*	fTestsNavigator;
			BreakpointsNavigatorView* fBreakpointsNavigator;
			DebugNavigatorView*	fDebugNavigator;
			ChatNavigatorView*	fChatNavigator;
};


#endif	// NAVIGATOR_VIEW_H
