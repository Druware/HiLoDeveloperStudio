/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugAreaView.h"

#include <Button.h>
#include <Catalog.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MessageFilter.h>
#include <ScrollView.h>
#include <SplitView.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <Window.h>
#include <new>
#include <string.h>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DebugAreaView"


// Enter in the input field sends its text and clears it. BTextControl only
// invokes when the text changed since the last invocation, so the key is
// handled here instead (as in FindBar).
static filter_result
InputKeyFilter(BMessage* message, BHandler** target, BMessageFilter*)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK || bytes[0] != B_ENTER)
		return B_DISPATCH_MESSAGE;

	BTextView* textView = dynamic_cast<BTextView*>(*target);
	if (textView == NULL || textView->Window() == NULL)
		return B_DISPATCH_MESSAGE;

	BMessage input(kMsgConsoleInput);
	input.AddString("text", textView->Text());
	textView->Window()->PostMessage(&input);
	textView->SetText("");
	return B_SKIP_MESSAGE;
}


static BButton*
DebugButton(const char* name, const char* label, uint32 what)
{
	BButton* button = new (std::nothrow) BButton(name, label,
		new (std::nothrow) BMessage(what));
	if (button != NULL)
		button->SetEnabled(false);
	return button;
}


DebugAreaView::DebugAreaView()
	:
	BGroupView("debugArea", B_VERTICAL, 0)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fContinueButton = DebugButton("continue", B_TRANSLATE("Continue"),
		kMsgDebugContinue);
	fPauseButton = DebugButton("pause", B_TRANSLATE("Pause"),
		kMsgDebugPause);
	fStepOverButton = DebugButton("stepOver", B_TRANSLATE("Step Over"),
		kMsgDebugStepOver);
	fStepIntoButton = DebugButton("stepInto", B_TRANSLATE("Step Into"),
		kMsgDebugStepInto);
	fStepOutButton = DebugButton("stepOut", B_TRANSLATE("Step Out"),
		kMsgDebugStepOut);

	fClearButton = new (std::nothrow) BButton("clearConsole",
		B_TRANSLATE("Clear"), new (std::nothrow) BMessage(kMsgClearConsole));

	BStringView* variablesTitle = new (std::nothrow) BStringView(
		"variablesTitle", B_TRANSLATE("Variables"));
	variablesTitle->SetFont(be_bold_font);
	fVariablesView = new (std::nothrow) BListView("variables");
	fVariablesView->SetExplicitMinSize(BSize(120, 60));
	fVariablesView->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	BScrollView* variablesScroll = new (std::nothrow) BScrollView(
		"variablesScroll", fVariablesView, 0, true, true, B_NO_BORDER);

	BStringView* consoleTitle = new (std::nothrow) BStringView("consoleTitle",
		B_TRANSLATE("Console"));
	consoleTitle->SetFont(be_bold_font);

	fConsoleView = new (std::nothrow) BTextView("console");
	// A non-wrapping text view reports its longest line as its minimum
	// width; fixed limits keep the window from growing with the content.
	fConsoleView->SetExplicitMinSize(BSize(200, 60));
	fConsoleView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fConsoleView->SetStylable(false);
	fConsoleView->SetFontAndColor(be_fixed_font);
	fConsoleView->SetWordWrap(false);
	// SetWordWrap() scrolls the still unattached view by its left inset.
	fConsoleView->ScrollTo(B_ORIGIN);
	fConsoleView->MakeEditable(false);

	BScrollView* consoleScroll = new (std::nothrow) BScrollView(
		"consoleScroll", fConsoleView, 0, true, true, B_NO_BORDER);

	fInputControl = new (std::nothrow) BTextControl("consoleInput",
		B_TRANSLATE("Input:"), "", NULL);
	fInputControl->TextView()->AddFilter(new (std::nothrow) BMessageFilter(
		B_KEY_DOWN, &InputKeyFilter));

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fContinueButton)
			.Add(fPauseButton)
			.Add(fStepOverButton)
			.Add(fStepIntoButton)
			.Add(fStepOutButton)
			.AddGlue()
			.Add(fClearButton)
		.End()
		.AddSplit(B_HORIZONTAL, 0)
			.AddGroup(B_VERTICAL, 0, 1.0f)
				.AddGroup(B_HORIZONTAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS)
					.Add(variablesTitle)
					.AddGlue()
				.End()
				.Add(variablesScroll)
			.End()
			.AddGroup(B_VERTICAL, 0, 2.0f)
				.AddGroup(B_HORIZONTAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS)
					.Add(consoleTitle)
					.AddGlue()
				.End()
				.Add(consoleScroll)
				.AddGroup(B_HORIZONTAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS)
					.Add(fInputControl)
				.End()
			.End()
		.End();
}


void
DebugAreaView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fClearButton->SetTarget(this);
}


void
DebugAreaView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgClearConsole:
			Clear();
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
DebugAreaView::AppendLine(const char* line)
{
	fConsoleView->Insert(fConsoleView->TextLength(), line, strlen(line));
	fConsoleView->Insert(fConsoleView->TextLength(), "\n", 1);
	fConsoleView->ScrollToOffset(fConsoleView->TextLength());
}


void
DebugAreaView::Clear()
{
	fConsoleView->SetText("");
}


void
DebugAreaView::SetVariables(const std::vector<HaikuCode::Variable>& variables)
{
	ClearVariables();
	for (const HaikuCode::Variable& variable : variables) {
		BString label;
		label << variable.name.c_str() << " = " << variable.value.c_str();
		if (!variable.type.empty())
			label << "  (" << variable.type.c_str() << ")";
		BStringItem* item = new (std::nothrow) BStringItem(label.String());
		if (item != NULL && !fVariablesView->AddItem(item))
			delete item;
	}
}


void
DebugAreaView::ClearVariables()
{
	for (int32 i = fVariablesView->CountItems() - 1; i >= 0; i--)
		delete fVariablesView->RemoveItem(i);
}


void
DebugAreaView::SetDebugControlsEnabled(bool stopped, bool running)
{
	fContinueButton->SetEnabled(stopped);
	fStepOverButton->SetEnabled(stopped);
	fStepIntoButton->SetEnabled(stopped);
	fStepOutButton->SetEnabled(stopped);
	fPauseButton->SetEnabled(running);
}
