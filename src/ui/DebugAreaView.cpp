/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugAreaView.h"

#include <Archivable.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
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
#include <TabView.h>
#include <TextControl.h>
#include <TextView.h>
#include <Window.h>
#include <image.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "IconButtons.h"
#include "Messages.h"
#include "ToolBarIcons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DebugAreaView"


enum {
	kDebugTab = 0,
	kTerminalTab = 1
};


enum {
	kMsgTerminalRestart		= 'dtRs'
};


static const char* const kTerminalSignature
	= "application/x-vnd.Haiku-Terminal";

// TermView keeps the range of its scroll bar in step with the history only
// for one given to SetScrollBar(), which is not virtual; it is looked up in
// the Terminal image, and called with the TermView as its this pointer.
static const char* const kSetScrollBarSymbol
	= "_ZN8TermView12SetScrollBarEP10BScrollBar";
typedef void (*SetScrollBarFunction)(void* termView, BScrollBar* scrollBar);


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


// The scroll bar of Terminal's own scroll view: it scrolls the TermView to
// the bar's value. BScrollBar scrolls its target by the difference from the
// target's bounds, which the TermView, keeping its own scroll offset, does
// not keep in step with the bar, so the stock bar does not reach the end.
class TerminalScrollBar : public BScrollBar {
public:
								TerminalScrollBar(BView* target);

	virtual	void				ValueChanged(float value);
};


TerminalScrollBar::TerminalScrollBar(BView* target)
	:
	BScrollBar(BRect(0, 0, B_V_SCROLL_BAR_WIDTH, 100), "terminalScrollBar",
		target, 0, 0, B_VERTICAL)
{
}


void
TerminalScrollBar::ValueChanged(float value)
{
	if (BView* target = Target())
		target->ScrollTo(0, value);
}


// The Terminal tab's terminal: the TermView of Haiku's Terminal,
// instantiated from the Terminal application as a replicant of it is, so
// that the shell behaves as in a Terminal window, with a vertical scroll
// bar over its history. The pane draws a 3D border, as a scroll view does,
// and has no layout of its own; it sizes its children, the TermView and its
// scroll bar, or a message, to the inside of the border.
class TerminalPane : public BView {
public:
								TerminalPane();
	virtual						~TerminalPane();

	virtual	void				DoLayout();
	virtual	void				Draw(BRect updateRect);

			void				SetDirectory(const char* directory);
			void				Start();
									// Starts the shell, unless one was
									// started in the directory already.
			void				Restart();
									// Ends the shell, if one runs, and
									// starts a new one.

private:
			void				_SetContent(BView* view,
									BScrollBar* scrollBar);
			void				_LayoutChildren();

			BView*				fContent;
			BScrollBar*			fScrollBar;
			BString				fDirectory;
			BString				fShellDirectory;
			bool				fStarted;
};


// Starts the terminal when its tab is selected.
class DebugAreaTabView : public BTabView {
public:
								DebugAreaTabView(TerminalPane* terminal);

	virtual	void				Select(int32 index);

private:
			TerminalPane*		fTerminal;
};


TerminalPane::TerminalPane()
	:
	BView("terminal", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
	fContent(NULL),
	fScrollBar(NULL),
	fStarted(false)
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetExplicitMinSize(BSize(200, 60));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
}


// The children go in the order _SetContent() needs, before BView deletes
// them in its own.
TerminalPane::~TerminalPane()
{
	_SetContent(NULL, NULL);
}


void
TerminalPane::DoLayout()
{
	BView::DoLayout();
	_LayoutChildren();
}


// The border BScrollView draws with B_FANCY_BORDER.
void
TerminalPane::Draw(BRect updateRect)
{
	BRect frame = Bounds();
	be_control_look->DrawBorder(this, frame, updateRect,
		ui_color(B_PANEL_BACKGROUND_COLOR), B_FANCY_BORDER);
}


void
TerminalPane::SetDirectory(const char* directory)
{
	fDirectory = directory != NULL ? directory : "";
}


// The shell is "sh -c" that changes to the directory, passed as $0 so that
// it needs no quoting, and then runs the user's login shell, as Terminal
// does. Without a project it starts in the home directory. A shell started
// before is ended.
void
TerminalPane::Start()
{
	if (fStarted && fShellDirectory == fDirectory)
		return;
	fStarted = true;
	fShellDirectory = fDirectory;

	const char* home = getenv("HOME");
	const char* directory = !fDirectory.IsEmpty() ? fDirectory.String()
		: home != NULL ? home : "/boot/home";

	// The TermView computes its columns and rows from the frame; a pane not
	// laid out yet gets a nominal one until DoLayout() sizes it.
	BRect frame = Bounds();
	if (!frame.IsValid() || frame.Width() < 50 || frame.Height() < 20)
		frame.Set(0, 0, 399, 199);
	// Inside the border and beside the scroll bar.
	frame.right -= B_V_SCROLL_BAR_WIDTH + 4;
	frame.bottom -= 4;

	BMessage archive;
	archive.AddString("class", "TermView");
	archive.AddString("add_on", kTerminalSignature);
	archive.AddString("_name", "termView");
	archive.AddRect("_frame", frame);
	archive.AddInt32("_resize_mode", B_FOLLOW_ALL);
	archive.AddInt32("_flags", B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE
		| B_PULSE_NEEDED);
	archive.AddBool("use_rect", true);
	const char* const arguments[] = {
		"/bin/sh", "-c",
		"cd -- \"$0\" 2>/dev/null; exec \"${SHELL:-/bin/bash}\" -l",
		directory
	};
	archive.AddInt32("argc", 4);
	for (const char* argument : arguments)
		archive.AddString("argv", argument);

	image_id image = -1;
	BArchivable* object = instantiate_object(&archive, &image);
	BView* termView = dynamic_cast<BView*>(object);
	if (termView == NULL) {
		delete object;
		BStringView* message = new (std::nothrow) BStringView(
			"terminalMessage",
			B_TRANSLATE("The Terminal could not be started."));
		if (message != NULL)
			message->SetAlignment(B_ALIGN_CENTER);
		_SetContent(message, NULL);
		return;
	}

	// Without the symbol the terminal has no scroll bar, as a bar whose
	// range nothing updates could not scroll.
	SetScrollBarFunction setScrollBar = NULL;
	if (image < 0 || get_image_symbol(image, kSetScrollBarSymbol,
			B_SYMBOL_TYPE_TEXT, (void**)&setScrollBar) != B_OK) {
		setScrollBar = NULL;
	}
	BScrollBar* scrollBar = NULL;
	if (setScrollBar != NULL) {
		scrollBar = new (std::nothrow) TerminalScrollBar(termView);
		// The this pointer of a member function is the whole object's.
		if (scrollBar != NULL)
			setScrollBar(dynamic_cast<void*>(object), scrollBar);
	}

	_SetContent(termView, scrollBar);
	if (Window() != NULL)
		termView->MakeFocus(true);
}


void
TerminalPane::Restart()
{
	fStarted = false;
	Start();
}


// Replaces the children; deleting a TermView ends its shell. The scroll bar
// lets go of the TermView before it is deleted, as a scroll bar clears its
// target's link to it when it is deleted itself.
void
TerminalPane::_SetContent(BView* view, BScrollBar* scrollBar)
{
	if (fScrollBar != NULL)
		fScrollBar->SetTarget((BView*)NULL);
	if (fContent != NULL) {
		fContent->RemoveSelf();
		delete fContent;
	}
	if (fScrollBar != NULL) {
		fScrollBar->RemoveSelf();
		delete fScrollBar;
	}

	fContent = view;
	fScrollBar = scrollBar;
	if (fContent != NULL)
		AddChild(fContent);
	if (fScrollBar != NULL)
		AddChild(fScrollBar);
	_LayoutChildren();
}


// Inside the 2 pixel border, as in a scroll view: the scroll bar along the
// right edge, over the border's inner line, and the content in the rest.
void
TerminalPane::_LayoutChildren()
{
	const BRect bounds = Bounds();
	if (!bounds.IsValid())
		return;

	BRect content = bounds.InsetByCopy(2, 2);
	if (fScrollBar != NULL) {
		const float left = bounds.right - 1 - B_V_SCROLL_BAR_WIDTH;
		fScrollBar->MoveTo(left, bounds.top + 1);
		fScrollBar->ResizeTo(B_V_SCROLL_BAR_WIDTH, bounds.Height() - 2);
		content.right = left - 1;
	}
	if (fContent != NULL && content.IsValid()) {
		fContent->MoveTo(content.LeftTop());
		fContent->ResizeTo(content.Width(), content.Height());
	}
}


DebugAreaTabView::DebugAreaTabView(TerminalPane* terminal)
	:
	BTabView("debugAreaTabs", B_WIDTH_FROM_LABEL),
	fTerminal(terminal)
{
}


void
DebugAreaTabView::Select(int32 index)
{
	BTabView::Select(index);
	if (index == kTerminalTab && fTerminal != NULL)
		fTerminal->Start();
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
		"variablesScroll", fVariablesView, 0, true, true, B_FANCY_BORDER);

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
		"consoleScroll", fConsoleView, 0, true, true, B_FANCY_BORDER);

	fInputControl = new (std::nothrow) BTextControl("consoleInput",
		B_TRANSLATE("Input:"), "", NULL);
	fInputControl->TextView()->AddFilter(new (std::nothrow) BMessageFilter(
		B_KEY_DOWN, &InputKeyFilter));

	BGroupView* debugPane = new (std::nothrow) BGroupView("debugPane",
		B_VERTICAL, 0);
	BLayoutBuilder::Group<>(debugPane)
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
				.AddGroup(B_VERTICAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS, 0,
						B_USE_HALF_ITEM_INSETS, B_USE_HALF_ITEM_INSETS)
					.Add(variablesScroll)
				.End()
			.End()
			.AddGroup(B_VERTICAL, 0, 2.0f)
				.AddGroup(B_HORIZONTAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS)
					.Add(consoleTitle)
					.AddGlue()
				.End()
				.AddGroup(B_VERTICAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS, 0,
						B_USE_HALF_ITEM_INSETS, 0)
					.Add(consoleScroll)
				.End()
				.AddGroup(B_HORIZONTAL, 0)
					.SetInsets(B_USE_HALF_ITEM_INSETS)
					.Add(fInputControl)
				.End()
			.End()
		.End();

	fTerminal = new (std::nothrow) TerminalPane();
	fRestartButton = NewIconButton("restartTerminal",
		HaikuCode::ToolBarIconData(HaikuCode::ToolBarIcon::Restart),
		B_TRANSLATE_COMMENT("Restart", "Terminal tab button: end the shell "
			"and start a new one in the project directory"),
		kMsgTerminalRestart, height);
	BGroupView* terminalTab = new (std::nothrow) BGroupView("terminalTab",
		B_VERTICAL, 0);
	BLayoutBuilder::Group<>(terminalTab)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.AddGlue()
			.Add(fRestartButton)
		.End()
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS, 0, B_USE_HALF_ITEM_INSETS,
				B_USE_HALF_ITEM_INSETS)
			.Add(fTerminal)
		.End();

	fTabView = new (std::nothrow) DebugAreaTabView(fTerminal);
	fTabView->SetBorder(B_NO_BORDER);
	// A tab view's maximum is its container's, which the panes would cap.
	fTabView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fTabView->AddTab(debugPane);
	fTabView->TabAt(kDebugTab)->SetLabel(B_TRANSLATE_COMMENT("Debug",
		"Debug area tab: the debugger's buttons, variables and console"));
	fTabView->AddTab(terminalTab);
	fTabView->TabAt(kTerminalTab)->SetLabel(B_TRANSLATE_COMMENT("Terminal",
		"Debug area tab: a shell in the project directory"));

	BLayoutBuilder::Group<>(this)
		.Add(fTabView);
}


void
DebugAreaView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fClearButton->SetTarget(this);
	fRestartButton->SetTarget(this);
}


void
DebugAreaView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgClearConsole:
			Clear();
			break;

		case kMsgTerminalRestart:
			fTerminal->Restart();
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


void
DebugAreaView::SetTerminalDirectory(const char* directory)
{
	fTerminal->SetDirectory(directory);
	if (fTabView->Selection() == kTerminalTab)
		fTerminal->Start();
}
