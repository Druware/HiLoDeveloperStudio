/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ToolBarView.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <new>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ToolBarView"


ToolBarView::ToolBarView()
	:
	BGroupView("toolBar", B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
{
	BButton* runButton = new (std::nothrow) BButton("run",
		B_TRANSLATE("\xE2\x96\xB6"), new (std::nothrow) BMessage(kMsgRun));
	BButton* stopButton = new (std::nothrow) BButton("stop",
		B_TRANSLATE("\xE2\x96\xA0"), new (std::nothrow) BMessage(kMsgStop));

	fSchemeMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE("Scheme"));
	_AddNoSchemeItem();
	BMenuField* schemeField = new (std::nothrow) BMenuField("scheme", NULL,
		fSchemeMenu);
	schemeField->SetExplicitMaxSize(BSize(240, B_SIZE_UNSET));

	fActivityView = new (std::nothrow) BStringView("activity",
		B_TRANSLATE("Ready"));
	fActivityView->SetTruncation(B_TRUNCATE_END);
	fActivityView->SetAlignment(B_ALIGN_CENTER);
	// The activity text takes the slack of the tool bar, whatever its length.
	fActivityView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fActivityView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BButton* navigatorButton = new (std::nothrow) BButton("navigator",
		B_TRANSLATE("Navigator"),
		new (std::nothrow) BMessage(kMsgToggleNavigator));
	BButton* debugAreaButton = new (std::nothrow) BButton("debugArea",
		B_TRANSLATE("Debug Area"),
		new (std::nothrow) BMessage(kMsgToggleDebugArea));
	BButton* inspectorButton = new (std::nothrow) BButton("inspector",
		B_TRANSLATE("Inspector"),
		new (std::nothrow) BMessage(kMsgToggleInspector));

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(runButton)
		.Add(stopButton)
		.Add(schemeField)
		.Add(fActivityView)
		.Add(navigatorButton)
		.Add(debugAreaButton)
		.Add(inspectorButton);
}


void
ToolBarView::SetActivity(const char* text)
{
	fActivityView->SetText(text);
}


void
ToolBarView::SetSchemes(const std::vector<std::string>& names)
{
	for (int32 i = fSchemeMenu->CountItems() - 1; i >= 0; i--)
		delete fSchemeMenu->RemoveItem(i);

	if (names.empty()) {
		_AddNoSchemeItem();
		return;
	}

	for (const std::string& name : names) {
		BMessage* message = new (std::nothrow) BMessage(kMsgSelectScheme);
		if (message != NULL)
			message->AddString("name", name.c_str());
		fSchemeMenu->AddItem(new (std::nothrow) BMenuItem(name.c_str(),
			message));
	}
	fSchemeMenu->SetTargetForItems(Window());
}


void
ToolBarView::SetActiveScheme(const char* name)
{
	BMenuItem* item = fSchemeMenu->FindItem(name);
	if (item != NULL)
		item->SetMarked(true);
}


const char*
ToolBarView::SchemeName() const
{
	BMenuItem* item = fSchemeMenu->FindMarked();
	if (item == NULL)
		return B_TRANSLATE("No Scheme");
	return item->Label();
}


void
ToolBarView::_AddNoSchemeItem()
{
	BMenuItem* item = new (std::nothrow) BMenuItem(B_TRANSLATE("No Scheme"),
		NULL);
	item->SetMarked(true);
	item->SetEnabled(false);
	fSchemeMenu->AddItem(item);
}
