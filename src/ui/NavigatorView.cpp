/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NavigatorView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <Window.h>
#include <new>

#include "BreakpointsNavigatorView.h"
#include "ChatNavigatorView.h"
#include "DebugNavigatorView.h"
#include "FindNavigatorView.h"
#include "IconTabView.h"
#include "IssuesNavigatorView.h"
#include "Messages.h"
#include "NavigatorIcons.h"
#include "ProjectNavigatorView.h"
#include "SourceControlNavigatorView.h"
#include "SymbolsNavigatorView.h"
#include "TestsNavigatorView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NavigatorView"


// The navigator selector (IconTabView). A click on a tab goes through the
// window, like the View > Navigators menu.
class NavigatorTabView : public IconTabView {
public:
								NavigatorTabView();

	virtual	void				Select(int32 index);
			// Selects without telling the window, for the window's own
			// switches.
			void				SelectQuietly(int32 index);
};


NavigatorTabView::NavigatorTabView()
	:
	IconTabView("navigatorTabs")
{
}


void
NavigatorTabView::Select(int32 index)
{
	BTabView::Select(index);

	// The window uncollapses the pane and refreshes what needs it, then
	// comes back through SelectQuietly().
	if (Window() == NULL || Selection() < 0)
		return;

	BMessage message(kMsgShowNavigator);
	message.AddInt32("index", Selection());
	Window()->PostMessage(&message);
}


void
NavigatorTabView::SelectQuietly(int32 index)
{
	BTabView::Select(index);
}


NavigatorView::NavigatorView()
	:
	BGroupView("navigator", B_VERTICAL, 0)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fProjectNavigator = new (std::nothrow) ProjectNavigatorView();
	fSourceControlNavigator = new (std::nothrow) SourceControlNavigatorView();
	fSymbolsNavigator = new (std::nothrow) SymbolsNavigatorView();
	fFindNavigator = new (std::nothrow) FindNavigatorView();
	fIssuesNavigator = new (std::nothrow) IssuesNavigatorView();
	fTestsNavigator = new (std::nothrow) TestsNavigatorView();
	fDebugNavigator = new (std::nothrow) DebugNavigatorView();
	fBreakpointsNavigator = new (std::nothrow) BreakpointsNavigatorView();
	fChatNavigator = new (std::nothrow) ChatNavigatorView();

	// In the order of the enum, which is also the order of the tabs.
	BView* views[kNavigatorCount] = {
		fProjectNavigator,
		fSourceControlNavigator,
		fSymbolsNavigator,
		fFindNavigator,
		fIssuesNavigator,
		fTestsNavigator,
		fDebugNavigator,
		fBreakpointsNavigator,
		fChatNavigator
	};
	const char* labels[kNavigatorCount] = {
		B_TRANSLATE_COMMENT("Project", "Navigator tab tooltip"),
		B_TRANSLATE("Source Control"),
		B_TRANSLATE_COMMENT("Symbols", "Navigator tab tooltip"),
		B_TRANSLATE_COMMENT("Find",
			"Navigator tab tooltip: find in project"),
		B_TRANSLATE_COMMENT("Issues", "Navigator tab tooltip"),
		B_TRANSLATE_COMMENT("Tests", "Navigator tab tooltip"),
		B_TRANSLATE_COMMENT("Debug",
			"Navigator tab tooltip: the call stack while debugging"),
		B_TRANSLATE("Breakpoints"),
		B_TRANSLATE_COMMENT("Chat", "Navigator tab tooltip")
	};
	const HiLo::NavigatorIcon icons[kNavigatorCount] = {
		HiLo::NavigatorIcon::Project,
		HiLo::NavigatorIcon::SourceControl,
		HiLo::NavigatorIcon::Symbols,
		HiLo::NavigatorIcon::Find,
		HiLo::NavigatorIcon::Issues,
		HiLo::NavigatorIcon::Tests,
		HiLo::NavigatorIcon::Debug,
		HiLo::NavigatorIcon::Breakpoints,
		HiLo::NavigatorIcon::Chat
	};

	fTabView = new (std::nothrow) NavigatorTabView();
	fTabView->SetBorder(B_NO_BORDER);
	// A tab view's maximum is its container's, which the lists would cap.
	fTabView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	for (int32 i = 0; i < kNavigatorCount; i++) {
		fTabView->AddIconTab(views[i], labels[i],
			HiLo::NavigatorIconData(icons[i]));
	}

	BLayoutBuilder::Group<>(this)
		.Add(fTabView);

	ShowNavigator(kProjectNavigator);
}


void
NavigatorView::ShowNavigator(int32 index)
{
	if (index < 0 || index >= kNavigatorCount)
		return;

	fTabView->SelectQuietly(index);
}


int32
NavigatorView::VisibleNavigator() const
{
	return fTabView->Selection();
}


ProjectNavigatorView*
NavigatorView::ProjectNavigator() const
{
	return fProjectNavigator;
}


SourceControlNavigatorView*
NavigatorView::SourceControlNavigator() const
{
	return fSourceControlNavigator;
}


SymbolsNavigatorView*
NavigatorView::SymbolsNavigator() const
{
	return fSymbolsNavigator;
}


FindNavigatorView*
NavigatorView::FindNavigator() const
{
	return fFindNavigator;
}


IssuesNavigatorView*
NavigatorView::IssuesNavigator() const
{
	return fIssuesNavigator;
}


TestsNavigatorView*
NavigatorView::TestsNavigator() const
{
	return fTestsNavigator;
}


BreakpointsNavigatorView*
NavigatorView::BreakpointsNavigator() const
{
	return fBreakpointsNavigator;
}


DebugNavigatorView*
NavigatorView::DebugNavigator() const
{
	return fDebugNavigator;
}


ChatNavigatorView*
NavigatorView::ChatNavigator() const
{
	return fChatNavigator;
}
