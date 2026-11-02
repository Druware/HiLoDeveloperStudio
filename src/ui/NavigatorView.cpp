/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NavigatorView.h"

#include <Button.h>
#include <CardLayout.h>
#include <CardView.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <new>

#include "BreakpointsNavigatorView.h"
#include "DebugNavigatorView.h"
#include "FindNavigatorView.h"
#include "IssuesNavigatorView.h"
#include "Messages.h"
#include "ProjectNavigatorView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NavigatorView"


static BButton*
SelectorButton(const char* name, const char* label, int32 index)
{
	BMessage* message = new (std::nothrow) BMessage(kMsgShowNavigator);
	if (message != NULL)
		message->AddInt32("index", index);
	BButton* button = new (std::nothrow) BButton(name, label, message);
	if (button != NULL) {
		// A button's maximum is its preferred size; letting the selectors
		// stretch keeps them from capping the width of the pane.
		button->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		// Nor may their labels widen it; narrow buttons truncate them.
		button->SetExplicitMinSize(BSize(24, B_SIZE_UNSET));
	}
	return button;
}


NavigatorView::NavigatorView()
	:
	BGroupView("navigator", B_VERTICAL, 0)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fCardView = new (std::nothrow) BCardView("navigatorCards");
	fProjectNavigator = new (std::nothrow) ProjectNavigatorView();
	fIssuesNavigator = new (std::nothrow) IssuesNavigatorView();
	fBreakpointsNavigator = new (std::nothrow) BreakpointsNavigatorView();
	fDebugNavigator = new (std::nothrow) DebugNavigatorView();

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(SelectorButton("projectSelector", B_TRANSLATE("Project"),
				kProjectNavigator))
			.Add(SelectorButton("findSelector", B_TRANSLATE("Find"),
				kFindNavigator))
			.Add(SelectorButton("issuesSelector", B_TRANSLATE("Issues"),
				kIssuesNavigator))
			.Add(SelectorButton("breakpointsSelector",
				B_TRANSLATE("Breakpoints"), kBreakpointsNavigator))
			.Add(SelectorButton("debugSelector", B_TRANSLATE("Debug"),
				kDebugNavigator))
		.End()
		.Add(fCardView);

	BLayoutBuilder::Cards<>(fCardView)
		.Add(fProjectNavigator)
		.Add(new (std::nothrow) FindNavigatorView())
		.Add(fIssuesNavigator)
		.Add(fBreakpointsNavigator)
		.Add(fDebugNavigator)
		.SetVisibleItem(kProjectNavigator);
}


void
NavigatorView::ShowNavigator(int32 index)
{
	if (index < 0 || index >= kNavigatorCount)
		return;

	fCardView->CardLayout()->SetVisibleItem(index);
}


int32
NavigatorView::VisibleNavigator() const
{
	return fCardView->CardLayout()->VisibleIndex();
}


ProjectNavigatorView*
NavigatorView::ProjectNavigator() const
{
	return fProjectNavigator;
}


IssuesNavigatorView*
NavigatorView::IssuesNavigator() const
{
	return fIssuesNavigator;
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
