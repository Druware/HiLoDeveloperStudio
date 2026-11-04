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
#include <vector>

#include "IconButtons.h"
#include "Messages.h"
#include "SchemeMenu.h"
#include "ToolBarIcons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ToolBarView"


ToolBarView::ToolBarView()
	:
	BGroupView("toolBar", B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
{
	// Not in radio mode and not labelled from the marked item, so that the
	// commands below the schemes neither take the mark nor the label.
	fSchemeMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE("Scheme"), false,
		false);
	FillSchemeMenu(fSchemeMenu, std::vector<std::string>());
	fSchemeField = new (std::nothrow) BMenuField("scheme", NULL,
		fSchemeMenu);
	fSchemeField->SetExplicitMaxSize(BSize(240, B_SIZE_UNSET));
	SetActiveScheme("", false);

	// The buttons are as tall as the scheme field.
	const float height = IconButtonHeight();

	BButton* buildButton = NewIconButton("build",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Build),
		B_TRANSLATE_COMMENT("Build",
			"Tool bar button: build the program without running it"),
		kMsgBuild, height);
	BButton* runButton = NewIconButton("run",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Run),
		B_TRANSLATE_COMMENT("Run", "Tool bar button: run the program"),
		kMsgRun, height);
	fStopButton = NewIconButton("stop",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Stop),
		B_TRANSLATE_COMMENT("Stop",
			"Tool bar button: stop the program, build or tests"),
		kMsgStop, height);
	SetStopEnabled(false);
	BButton* debugButton = NewIconButton("debug",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Debug),
		B_TRANSLATE_COMMENT("Debug",
			"Tool bar button: run the program in the debugger"),
		kMsgDebug, height);

	fActivityView = new (std::nothrow) BStringView("activity",
		B_TRANSLATE_COMMENT("Ready", "Activity status: nothing is running"));
	fActivityView->SetTruncation(B_TRUNCATE_END);
	fActivityView->SetAlignment(B_ALIGN_CENTER);
	// The activity text takes the slack of the tool bar, whatever its length.
	fActivityView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fActivityView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fNavigatorButton = NewIconButton("navigator",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Navigator),
		B_TRANSLATE("Navigator"), kMsgToggleNavigator, height);
	fDebugAreaButton = NewIconButton("debugArea",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::DebugArea),
		B_TRANSLATE("Debug Area"), kMsgToggleDebugArea, height);
	fInspectorButton = NewIconButton("inspector",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Inspector),
		B_TRANSLATE("Inspector"), kMsgToggleInspector, height);
	BButton* paneButtons[] = { fNavigatorButton, fDebugAreaButton,
		fInspectorButton };
	for (BButton* button : paneButtons) {
		if (button != NULL)
			button->SetBehavior(BButton::B_TOGGLE_BEHAVIOR);
	}

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(buildButton)
		.Add(runButton)
		.Add(fStopButton)
		.Add(debugButton)
		.Add(fSchemeField)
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
	FillSchemeMenu(fSchemeMenu, names);
	fSchemeMenu->SetTargetForItems(Window());
	SetActiveScheme("", false);
}


void
ToolBarView::SetActiveScheme(const char* name, bool canDelete)
{
	MarkActiveScheme(fSchemeMenu, name, canDelete);
	fSchemeName = fSchemeMenu->FindMarked() != NULL ? name : "";
	BMenuItem* label = fSchemeField->MenuItem();
	if (label != NULL) {
		label->SetLabel(fSchemeName.IsEmpty()
			? B_TRANSLATE("No Scheme") : fSchemeName.String());
	}
}


const char*
ToolBarView::SchemeName() const
{
	if (fSchemeName.IsEmpty())
		return B_TRANSLATE("No Scheme");
	return fSchemeName.String();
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
ToolBarView::SetStopEnabled(bool enabled)
{
	if (fStopButton != NULL)
		fStopButton->SetEnabled(enabled);
}

