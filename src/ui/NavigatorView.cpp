/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NavigatorView.h"

#include <CardLayout.h>
#include <CardView.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Window.h>
#include <new>

#include "BreakpointsNavigatorView.h"
#include "DebugNavigatorView.h"
#include "FindNavigatorView.h"
#include "IssuesNavigatorView.h"
#include "Messages.h"
#include "ProjectNavigatorView.h"
#include "SourceControlNavigatorView.h"
#include "SymbolsNavigatorView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NavigatorView"


NavigatorView::NavigatorView()
	:
	BGroupView("navigator", B_VERTICAL, 0)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	// In the order of the enum, which is also the order of the cards.
	const char* labels[kNavigatorCount] = {
		B_TRANSLATE("Project"),
		B_TRANSLATE("Source Control"),
		B_TRANSLATE("Symbols"),
		B_TRANSLATE("Find"),
		B_TRANSLATE("Issues"),
		B_TRANSLATE("Debug"),
		B_TRANSLATE("Breakpoints")
	};
	fSelectorMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE("Navigator"));
	for (int32 i = 0; i < kNavigatorCount; i++) {
		BMessage* message = new (std::nothrow) BMessage(kMsgShowNavigator);
		if (message != NULL)
			message->AddInt32("index", i);
		fSelectorMenu->AddItem(new (std::nothrow) BMenuItem(labels[i],
			message));
	}

	BMenuField* selector = new (std::nothrow) BMenuField("navigatorSelector",
		NULL, fSelectorMenu);
	// A menu field's maximum is its preferred size; letting the selector
	// stretch keeps it from capping the width of the pane.
	selector->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	// Nor may the labels widen it; a narrow field truncates them.
	selector->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));

	fCardView = new (std::nothrow) BCardView("navigatorCards");
	fProjectNavigator = new (std::nothrow) ProjectNavigatorView();
	fSourceControlNavigator = new (std::nothrow) SourceControlNavigatorView();
	fSymbolsNavigator = new (std::nothrow) SymbolsNavigatorView();
	fFindNavigator = new (std::nothrow) FindNavigatorView();
	fIssuesNavigator = new (std::nothrow) IssuesNavigatorView();
	fDebugNavigator = new (std::nothrow) DebugNavigatorView();
	fBreakpointsNavigator = new (std::nothrow) BreakpointsNavigatorView();

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(selector)
		.End()
		.Add(fCardView);

	BLayoutBuilder::Cards<>(fCardView)
		.Add(fProjectNavigator)
		.Add(fSourceControlNavigator)
		.Add(fSymbolsNavigator)
		.Add(fFindNavigator)
		.Add(fIssuesNavigator)
		.Add(fDebugNavigator)
		.Add(fBreakpointsNavigator);

	ShowNavigator(kProjectNavigator);
}


void
NavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	// Menu items can only target a handler that has a looper.
	fSelectorMenu->SetTargetForItems(Window());
}


// Also marks the selector item, so that the field's label follows
// keyboard shortcuts and switches made by the window.
void
NavigatorView::ShowNavigator(int32 index)
{
	if (index < 0 || index >= kNavigatorCount)
		return;

	fCardView->CardLayout()->SetVisibleItem(index);
	BMenuItem* item = fSelectorMenu->ItemAt(index);
	if (item != NULL)
		item->SetMarked(true);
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
