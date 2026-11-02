/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ToolBarView.h"

#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <IconUtils.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <algorithm>
#include <math.h>
#include <new>
#include <vector>

#include "Messages.h"
#include "ToolBarIcons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ToolBarView"


// The side of a button icon in pixels: 16 at the default 12 point font, as
// on the navigator's tabs, but no more than fits inside the frame and
// background insets of a button of the given height (a BSize height, one
// less than the pixels).
static float
ToolBarIconSize(float buttonHeight)
{
	float left, top, right, bottom;
	be_control_look->GetInsets(BControlLook::B_BUTTON_FRAME,
		BControlLook::B_BUTTON_BACKGROUND, 0, left, top, right, bottom);
	return std::min(ceilf(be_plain_font->Size() * 4.0f / 3.0f),
		buttonHeight + 1 - top - bottom);
}


// Returns NULL when the icon cannot be rendered.
static BBitmap*
CreateToolBarIcon(HaikuCode::ToolBarIcon icon, float size)
{
	const std::vector<uint8_t> data = HaikuCode::ToolBarIconData(icon);
	if (data.empty())
		return NULL;

	BBitmap* bitmap = new (std::nothrow) BBitmap(BRect(0, 0, size - 1,
		size - 1), B_RGBA32);
	if (bitmap == NULL)
		return NULL;

	if (bitmap->InitCheck() != B_OK
		|| BIconUtils::GetVectorIcon(data.data(), data.size(), bitmap)
			!= B_OK) {
		delete bitmap;
		return NULL;
	}
	return bitmap;
}


// An icon-only button, square at the given height, with the label as its
// tool tip; it shows the label instead when the icon cannot be rendered.
static BButton*
CreateToolBarButton(const char* name, HaikuCode::ToolBarIcon icon,
	const char* label, uint32 what, float height)
{
	BButton* button = new (std::nothrow) BButton(name, NULL,
		new (std::nothrow) BMessage(what));
	if (button == NULL)
		return NULL;

	BBitmap* bitmap = CreateToolBarIcon(icon, ToolBarIconSize(height));
	if (bitmap != NULL && button->SetIcon(bitmap) == B_OK)
		button->SetExplicitSize(BSize(height, height));
	else {
		button->SetLabel(label);
		button->SetExplicitSize(BSize(B_SIZE_UNSET, height));
	}
	// SetIcon() keeps a copy.
	delete bitmap;

	button->SetToolTip(label);
	return button;
}


ToolBarView::ToolBarView()
	:
	BGroupView("toolBar", B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
{
	fSchemeMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE("Scheme"));
	_AddNoSchemeItem();
	BMenuField* schemeField = new (std::nothrow) BMenuField("scheme", NULL,
		fSchemeMenu);
	schemeField->SetExplicitMaxSize(BSize(240, B_SIZE_UNSET));

	// The buttons are as tall as the scheme field. Its preferred size only
	// depends on its fonts and the control look, so it is valid before the
	// field is attached to the window.
	const float height = schemeField->PreferredSize().height;

	BButton* runButton = CreateToolBarButton("run",
		HaikuCode::ToolBarIcon::Run, B_TRANSLATE("Run"), kMsgRun, height);
	BButton* stopButton = CreateToolBarButton("stop",
		HaikuCode::ToolBarIcon::Stop, B_TRANSLATE("Stop"), kMsgStop,
		height);
	BButton* debugButton = CreateToolBarButton("debug",
		HaikuCode::ToolBarIcon::Debug, B_TRANSLATE("Debug"), kMsgDebug,
		height);

	fActivityView = new (std::nothrow) BStringView("activity",
		B_TRANSLATE("Ready"));
	fActivityView->SetTruncation(B_TRUNCATE_END);
	fActivityView->SetAlignment(B_ALIGN_CENTER);
	// The activity text takes the slack of the tool bar, whatever its length.
	fActivityView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fActivityView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fNavigatorButton = CreateToolBarButton("navigator",
		HaikuCode::ToolBarIcon::Navigator, B_TRANSLATE("Navigator"),
		kMsgToggleNavigator, height);
	fDebugAreaButton = CreateToolBarButton("debugArea",
		HaikuCode::ToolBarIcon::DebugArea, B_TRANSLATE("Debug Area"),
		kMsgToggleDebugArea, height);
	fInspectorButton = CreateToolBarButton("inspector",
		HaikuCode::ToolBarIcon::Inspector, B_TRANSLATE("Inspector"),
		kMsgToggleInspector, height);
	BButton* paneButtons[] = { fNavigatorButton, fDebugAreaButton,
		fInspectorButton };
	for (BButton* button : paneButtons) {
		if (button != NULL)
			button->SetBehavior(BButton::B_TOGGLE_BEHAVIOR);
	}

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(runButton)
		.Add(stopButton)
		.Add(debugButton)
		.Add(schemeField)
		.Add(fActivityView)
		.Add(fNavigatorButton)
		.Add(fDebugAreaButton)
		.Add(fInspectorButton);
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
ToolBarView::SetPanesVisible(bool navigator, bool debugArea, bool inspector)
{
	// SetValue() does not invoke the buttons.
	if (fNavigatorButton != NULL)
		fNavigatorButton->SetValue(navigator ? B_CONTROL_ON : B_CONTROL_OFF);
	if (fDebugAreaButton != NULL)
		fDebugAreaButton->SetValue(debugArea ? B_CONTROL_ON : B_CONTROL_OFF);
	if (fInspectorButton != NULL)
		fInspectorButton->SetValue(inspector ? B_CONTROL_ON : B_CONTROL_OFF);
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
