/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugAreaView.h"

#include <Archivable.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuItem.h>
#include <MessageFilter.h>
#include <OutlineListView.h>
#include <PopUpMenu.h>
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
#include <algorithm>
#include <image.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "IconButtons.h"
#include "Messages.h"
#include "ToolBarIcons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DebugAreaView"


// The Debug tab comes after them while a debug session runs.
enum {
	kOutputTab = 0,
	kTerminalTab = 1
};


enum {
	kVariablesTab = 0,
	kWatchesTab,
	kThreadsTab,
	kRegistersTab
};


enum {
	kMemoryTab = 0
};


enum {
	kMsgTerminalRestart		= 'dtRs',
	kMsgReadPressed			= 'dIRd',
	kMsgRegisterInvoked		= 'dIRg',
	kMsgAddWatchPressed		= 'dWAd',
	kMsgRemoveWatchPressed	= 'dWRm',
	kMsgWatchSelected		= 'dWSl'
};


// The bytes in a row of the memory dump.
static const size_t kMemoryBytesPerLine = 16;


static BString
NumberText(int32 number)
{
	BString text;
	text << number;
	return text;
}


static const char* const kTerminalSignature
	= "application/x-vnd.Haiku-Terminal";

// TermView keeps the range of its scroll bar in step with the history only
// for one given to SetScrollBar(), which is not virtual; it is looked up in
// the Terminal image, and called with the TermView as its this pointer.
static const char* const kSetScrollBarSymbol
	= "_ZN8TermView12SetScrollBarEP10BScrollBar";
typedef void (*SetScrollBarFunction)(void* termView, BScrollBar* scrollBar);


// A row of the Variables or Watches pane and the gdb variable object behind
// it.
class VariableItem : public BStringItem {
public:
								VariableItem(const char* text, uint32 level,
									bool expanded, const char* object,
									const char* name, int32 watchIndex,
									bool more = false);

			const BString&		Object() const;
			bool				IsMore() const;
									// The row after the children shown of
									// Object(), which has more.
			const BString&		Name() const;
									// The local's or member's name, or the
									// watch expression.
			int32				WatchIndex() const;
									// Of the watch expression of a root row
									// of the Watches pane, else -1.

private:
			BString				fObject;
			BString				fName;
			int32				fWatchIndex;
			bool				fMore;
};


// The Variables or the Watches pane: tells the window when a row is
// expanded or collapsed, so that the members are fetched from gdb, and
// when a more row is clicked or Enter is pressed on it. A local of the
// Variables pane can be added to the watches from its context menu; a
// watch is removed from its own, or with Delete or Backspace.
class VariablesView : public BOutlineListView {
public:
								VariablesView(const char* name, bool watches);

	virtual	void				KeyDown(const char* bytes, int32 numBytes);
	virtual	void				MouseDown(BPoint where);

			int32				SelectedWatch();
									// The watch index of the root of the
									// selected row, or -1.

protected:
	virtual	void				ExpandOrCollapse(BListItem* item,
									bool expand);

private:
			bool				_ShowMore(BListItem* item);

			bool				fWatches;
};


VariableItem::VariableItem(const char* text, uint32 level, bool expanded,
	const char* object, const char* name, int32 watchIndex, bool more)
	:
	BStringItem(text, level, expanded),
	fObject(object),
	fName(name),
	fWatchIndex(watchIndex),
	fMore(more)
{
}


bool
VariableItem::IsMore() const
{
	return fMore;
}


const BString&
VariableItem::Object() const
{
	return fObject;
}


const BString&
VariableItem::Name() const
{
	return fName;
}


int32
VariableItem::WatchIndex() const
{
	return fWatchIndex;
}


VariablesView::VariablesView(const char* name, bool watches)
	:
	BOutlineListView(name),
	fWatches(watches)
{
}


void
VariablesView::KeyDown(const char* bytes, int32 numBytes)
{
	if (bytes[0] == B_ENTER && _ShowMore(ItemAt(CurrentSelection())))
		return;

	const int32 watch = SelectedWatch();
	if (!fWatches || (bytes[0] != B_DELETE && bytes[0] != B_BACKSPACE)
		|| watch < 0 || Window() == NULL) {
		BOutlineListView::KeyDown(bytes, numBytes);
		return;
	}

	BMessage message(kMsgRemoveWatch);
	message.AddInt32("index", watch);
	Window()->PostMessage(&message);
}


// The secondary button selects the row and shows its menu: Add to Watches
// for a local, Remove Watch for a watch.
void
VariablesView::MouseDown(BPoint where)
{
	int32 buttons = 0;
	if (Window() != NULL && Window()->CurrentMessage() != NULL)
		Window()->CurrentMessage()->FindInt32("buttons", &buttons);
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
		if (!_ShowMore(ItemAt(IndexOf(where))))
			BOutlineListView::MouseDown(where);
		return;
	}

	const int32 index = IndexOf(where);
	VariableItem* item = dynamic_cast<VariableItem*>(ItemAt(index));
	if (item == NULL || item->IsMore())
		return;
	Select(index);

	BMessage* message = NULL;
	const char* label = NULL;
	if (fWatches) {
		const int32 watch = SelectedWatch();
		if (watch < 0)
			return;
		message = new (std::nothrow) BMessage(kMsgRemoveWatch);
		if (message != NULL)
			message->AddInt32("index", watch);
		label = B_TRANSLATE("Remove Watch");
	} else {
		// Members have no expression of their own here.
		if (item->OutlineLevel() != 0 || item->Name().IsEmpty())
			return;
		message = new (std::nothrow) BMessage(kMsgAddWatch);
		if (message != NULL)
			message->AddString("expression", item->Name());
		label = B_TRANSLATE("Add to Watches");
	}

	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("variable", false,
		false);
	if (menu == NULL) {
		delete message;
		return;
	}
	menu->AddItem(new (std::nothrow) BMenuItem(label, message));
	menu->SetTargetForItems(Window());
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


// A more row asks the window for the next children; true when the item was
// one.
bool
VariablesView::_ShowMore(BListItem* item)
{
	VariableItem* row = dynamic_cast<VariableItem*>(item);
	if (row == NULL || !row->IsMore())
		return false;
	if (Window() != NULL) {
		BMessage message(kMsgDebugShowMore);
		message.AddString("object", row->Object());
		Window()->PostMessage(&message);
	}
	return true;
}


int32
VariablesView::SelectedWatch()
{
	BListItem* item = ItemAt(CurrentSelection());
	while (item != NULL && item->OutlineLevel() > 0)
		item = Superitem(item);
	VariableItem* root = dynamic_cast<VariableItem*>(item);
	return root != NULL ? root->WatchIndex() : -1;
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


// A register's name, padded to a column, and its value; drawn in the
// failure color when the value changed since the last stop.
class RegisterItem : public BStringItem {
public:
								RegisterItem(const HiLo::Register& value);

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete);

private:
			bool				fChanged;
};


static BString
RegisterLabel(const HiLo::Register& value)
{
	BString label(value.name.c_str());
	while (label.CountChars() < 8)
		label << ' ';
	label << ' ' << value.value.c_str();
	return label;
}


RegisterItem::RegisterItem(const HiLo::Register& value)
	:
	BStringItem(RegisterLabel(value).String()),
	fChanged(value.changed)
{
}


void
RegisterItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	const rgb_color background = ui_color(IsSelected()
		? B_LIST_SELECTED_BACKGROUND_COLOR : B_LIST_BACKGROUND_COLOR);
	if (IsSelected() || complete) {
		owner->SetHighColor(background);
		owner->FillRect(frame);
	}
	owner->SetLowColor(background);

	rgb_color text = ui_color(IsSelected()
		? B_LIST_SELECTED_ITEM_TEXT_COLOR : B_LIST_ITEM_TEXT_COLOR);
	if (fChanged)
		text = ui_color(B_FAILURE_COLOR);
	owner->SetHighColor(text);
	owner->MovePenTo(frame.left + be_control_look->DefaultLabelSpacing(),
		frame.top + BaselineOffset());
	owner->DrawString(Text());
}


// "▸ 1  name — function (file:line)", the current thread marked.
static BString
ThreadLabel(const HiLo::DebugThread& thread)
{
	BString label(thread.current ? "\xE2\x96\xB8 " : "   ");
	label << thread.id.c_str() << "  "
		<< (thread.name.empty() ? thread.targetId.c_str()
			: thread.name.c_str());

	const HiLo::StackFrame& frame = thread.frame;
	if (!frame.function.empty() || !frame.address.empty()) {
		label << " \xE2\x80\x94 " << (frame.function.empty()
			? frame.address.c_str() : frame.function.c_str());
	}
	if (!frame.file.empty()) {
		const size_t slash = frame.file.rfind('/');
		label << " (" << frame.file.c_str()
				+ (slash == std::string::npos ? 0 : slash + 1)
			<< ":" << frame.line << ")";
	}
	return label;
}


// Fixed limits, so that neither the items nor their absence size the pane.
static BListView*
NewListView(const char* name)
{
	BListView* view = new (std::nothrow) BListView(name);
	view->SetExplicitMinSize(BSize(120, 60));
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	return view;
}


// A tab view inside the Debug tab; its maximum would otherwise be its
// container's, which the panes would cap.
static BTabView*
NewTabView(const char* name)
{
	BTabView* tabView = new (std::nothrow) BTabView(name, B_WIDTH_FROM_LABEL);
	tabView->SetBorder(B_NO_BORDER);
	tabView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	return tabView;
}


// The scroll view of a tab, inset as the panes were before the tabs.
static BGroupView*
TabContent(const char* name, BView* view)
{
	BGroupView* group = new (std::nothrow) BGroupView(name, B_VERTICAL, 0);
	BLayoutBuilder::Group<>(group)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(view);
	return group;
}


// Fills an outline with the rows, keeping the scroll position and the
// selected row. The root rows of the Watches pane are numbered as the
// watch expressions.
static void
FillVariables(BOutlineListView* view,
	const std::vector<HiLo::Variable>& variables, bool watches)
{
	BScrollBar* scrollBar = view->ScrollBar(B_VERTICAL);
	const float scroll = scrollBar != NULL ? scrollBar->Value() : 0;
	BString selected;
	int32 selectedWatch = -1;
	VariableItem* current = dynamic_cast<VariableItem*>(
		view->ItemAt(view->CurrentSelection()));
	if (current != NULL) {
		selected = current->Object();
		selectedWatch = current->WatchIndex();
	}

	// From the last row of the full list: removing a row also deletes the
	// rows below it.
	for (int32 i = view->FullListCountItems() - 1; i >= 0; i--)
		delete view->RemoveItem(i);

	VariableItem* select = NULL;
	int32 watchIndex = 0;
	for (const HiLo::Variable& variable : variables) {
		if (variable.more) {
			BString label;
			if (!variable.loaded)
				label = B_TRANSLATE("Loading…");
			else {
				const int32 next = std::min(HiLo::kVariableChildPage,
					variable.childCount - variable.shownChildren);
				label = B_TRANSLATE_COMMENT("Show %count% more (%shown% of "
					"%total%)…", "Variables and Watches tabs: the row "
					"after the elements shown of a large array");
				label.ReplaceFirst("%count%", NumberText(next).String());
				label.ReplaceFirst("%shown%",
					NumberText(variable.shownChildren).String());
				label.ReplaceFirst("%total%",
					NumberText(variable.childCount).String());
			}
			VariableItem* item = new (std::nothrow) VariableItem(
				label.String(), variable.depth, false,
				variable.object.c_str(), "", -1, true);
			if (item != NULL && !view->AddItem(item))
				delete item;
			continue;
		}

		BString label(variable.name.c_str());
		if (watches && variable.failed) {
			label << " \xE2\x80\x94 " << B_TRANSLATE_COMMENT(
				"cannot be evaluated here", "Watches tab: gdb cannot evaluate "
				"the expression at this stop");
		} else if (!variable.value.empty() || !variable.type.empty())
			label << " = " << variable.value.c_str();
		if (!variable.type.empty())
			label << "  (" << variable.type.c_str() << ")";
		const int32 watch = watches && variable.depth == 0
			? watchIndex++ : -1;
		// Rows are added in display order: AddItem() places each under the
		// row before it of a lower level.
		VariableItem* item = new (std::nothrow) VariableItem(label.String(),
			variable.depth, variable.expandable && variable.expanded,
			variable.object.c_str(), variable.name.c_str(), watch);
		if (item == NULL || !view->AddItem(item)) {
			delete item;
			continue;
		}
		if ((!selected.IsEmpty() && selected == variable.object.c_str())
			|| (selected.IsEmpty() && watch >= 0 && watch == selectedWatch))
			select = item;

		// Until its members are fetched, a placeholder gives the row its
		// latch.
		if (variable.expandable && !variable.loaded) {
			BStringItem* loading = new (std::nothrow) BStringItem(
				B_TRANSLATE("Loading…"), variable.depth + 1);
			if (loading != NULL && !view->AddItem(loading))
				delete loading;
		}
	}

	if (select != NULL && view->IndexOf(select) >= 0)
		view->Select(view->IndexOf(select));
	if (scrollBar != NULL)
		scrollBar->SetValue(scroll);
}


// Enter in the Watches tab's field adds the expression typed, as Add does,
// and clears the field.
static filter_result
WatchKeyFilter(BMessage* message, BHandler** target, BMessageFilter*)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK || bytes[0] != B_ENTER)
		return B_DISPATCH_MESSAGE;

	BTextView* textView = dynamic_cast<BTextView*>(*target);
	if (textView == NULL || textView->Window() == NULL)
		return B_DISPATCH_MESSAGE;

	BString expression(textView->Text());
	expression.Trim();
	if (!expression.IsEmpty()) {
		BMessage add(kMsgAddWatch);
		add.AddString("expression", expression);
		textView->Window()->PostMessage(&add);
		textView->SetText("");
	}
	return B_SKIP_MESSAGE;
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
DebugButton(const char* name, HiLo::ToolBarIcon icon, const char* label,
	uint32 what, float height)
{
	BButton* button = NewIconButton(name, HiLo::ToolBarIconData(icon),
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
	// The pane's limits are fixed and it places its children itself, so
	// nothing inside it may invalidate the layout around it. The TermView
	// adds and updates its size overlay on every resize, which would
	// otherwise relayout the window during a drag of the debug area's
	// splitter, from the splitter's old weights, and so snap it back.
	DisableLayoutInvalidation();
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
	BGroupView("debugArea", B_VERTICAL, 0),
	fDebugTab(NULL),
	fDebugShown(false),
	fPaused(false)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	// The row is a tool bar of icon buttons as tall as the main one's.
	const float height = IconButtonHeight();
	fContinueButton = DebugButton("continue",
		HiLo::ToolBarIcon::Continue, B_TRANSLATE("Continue"),
		kMsgDebugContinue, height);
	fPauseButton = DebugButton("pause", HiLo::ToolBarIcon::Pause,
		B_TRANSLATE("Pause"), kMsgDebugPause, height);
	fStepOverButton = DebugButton("stepOver",
		HiLo::ToolBarIcon::StepOver, B_TRANSLATE("Step Over"),
		kMsgDebugStepOver, height);
	fStepIntoButton = DebugButton("stepInto",
		HiLo::ToolBarIcon::StepInto, B_TRANSLATE("Step Into"),
		kMsgDebugStepInto, height);
	fStepOutButton = DebugButton("stepOut", HiLo::ToolBarIcon::StepOut,
		B_TRANSLATE("Step Out"), kMsgDebugStepOut, height);

	fClearButton = NewIconButton("clearConsole",
		HiLo::ToolBarIconData(HiLo::ToolBarIcon::Clear),
		B_TRANSLATE_COMMENT("Clear", "Debug area button: clear the console"),
		kMsgClearConsole, height);

	fVariablesView = new (std::nothrow) VariablesView("variables", false);
	fVariablesView->SetExplicitMinSize(BSize(120, 60));
	fVariablesView->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	BScrollView* variablesScroll = new (std::nothrow) BScrollView(
		"variablesScroll", fVariablesView, 0, true, true, B_FANCY_BORDER);

	fWatchesView = new (std::nothrow) VariablesView("watches", true);
	fWatchesView->SetExplicitMinSize(BSize(120, 60));
	fWatchesView->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fWatchesView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgWatchSelected));
	BScrollView* watchesScroll = new (std::nothrow) BScrollView(
		"watchesScroll", fWatchesView, 0, true, true, B_FANCY_BORDER);
	fWatchControl = new (std::nothrow) BTextControl("watchExpression",
		B_TRANSLATE("Watch:"), "", NULL);
	fWatchControl->SetToolTip(B_TRANSLATE("A variable or an expression, "
		"such as count, rect.Width() or buffer[i]"));
	fWatchControl->TextView()->AddFilter(new (std::nothrow) BMessageFilter(
		B_KEY_DOWN, &WatchKeyFilter));
	fAddWatchButton = new (std::nothrow) BButton("addWatch",
		B_TRANSLATE_COMMENT("Add", "Watches tab: add the expression typed"),
		new (std::nothrow) BMessage(kMsgAddWatchPressed));
	fRemoveWatchButton = new (std::nothrow) BButton("removeWatch",
		B_TRANSLATE_COMMENT("Remove", "Watches tab: remove the selected "
			"watch"), new (std::nothrow) BMessage(kMsgRemoveWatchPressed));
	BGroupView* watchesTab = new (std::nothrow) BGroupView("watchesTab",
		B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(watchesTab)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(watchesScroll)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.Add(fWatchControl)
			.Add(fAddWatchButton)
			.Add(fRemoveWatchButton)
		.End();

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

	fThreadsView = NewListView("threads");
	fThreadsView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgDebugThreadSelected));
	BScrollView* threadsScroll = new (std::nothrow) BScrollView(
		"threadsScroll", fThreadsView, 0, true, true, B_FANCY_BORDER);

	fRegistersView = NewListView("registers");
	BFont fixed(be_fixed_font);
	fRegistersView->SetFont(&fixed);
	fRegistersView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgRegisterInvoked));
	BScrollView* registersScroll = new (std::nothrow) BScrollView(
		"registersScroll", fRegistersView, 0, true, true, B_FANCY_BORDER);

	fAddressControl = new (std::nothrow) BTextControl("memoryAddress",
		B_TRANSLATE("Address:"), "",
		new (std::nothrow) BMessage(kMsgReadPressed));
	fAddressControl->SetToolTip(B_TRANSLATE("An address or an expression, "
		"such as &buffer or $sp"));
	fReadButton = new (std::nothrow) BButton("readMemory",
		B_TRANSLATE_COMMENT("Read", "Memory tab: read the memory at the "
			"address"), new (std::nothrow) BMessage(kMsgReadPressed));

	fMemoryView = new (std::nothrow) BTextView("memory");
	fMemoryView->SetExplicitMinSize(BSize(200, 60));
	fMemoryView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED,
		B_SIZE_UNLIMITED));
	fMemoryView->SetStylable(false);
	fMemoryView->SetFontAndColor(be_fixed_font);
	fMemoryView->SetWordWrap(false);
	// SetWordWrap() scrolls the still unattached view by its left inset.
	fMemoryView->ScrollTo(B_ORIGIN);
	fMemoryView->MakeEditable(false);
	BScrollView* memoryScroll = new (std::nothrow) BScrollView(
		"memoryScroll", fMemoryView, 0, true, true, B_FANCY_BORDER);

	fStateTabs = NewTabView("stateTabs");
	fStateTabs->AddTab(TabContent("variablesTab", variablesScroll));
	fStateTabs->TabAt(kVariablesTab)->SetLabel(B_TRANSLATE("Variables"));
	fStateTabs->AddTab(watchesTab);
	fStateTabs->TabAt(kWatchesTab)->SetLabel(B_TRANSLATE("Watches"));
	fStateTabs->AddTab(TabContent("threadsTab", threadsScroll));
	fStateTabs->TabAt(kThreadsTab)->SetLabel(B_TRANSLATE("Threads"));
	fStateTabs->AddTab(TabContent("registersTab", registersScroll));
	fStateTabs->TabAt(kRegistersTab)->SetLabel(B_TRANSLATE("Registers"));

	BGroupView* consoleTab = new (std::nothrow) BGroupView("consoleTab",
		B_VERTICAL, 0);
	BLayoutBuilder::Group<>(consoleTab)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.AddGlue()
			.Add(fClearButton)
		.End()
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS, 0, B_USE_HALF_ITEM_INSETS, 0)
			.Add(consoleScroll)
		.End()
		.AddGroup(B_HORIZONTAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fInputControl)
		.End();

	BGroupView* memoryTab = new (std::nothrow) BGroupView("memoryTab",
		B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(memoryTab)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.Add(fAddressControl)
			.Add(fReadButton)
		.End()
		.Add(memoryScroll);

	fOutputTabs = NewTabView("outputTabs");
	fOutputTabs->AddTab(memoryTab);
	fOutputTabs->TabAt(kMemoryTab)->SetLabel(B_TRANSLATE("Memory"));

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
		.End()
		.AddSplit(B_HORIZONTAL, 0)
			.Add(fStateTabs, 1.0f)
			.Add(fOutputTabs, 2.0f)
		.End();

	fTerminal = new (std::nothrow) TerminalPane();
	fRestartButton = NewIconButton("restartTerminal",
		HiLo::ToolBarIconData(HiLo::ToolBarIcon::Restart),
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
	fTabView->AddTab(consoleTab);
	fTabView->TabAt(kOutputTab)->SetLabel(B_TRANSLATE_COMMENT("Output",
		"Debug area tab: build and run output, and the debugger's console"));
	fTabView->AddTab(terminalTab);
	fTabView->TabAt(kTerminalTab)->SetLabel(B_TRANSLATE_COMMENT("Terminal",
		"Debug area tab: a shell in the project directory"));

	// Kept out of the tab view until SetDebugVisible(true); the tab then
	// owns the pane.
	fDebugTab = new (std::nothrow) BTab(debugPane);
	fDebugTab->SetLabel(B_TRANSLATE_COMMENT("Debug",
		"Debug area tab: the debugger's buttons, variables and console"));

	BLayoutBuilder::Group<>(this)
		.Add(fTabView);

	SetPaused(false);
	_UpdateWatchButtons();
}


DebugAreaView::~DebugAreaView()
{
	// A tab that is out of the tab view still owns the Debug pane.
	if (!fDebugShown)
		delete fDebugTab;
}


void
DebugAreaView::SetDebugVisible(bool visible)
{
	if (visible == fDebugShown || fDebugTab == NULL)
		return;

	fDebugShown = visible;
	if (visible) {
		fTabView->AddTab(fDebugTab->View(), fDebugTab);
		fTabView->Select(fTabView->CountTabs() - 1);
		return;
	}

	// The Terminal is not selected instead: that would start its shell.
	const int32 index = fTabView->CountTabs() - 1;
	if (fTabView->Selection() == index)
		fTabView->Select(kOutputTab);
	fTabView->RemoveTab(index);
}


void
DebugAreaView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fClearButton->SetTarget(this);
	fRestartButton->SetTarget(this);
	fThreadsView->SetTarget(Window());
	fRegistersView->SetTarget(this);
	fAddressControl->SetTarget(this);
	fReadButton->SetTarget(this);
	fWatchesView->SetTarget(this);
	fAddWatchButton->SetTarget(this);
	fRemoveWatchButton->SetTarget(this);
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

		case kMsgAddWatchPressed:
			_AddWatch();
			break;

		case kMsgRemoveWatchPressed:
		{
			const int32 watch = static_cast<VariablesView*>(fWatchesView)
				->SelectedWatch();
			if (watch < 0 || Window() == NULL)
				break;
			BMessage remove(kMsgRemoveWatch);
			remove.AddInt32("index", watch);
			Window()->PostMessage(&remove);
			break;
		}

		case kMsgWatchSelected:
			_UpdateWatchButtons();
			break;

		// gdb reads "$rsp" as the register's value, so the memory shown is
		// what the register points at; one that holds no address gets
		// gdb's message.
		case kMsgRegisterInvoked:
		{
			const int32 index = message->GetInt32("index", -1);
			if (index < 0 || index >= (int32)fRegisters.size())
				break;
			BString expression("$");
			expression << fRegisters[index].name.c_str();
			fAddressControl->SetText(expression.String());
			fOutputTabs->Select(kMemoryTab);
			BMessage read(kMsgReadPressed);
			MessageReceived(&read);
			break;
		}

		case kMsgReadPressed:
		{
			const BString expression = MemoryExpression();
			if (expression.IsEmpty() || !fPaused || Window() == NULL)
				break;
			BMessage read(kMsgDebugReadMemory);
			read.AddString("expression", expression);
			Window()->PostMessage(&read);
			break;
		}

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
DebugAreaView::SetVariables(const std::vector<HiLo::Variable>& variables)
{
	FillVariables(fVariablesView, variables, false);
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
DebugAreaView::SetWatches(const std::vector<HiLo::Variable>& watches)
{
	FillVariables(fWatchesView, watches, true);
	_UpdateWatchButtons();
}


void
DebugAreaView::ShowWatches()
{
	if (!fDebugShown)
		return;

	fTabView->Select(fTabView->CountTabs() - 1);
	fStateTabs->Select(kWatchesTab);
	fWatchControl->MakeFocus(true);
}


// The current thread is selected too; the window ignores the selection of
// the thread that is current already.
void
DebugAreaView::SetThreads(const std::vector<HiLo::DebugThread>& threads)
{
	for (int32 i = fThreadsView->CountItems() - 1; i >= 0; i--)
		delete fThreadsView->RemoveItem(i);
	fThreads = threads;
	int32 current = -1;
	for (const HiLo::DebugThread& thread : fThreads) {
		BStringItem* item = new (std::nothrow) BStringItem(
			ThreadLabel(thread).String());
		if (item == NULL || !fThreadsView->AddItem(item)) {
			delete item;
			continue;
		}
		if (thread.current)
			current = fThreadsView->CountItems() - 1;
	}
	if (current >= 0)
		fThreadsView->Select(current);
}


const HiLo::DebugThread*
DebugAreaView::ThreadAt(int32 index) const
{
	if (index < 0 || index >= (int32)fThreads.size())
		return NULL;
	return &fThreads[index];
}


// The same registers come at each stop: the list stays where it was.
void
DebugAreaView::SetRegisters(const std::vector<HiLo::Register>& registers)
{
	const float scroll = fRegistersView->Bounds().top;
	for (int32 i = fRegistersView->CountItems() - 1; i >= 0; i--)
		delete fRegistersView->RemoveItem(i);
	// The items and fRegisters stay in step, so that an index is both.
	fRegisters.clear();
	for (const HiLo::Register& value : registers) {
		RegisterItem* item = new (std::nothrow) RegisterItem(value);
		if (item == NULL || !fRegistersView->AddItem(item)) {
			delete item;
			continue;
		}
		fRegisters.push_back(value);
	}
	fRegistersView->ScrollTo(0, scroll);
}


void
DebugAreaView::SetMemory(const HiLo::MemoryBlock& memory)
{
	if (!memory.error.empty()) {
		BString text(B_TRANSLATE("Could not read the memory at "
			"%expression%: %error%"));
		text.ReplaceFirst("%expression%", memory.expression.c_str());
		text.ReplaceFirst("%error%", memory.error.c_str());
		_SetMemoryText(text.String());
		return;
	}
	if (memory.bytes.empty()) {
		_SetMemoryText(B_TRANSLATE("Nothing was read."));
		return;
	}

	BString text;
	for (const std::string& line
			: HiLo::MemoryDumpLines(memory, kMemoryBytesPerLine)) {
		text << line.c_str() << '\n';
	}
	_SetMemoryText(text.String());
}


void
DebugAreaView::SetPaused(bool paused)
{
	fPaused = paused;
	fReadButton->SetEnabled(paused);
	if (!paused) {
		_SetMemoryText(B_TRANSLATE("The memory can be read while the "
			"program is paused."));
	} else if (MemoryExpression().IsEmpty())
		_SetMemoryText("");
}


void
DebugAreaView::ClearThreadsAndRegisters()
{
	for (int32 i = fThreadsView->CountItems() - 1; i >= 0; i--)
		delete fThreadsView->RemoveItem(i);
	for (int32 i = fRegistersView->CountItems() - 1; i >= 0; i--)
		delete fRegistersView->RemoveItem(i);
	fThreads.clear();
	fRegisters.clear();
	_SetMemoryText("");
}


BString
DebugAreaView::MemoryExpression() const
{
	BString expression(fAddressControl->Text());
	expression.Trim();
	return expression;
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


bool
DebugAreaView::IsInTerminal(BView* view) const
{
	for (; view != NULL; view = view->Parent()) {
		if (view == fTerminal)
			return true;
	}
	return false;
}


void
DebugAreaView::_AddWatch()
{
	BString expression(fWatchControl->Text());
	expression.Trim();
	if (expression.IsEmpty() || Window() == NULL)
		return;

	BMessage add(kMsgAddWatch);
	add.AddString("expression", expression);
	Window()->PostMessage(&add);
	fWatchControl->SetText("");
}


void
DebugAreaView::_UpdateWatchButtons()
{
	fRemoveWatchButton->SetEnabled(
		static_cast<VariablesView*>(fWatchesView)->SelectedWatch() >= 0);
}


void
DebugAreaView::_SetMemoryText(const char* text)
{
	fMemoryView->SetText(text);
	fMemoryView->ScrollTo(B_ORIGIN);
}
