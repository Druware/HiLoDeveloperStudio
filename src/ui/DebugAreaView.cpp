/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugAreaView.h"

#include <Button.h>
#include <Catalog.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <MessageFilter.h>
#include <OutlineListView.h>
#include <ScrollBar.h>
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

#include "IconButtons.h"
#include "Messages.h"
#include "ToolBarIcons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DebugAreaView"


// A row of the Variables pane and the gdb variable object behind it.
class VariableItem : public BStringItem {
public:
								VariableItem(const char* text, uint32 level,
									bool expanded, const char* object);

			const BString&		Object() const;

private:
			BString				fObject;
};


// The Variables pane: tells the window when a row is expanded or
// collapsed, so that the members are fetched from gdb.
class VariablesView : public BOutlineListView {
public:
								VariablesView();

protected:
	virtual	void				ExpandOrCollapse(BListItem* item,
									bool expand);
};


VariableItem::VariableItem(const char* text, uint32 level, bool expanded,
	const char* object)
	:
	BStringItem(text, level, expanded),
	fObject(object)
{
}


const BString&
VariableItem::Object() const
{
	return fObject;
}


VariablesView::VariablesView()
	:
	BOutlineListView("variables")
{
}


// Mouse clicks on the latch and the arrow keys both end up here.
void
VariablesView::ExpandOrCollapse(BListItem* item, bool expand)
{
	const bool changed = item->IsExpanded() != expand;
	BOutlineListView::ExpandOrCollapse(item, expand);

	VariableItem* row = dynamic_cast<VariableItem*>(item);
	if (!changed || row == NULL || row->Object().IsEmpty()
		|| Window() == NULL)
		return;

	BMessage message(kMsgDebugExpandVariable);
	message.AddString("object", row->Object());
	message.AddBool("expanded", expand);
	Window()->PostMessage(&message);
}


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


// An icon button of the row, disabled until the window enables it.
static BButton*
DebugButton(const char* name, HaikuCode::ToolBarIcon icon, const char* label,
	uint32 what, float height)
{
	BButton* button = NewIconButton(name, HaikuCode::ToolBarIconData(icon),
		label, what, height);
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

	// The row is a tool bar of icon buttons as tall as the main one's.
	const float height = IconButtonHeight();
	fContinueButton = DebugButton("continue",
		HaikuCode::ToolBarIcon::Continue, B_TRANSLATE("Continue"),
		kMsgDebugContinue, height);
	fPauseButton = DebugButton("pause", HaikuCode::ToolBarIcon::Pause,
		B_TRANSLATE("Pause"), kMsgDebugPause, height);
	fStepOverButton = DebugButton("stepOver",
		HaikuCode::ToolBarIcon::StepOver, B_TRANSLATE("Step Over"),
		kMsgDebugStepOver, height);
	fStepIntoButton = DebugButton("stepInto",
		HaikuCode::ToolBarIcon::StepInto, B_TRANSLATE("Step Into"),
		kMsgDebugStepInto, height);
	fStepOutButton = DebugButton("stepOut", HaikuCode::ToolBarIcon::StepOut,
		B_TRANSLATE("Step Out"), kMsgDebugStepOut, height);

	fClearButton = NewIconButton("clearConsole",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Clear),
		B_TRANSLATE_COMMENT("Clear", "Debug area button: clear the console"),
		kMsgClearConsole, height);

	BStringView* variablesTitle = new (std::nothrow) BStringView(
		"variablesTitle", B_TRANSLATE("Variables"));
	variablesTitle->SetFont(be_bold_font);
	fVariablesView = new (std::nothrow) VariablesView();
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


BString
DebugAreaView::ConsoleText() const
{
	return BString(fConsoleView->Text(), fConsoleView->TextLength());
}


void
DebugAreaView::SetVariables(const std::vector<HaikuCode::Variable>& variables)
{
	BScrollBar* scrollBar = fVariablesView->ScrollBar(B_VERTICAL);
	const float scroll = scrollBar != NULL ? scrollBar->Value() : 0;
	BString selected;
	VariableItem* current = dynamic_cast<VariableItem*>(
		fVariablesView->ItemAt(fVariablesView->CurrentSelection()));
	if (current != NULL)
		selected = current->Object();

	ClearVariables();
	VariableItem* select = NULL;
	for (const HaikuCode::Variable& variable : variables) {
		BString label;
		label << variable.name.c_str() << " = " << variable.value.c_str();
		if (!variable.type.empty())
			label << "  (" << variable.type.c_str() << ")";
		// Rows are added in display order: AddItem() places each under the
		// row before it of a lower level.
		VariableItem* item = new (std::nothrow) VariableItem(label.String(),
			variable.depth, variable.expandable && variable.expanded,
			variable.object.c_str());
		if (item == NULL || !fVariablesView->AddItem(item)) {
			delete item;
			continue;
		}
		if (!selected.IsEmpty() && selected == variable.object.c_str())
			select = item;

		// Until its members are fetched, a placeholder gives the row its
		// latch.
		if (variable.expandable && !variable.loaded) {
			BStringItem* loading = new (std::nothrow) BStringItem(
				B_TRANSLATE("Loading…"), variable.depth + 1);
			if (loading != NULL && !fVariablesView->AddItem(loading))
				delete loading;
		}
	}

	if (select != NULL && fVariablesView->IndexOf(select) >= 0)
		fVariablesView->Select(fVariablesView->IndexOf(select));
	if (scrollBar != NULL)
		scrollBar->SetValue(scroll);
}


void
DebugAreaView::ClearVariables()
{
	// From the last row of the full list: removing a row also deletes the
	// rows below it.
	for (int32 i = fVariablesView->FullListCountItems() - 1; i >= 0; i--)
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
