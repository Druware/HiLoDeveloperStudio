/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatNavigatorView.h"

#include <Alert.h>
#include <AppDefs.h>
#include <Button.h>
#include <Catalog.h>
#include <DateTimeFormat.h>
#include <Font.h>
#include <GraphicsDefs.h>
#include <InterfaceDefs.h>
#include <Invoker.h>
#include <LayoutBuilder.h>
#include <Looper.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>
#include <Window.h>
#include <algorithm>
#include <math.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "BuildRunner.h"
#include "ChatHistory.h"
#include "IconButtons.h"
#include "MarkdownPreviewView.h"
#include "PluralText.h"
#include "Settings.h"
#include "SettingsDirectory.h"
#include "ToolBarIcons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ChatNavigatorView"


enum {
	kMsgChatOutput			= 'chOu',
		// string "line"
	kMsgChatFinished		= 'chFn',
		// int32 "exit_code"
	kMsgChatRender			= 'chRd',
	kMsgChatSend			= 'chSn',
	kMsgChatStop			= 'chSp',
	kMsgChatNew				= 'chNw',
	kMsgChatApply			= 'chAp',
	kMsgChatReject			= 'chRj',
	kMsgChatInputChanged	= 'chIc',
	kMsgChatMode			= 'chMd',
		// int32 "mode", a HiLo::ChatMode
	kMsgChatRunAction		= 'chRa',
	kMsgChatDenyAction		= 'chDa',
	kMsgChatAllowOnce		= 'chAo',
	kMsgChatAllowForChat	= 'chAc',
	kMsgChatDenyRead		= 'chDr',
	kMsgChatAutoAnswer		= 'chAa',
		// int32 "which", the button of the Auto alert (0: Use Auto);
		// bool "send", the alert stood before a Send
	kMsgChatCommandOutput	= 'chCo',
		// string "line"
	kMsgChatCommandFinished	= 'chCf',
		// int32 "exit_code"
	kMsgChatCommandTimeout	= 'chCt',
	kMsgChatCommandKill		= 'chCk',
	kMsgChatSendStop		= 'chSS',
		// The Send/Stop button: Send when idle, Stop during a turn.
	kMsgChatHistory			= 'chHi',
	kMsgChatOpenConversation = 'chOc',
		// string "path"
	kMsgChatDeleteConversation = 'chDc',
	kMsgChatDeleteConfirmed	= 'chDC',
		// int32 "which" (1: Delete), string "path"
	kMsgChatCompact			= 'chCz'
};


// The most saved conversations the Saved Conversations menu lists.
static const size_t kMaxListedConversations = 30;


// The modes in the order of the Mode menu, which is the order of rising
// autonomy.
static const HiLo::ChatMode kModes[] = {
	HiLo::ChatMode::Plan,
	HiLo::ChatMode::Ask,
	HiLo::ChatMode::Allow,
	HiLo::ChatMode::Auto
};


// While a reply streams, the transcript is rendered at most this often.
static const bigtime_t kRenderDelay = 150000;
// The most of the Console that build_output returns.
static const size_t kConsoleToolBytes = 64 * 1024;
// ProcessRunner's exit code when the program cannot be executed.
static const int32 kExitNotExecutable = 127;
// How long a command may outlive its SIGTERM before it is killed.
static const bigtime_t kCommandKillDelay = 3000000;
// The most of a running command's output that is kept; the result holds
// the last kMaxToolResultBytes of it.
static const size_t kCommandOutputBytes = HiLo::kMaxToolResultBytes
	+ 4096;

// The tool results this view writes, which Claude reads; like those of the
// core, they are not translated.
static const char* const kInvalidJsonResult
	= "The tool input was not valid JSON.";
static const char* const kRejectedResult = "The user rejected this change.";
static const char* const kStoppedResult = "The user stopped this turn.";
static const char* const kBuildStoppedResult
	= "The build was stopped before it finished.";
static const char* const kCleanStoppedResult
	= "The clean was stopped before it finished.";
static const char* const kTestsStoppedResult
	= "The test run was stopped before it finished.";
static const char* const kCommandStoppedResult
	= "The user stopped the command before it finished.";
static const char* const kNoSummaryHint = "build_output shows the Console "
	"with the output of the build or of the test runner.";
static const char* const kNotUtf8Result
	= "The file is not UTF-8 text; it may be a binary file.";


// The message field: Enter sends, Shift+Enter inserts a newline. Every edit
// tells the navigator, which enables Send.
class ChatInputView : public BTextView {
public:
								ChatInputView(BHandler* target);

	virtual	void				KeyDown(const char* bytes, int32 numBytes);

protected:
	virtual	void				InsertText(const char* text, int32 length,
									int32 offset, const text_run_array* runs);
	virtual	void				DeleteText(int32 fromOffset, int32 toOffset);

private:
			void				_Notify(uint32 what);

			BHandler*			fTarget;
};


ChatInputView::ChatInputView(BHandler* target)
	:
	BTextView("chatInput"),
	fTarget(target)
{
}


void
ChatInputView::KeyDown(const char* bytes, int32 numBytes)
{
	if (numBytes == 1 && bytes[0] == B_ENTER && IsEditable()) {
		int32 modifierKeys = (int32)modifiers();
		BMessage* message = Window() != NULL ? Window()->CurrentMessage()
			: NULL;
		if (message != NULL)
			message->FindInt32("modifiers", &modifierKeys);
		if ((modifierKeys & B_SHIFT_KEY) == 0) {
			_Notify(kMsgChatSend);
			return;
		}
	}

	BTextView::KeyDown(bytes, numBytes);
}


void
ChatInputView::InsertText(const char* text, int32 length, int32 offset,
	const text_run_array* runs)
{
	BTextView::InsertText(text, length, offset, runs);
	_Notify(kMsgChatInputChanged);
}


void
ChatInputView::DeleteText(int32 fromOffset, int32 toOffset)
{
	BTextView::DeleteText(fromOffset, toOffset);
	_Notify(kMsgChatInputChanged);
}


void
ChatInputView::_Notify(uint32 what)
{
	BLooper* looper = Looper();
	if (looper != NULL)
		looper->PostMessage(what, fTarget);
}


static const char*
ReadyText()
{
	return B_TRANSLATE_COMMENT("Ready", "Chat status: nothing is running");
}


static const char*
StoppedText()
{
	return B_TRANSLATE_COMMENT("Stopped",
		"Chat status: the user stopped the turn");
}


// The notice on code an LLM generated, which the user sees and the model
// never does.
static const char*
LlmNoticeText()
{
	return B_TRANSLATE("Any code generated by the LLM cannot be committed to "
		"the Haiku core project under current rules.");
}


// The notice at the top of the navigator: LlmNoticeText(), wrapped, in a
// warning colour on the panel background. It cannot be selected, focused
// or dismissed, and it is never part of the conversation.
class ChatNoticeView : public BTextView {
public:
								ChatNoticeView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				MouseDown(BPoint where);

private:
			void				_ApplyColors();
};


ChatNoticeView::ChatNoticeView()
	:
	BTextView("chatNotice", B_WILL_DRAW | B_FRAME_EVENTS)
{
	SetFlags(Flags() & ~B_NAVIGABLE);
	SetStylable(false);
	SetWordWrap(true);
	MakeEditable(false);
	MakeSelectable(false);
	SetInsets(6, 3, 6, 3);
	// Its text width may not size the navigator pane; read-only, it is as
	// tall as its wrapped text.
	SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	SetText(LlmNoticeText());
	_ApplyColors();
}


void
ChatNoticeView::AttachedToWindow()
{
	BTextView::AttachedToWindow();
	_ApplyColors();
}


// The view colours follow the palette by themselves; the text run's colour
// does not, so it is mixed again when the palette changes.
void
ChatNoticeView::MessageReceived(BMessage* message)
{
	BTextView::MessageReceived(message);
	if (message->what == B_COLORS_UPDATED)
		_ApplyColors();
}


// A click neither selects the text nor takes the focus.
void
ChatNoticeView::MouseDown(BPoint)
{
}


// A dimmed failure red: red mixed with the dark text colour of a light
// palette, a salmon with the light one of a dark palette.
void
ChatNoticeView::_ApplyColors()
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetLowUIColor(B_PANEL_BACKGROUND_COLOR);
	const rgb_color color = mix_color(ui_color(B_FAILURE_COLOR),
		ui_color(B_PANEL_TEXT_COLOR), 128);
	SetFontAndColor(be_plain_font, B_FONT_ALL, &color);
}


static const char*
ModeLabel(HiLo::ChatMode mode)
{
	switch (mode) {
		case HiLo::ChatMode::Plan:
			return B_TRANSLATE_COMMENT("Plan", "Chat mode: Claude only reads "
				"and answers with a plan");
		case HiLo::ChatMode::Ask:
			return B_TRANSLATE_COMMENT("Ask", "Chat mode: builds, test runs "
				"and changes are approved first");
		case HiLo::ChatMode::Allow:
			return B_TRANSLATE_COMMENT("Allow", "Chat mode: builds and tests "
				"run, changes are reviewed");
		case HiLo::ChatMode::Auto:
			return B_TRANSLATE_COMMENT("Auto", "Chat mode: nothing asks");
	}
	return "";
}


static const char*
ModeToolTip(HiLo::ChatMode mode)
{
	switch (mode) {
		case HiLo::ChatMode::Plan:
			return B_TRANSLATE("Plan: Claude reads and searches the project "
				"and answers with a plan; it cannot build, run the tests or "
				"propose changes.");
		case HiLo::ChatMode::Ask:
			return B_TRANSLATE("Ask: Claude asks before each build and test "
				"run; you review each proposed change.");
		case HiLo::ChatMode::Allow:
			return B_TRANSLATE("Allow: builds and test runs start without "
				"asking; you review each proposed change.");
		case HiLo::ChatMode::Auto:
			return B_TRANSLATE("Auto: nothing asks; files outside the project "
				"are read freely, each proposed change is applied at once, and "
				"Undo reverts it in an open tab.");
	}
	return "";
}


static BString
FailedText(const char* error)
{
	BString text(B_TRANSLATE("The request failed: %error%"));
	text.ReplaceFirst("%error%", error);
	return text;
}


static BString
NumberText(int32 number)
{
	BString text;
	text << number;
	return text;
}


static bool
IsBlank(const char* text, int32 length)
{
	for (int32 i = 0; i < length; i++) {
		if (text[i] != ' ' && text[i] != '\t' && text[i] != '\n'
			&& text[i] != '\r') {
			return false;
		}
	}
	return true;
}


// The length of the well-formed UTF-8 sequence at text[index], or 0 when
// the bytes there are not one (RFC 3629: no overlong forms, surrogates or
// code points above U+10FFFF).
static size_t
Utf8SequenceLength(const std::string& text, size_t index)
{
	const unsigned char lead = text[index];
	if (lead < 0x80)
		return 1;

	size_t length;
	uint32 codePoint;
	uint32 minimum;
	if (lead >= 0xC2 && lead <= 0xDF) {
		length = 2;
		codePoint = lead & 0x1F;
		minimum = 0x80;
	} else if (lead >= 0xE0 && lead <= 0xEF) {
		length = 3;
		codePoint = lead & 0x0F;
		minimum = 0x800;
	} else if (lead >= 0xF0 && lead <= 0xF4) {
		length = 4;
		codePoint = lead & 0x07;
		minimum = 0x10000;
	} else
		return 0;

	if (index + length > text.size())
		return 0;
	for (size_t i = 1; i < length; i++) {
		const unsigned char next = text[index + i];
		if ((next & 0xC0) != 0x80)
			return 0;
		codePoint = (codePoint << 6) | (next & 0x3F);
	}
	if (codePoint < minimum || codePoint > 0x10FFFF
		|| (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
		return 0;
	}
	return length;
}


static bool
IsValidUtf8(const std::string& text)
{
	for (size_t index = 0; index < text.size();) {
		const size_t length = Utf8SequenceLength(text, index);
		if (length == 0)
			return false;
		index += length;
	}
	return true;
}


// The text with every byte that is not part of well-formed UTF-8 replaced
// by U+FFFD. The JSON writer passes bytes through, and the API rejects a
// request that is not UTF-8; as the messages are never changed, one such
// tool result would make every later request of the conversation fail.
static std::string
ValidUtf8(const std::string& text)
{
	if (IsValidUtf8(text))
		return text;

	std::string valid;
	valid.reserve(text.size());
	for (size_t index = 0; index < text.size();) {
		const size_t length = Utf8SequenceLength(text, index);
		if (length == 0) {
			valid += "\xEF\xBF\xBD";
			index++;
			continue;
		}
		valid.append(text, index, length);
		index += length;
	}
	return valid;
}


// A value for a transcript note, with the ASCII punctuation that Markdown
// gives a meaning escaped, so that a path or query shows as it is.
static BString
MarkdownEscaped(const std::string& text)
{
	static const char* const kSpecial = "\\`*_[]<>#!|~&";
	BString escaped;
	for (char c : text) {
		if (c != '\0' && strchr(kSpecial, c) != NULL)
			escaped << '\\';
		escaped << c;
	}
	return escaped;
}


static float
LineHeight(const BFont* font)
{
	font_height height;
	font->GetHeight(&height);
	return ceilf(height.ascent + height.descent + height.leading);
}


ChatHost::~ChatHost()
{
}


ChatNavigatorView::ChatNavigatorView()
	:
	BGroupView("chatNavigator", B_VERTICAL, 0),
	fHost(NULL),
	fRunner(NULL),
	fRenderRunner(NULL),
	fFollowEnd(false),
	fHasProject(false),
	fState(kIdle),
	fStopRequested(false),
	fGeneration(0),
	fRequestGeneration(0),
	fRequestRunning(false),
	fRequestDeferred(false),
	fCompacting(false),
	fCompletions(false),
	fHttpStatus(0),
	fProposalShown(false),
	fApprovalShown(false),
	fMode(HiLo::kDefaultChatMode),
	fPermissionShown(false),
	fAutoAlertOpen(false),
	fAutoConfirmed(false),
	fCommandRunner(NULL),
	fCommandTimer(NULL),
	fCommandKillTimer(NULL),
	fCommandTimeout(0),
	fCommandTimedOut(false)
{
	fNoticeView = new (std::nothrow) ChatNoticeView();
	fModelView = new (std::nothrow) BStringView("chatModel", "");
	// Neither the text width nor its maximum may size the navigator pane.
	fModelView->SetTruncation(B_TRUNCATE_MIDDLE);
	fModelView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fModelView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fTranscript = new (std::nothrow) MarkdownPreviewView(B_FANCY_BORDER);

	fProposalTitleView = new (std::nothrow) BStringView("proposalTitle", "");
	fProposalTitleView->SetFont(be_bold_font);
	// Neither the text width nor its maximum may size the navigator pane.
	fProposalTitleView->SetTruncation(B_TRUNCATE_MIDDLE);
	fProposalTitleView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fProposalTitleView->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	// Read-only, so that it is as tall as its wrapped text.
	fProposalDescriptionView
		= new (std::nothrow) BTextView("proposalDescription");
	fProposalDescriptionView->SetStylable(false);
	fProposalDescriptionView->SetWordWrap(true);
	fProposalDescriptionView->MakeEditable(false);
	fProposalDescriptionView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	// Without scroll bars: the scroll view gives it the 3D border of the
	// other text views.
	BScrollView* descriptionScroll = new (std::nothrow) BScrollView(
		"proposalDescriptionScroll", fProposalDescriptionView, 0, false,
		false, B_FANCY_BORDER);

	const float fixedLine = LineHeight(be_fixed_font);
	fDiffView = new (std::nothrow) BTextView("proposalDiff");
	// A non-wrapping text view reports its longest line as its minimum
	// width; fixed limits keep the pane from growing with the diff.
	fDiffView->SetExplicitMinSize(BSize(100, 4 * fixedLine));
	fDiffView->SetExplicitPreferredSize(BSize(200, 10 * fixedLine));
	fDiffView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fDiffView->SetStylable(false);
	fDiffView->SetFontAndColor(be_fixed_font);
	fDiffView->SetWordWrap(false);
	// SetWordWrap() scrolls the still unattached view by its left inset.
	fDiffView->ScrollTo(B_ORIGIN);
	fDiffView->MakeEditable(false);
	BScrollView* diffScroll = new (std::nothrow) BScrollView(
		"proposalDiffScroll", fDiffView, 0, true, true);
	// About ten lines of the diff, so that a typical hunk needs no
	// scrolling; the frame is what the scroll view adds to its target's
	// size, its border and the horizontal scroll bar.
	const float diffFrame = diffScroll->MinSize().height
		- fDiffView->MinSize().height;
	diffScroll->SetExplicitMinSize(BSize(B_SIZE_UNSET,
		10 * fixedLine + diffFrame));

	fApplyButton = new (std::nothrow) BButton("apply",
		B_TRANSLATE_COMMENT("Apply", "Button: apply the proposed change"),
		new (std::nothrow) BMessage(kMsgChatApply));
	fRejectButton = new (std::nothrow) BButton("reject",
		B_TRANSLATE_COMMENT("Reject", "Button: reject the proposed change"),
		new (std::nothrow) BMessage(kMsgChatReject));

	BGroupView* proposalPanel = new (std::nothrow) BGroupView(
		"proposalPanel", B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(proposalPanel)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fProposalTitleView)
		.Add(descriptionScroll)
		.Add(diffScroll)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.AddGlue()
			.Add(fRejectButton)
			.Add(fApplyButton)
		.End();
	fProposalPanel = proposalPanel;

	// A build or test run that waits for the user in Ask mode.
	fApprovalTitleView = new (std::nothrow) BStringView("approvalTitle", "");
	fApprovalTitleView->SetFont(be_bold_font);
	fApprovalTitleView->SetTruncation(B_TRUNCATE_END);
	fApprovalTitleView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fApprovalTitleView->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fRunButton = new (std::nothrow) BButton("runAction",
		B_TRANSLATE_COMMENT("Run", "Button: run the build or tests Claude "
			"asked for"),
		new (std::nothrow) BMessage(kMsgChatRunAction));
	fDenyButton = new (std::nothrow) BButton("denyAction",
		B_TRANSLATE_COMMENT("Deny", "Button: do not run the build or tests "
			"Claude asked for"),
		new (std::nothrow) BMessage(kMsgChatDenyAction));
	// The command line of a run_command, wrapped, up to about five lines;
	// the tool tip has all of it. Hidden for builds and test runs.
	fApprovalDetailView = new (std::nothrow) BTextView("approvalDetail");
	fApprovalDetailView->SetStylable(false);
	fApprovalDetailView->SetFontAndColor(be_fixed_font);
	fApprovalDetailView->SetWordWrap(true);
	fApprovalDetailView->MakeEditable(false);
	fApprovalDetailView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fApprovalDetailView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED,
		5 * fixedLine + 8));
	// Shown and hidden with it, as its parent.
	BScrollView* approvalDetailScroll = new (std::nothrow) BScrollView(
		"approvalDetailScroll", fApprovalDetailView, 0, false, false,
		B_FANCY_BORDER);

	BGroupView* approvalPanel = new (std::nothrow) BGroupView(
		"approvalPanel", B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(approvalPanel)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fApprovalTitleView)
		.Add(approvalDetailScroll)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.AddGlue()
			.Add(fDenyButton)
			.Add(fRunButton)
		.End();
	fApprovalPanel = approvalPanel;

	// A read of a file outside the project that waits for the user: the
	// tool, and the full physical path that would be read. No button is
	// the default, so that a key press allows nothing.
	fPermissionTitleView = new (std::nothrow) BStringView("permissionTitle",
		"");
	fPermissionTitleView->SetFont(be_bold_font);
	fPermissionTitleView->SetTruncation(B_TRUNCATE_END);
	fPermissionTitleView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fPermissionTitleView->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	// Read-only, so that it is as tall as its wrapped text, up to about
	// five lines; the tool tip has the whole path.
	fPermissionPathView = new (std::nothrow) BTextView("permissionPath");
	fPermissionPathView->SetStylable(false);
	fPermissionPathView->SetFontAndColor(be_fixed_font);
	fPermissionPathView->SetWordWrap(true);
	fPermissionPathView->MakeEditable(false);
	fPermissionPathView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fPermissionPathView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED,
		5 * fixedLine + 8));
	BScrollView* permissionPathScroll = new (std::nothrow) BScrollView(
		"permissionPathScroll", fPermissionPathView, 0, false, false,
		B_FANCY_BORDER);
	fDenyReadButton = new (std::nothrow) BButton("denyRead",
		B_TRANSLATE_COMMENT("Deny", "Button: do not let Claude read the file"),
		new (std::nothrow) BMessage(kMsgChatDenyRead));
	fAllowOnceButton = new (std::nothrow) BButton("allowOnce",
		B_TRANSLATE_COMMENT("Allow Once", "Button: let Claude read this file "
			"this one time"),
		new (std::nothrow) BMessage(kMsgChatAllowOnce));
	fAllowForChatButton = new (std::nothrow) BButton("allowForChat",
		B_TRANSLATE_COMMENT("Allow for This Chat", "Button: let Claude read "
			"this file until the conversation ends"),
		new (std::nothrow) BMessage(kMsgChatAllowForChat));

	BGroupView* permissionPanel = new (std::nothrow) BGroupView(
		"permissionPanel", B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(permissionPanel)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fPermissionTitleView)
		.Add(permissionPathScroll)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.AddGlue()
			.Add(fDenyReadButton)
			.Add(fAllowOnceButton)
			.Add(fAllowForChatButton)
		.End();
	fPermissionPanel = permissionPanel;

	BPopUpMenu* modeMenu = new (std::nothrow) BPopUpMenu("mode");
	for (HiLo::ChatMode mode : kModes) {
		BMessage* message = new (std::nothrow) BMessage(kMsgChatMode);
		if (message == NULL)
			continue;
		message->AddInt32("mode", (int32)mode);
		BMenuItem* item = new (std::nothrow) BMenuItem(ModeLabel(mode),
			message);
		if (item == NULL) {
			delete message;
			continue;
		}
		item->SetMarked(mode == fMode);
		modeMenu->AddItem(item);
	}
	fModeField = new (std::nothrow) BMenuField("chatMode",
		B_TRANSLATE_COMMENT("Mode:", "Chat: label of the mode menu"),
		modeMenu);
	fModeField->SetToolTip(ModeToolTip(fMode));

	// About three lines, with the text view's insets.
	const float plainLine = LineHeight(be_plain_font);
	fInputView = new (std::nothrow) ChatInputView(this);
	fInputView->SetExplicitMinSize(BSize(60, 3 * plainLine + 8));
	fInputView->SetExplicitPreferredSize(BSize(120, 3 * plainLine + 8));
	fInputView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fInputView->SetStylable(false);
	fInputView->SetWordWrap(true);
	BScrollView* inputScroll = new (std::nothrow) BScrollView(
		"chatInputScroll", fInputView, 0, false, true);

	// Icon buttons as tall as the tool bar's; one of them sends, or stops
	// while a turn runs (_UpdateControls() swaps its icon).
	fIconButtonHeight = IconButtonHeight();
	fSendStopShowsStop = false;
	fSendStopButton = NewIconButton("sendStop",
		HiLo::ToolBarIconData(HiLo::ToolBarIcon::Send),
		B_TRANSLATE_COMMENT("Send", "Button: send the message to Claude"),
		kMsgChatSendStop, fIconButtonHeight);
	fNewButton = NewIconButton("newConversation",
		HiLo::ToolBarIconData(HiLo::ToolBarIcon::NewConversation),
		B_TRANSLATE("New Conversation"), kMsgChatNew, fIconButtonHeight);
	fHistoryButton = NewIconButton("history",
		HiLo::ToolBarIconData(HiLo::ToolBarIcon::History),
		B_TRANSLATE("Saved Conversations"), kMsgChatHistory,
		fIconButtonHeight);
	fCompactButton = NewIconButton("compact",
		HiLo::ToolBarIconData(HiLo::ToolBarIcon::Compact),
		B_TRANSLATE("Compact Conversation"), kMsgChatCompact,
		fIconButtonHeight);

	fStatusView = new (std::nothrow) BStringView("chatStatus", "");
	// Neither the text width nor its maximum may size the navigator pane.
	fStatusView->SetTruncation(B_TRUNCATE_END);
	fStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	// The notice stays on top, outside the scrolling transcript, with and
	// without a project; the transcript takes the height the rest does not
	// need.
	BLayoutBuilder::Group<>(this)
		.Add(fNoticeView, 0.0f)
		.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING, 1.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS, B_USE_HALF_ITEM_INSETS,
				B_USE_HALF_ITEM_INSETS, 0)
			.Add(fModelView, 0.0f)
			.Add(fTranscript, 1.0f)
		.End()
		.Add(fProposalPanel, 0.0f)
		.Add(fApprovalPanel, 0.0f)
		.Add(fPermissionPanel, 0.0f)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING, 0.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(inputScroll, 1.0f)
			.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING, 0.0f)
				.Add(fSendStopButton)
				.AddGlue()
				.Add(fNewButton)
				.Add(fHistoryButton)
				.Add(fCompactButton)
			.End()
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING, 0.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fModeField, 0.0f)
			.Add(fStatusView, 1.0f)
		.End();

	fProposalPanel->Hide();
	fApprovalPanel->Hide();
	approvalDetailScroll->Hide();
	fApprovalDetailShown = false;
	fPermissionPanel->Hide();
	_SetStatus(B_TRANSLATE("No project"));
	_UpdateControls();
}


ChatNavigatorView::~ChatNavigatorView()
{
	delete fRenderRunner;
	delete fCommandTimer;
	delete fCommandKillTimer;
	// Stops a command that still runs and waits for it.
	delete fCommandRunner;
	// Waits for the runner thread; a curl still running is stopped.
	delete fRunner;
	HiLo::RemoveChatRequestFiles(fRequestFiles);
}


void
ChatNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fApplyButton->SetTarget(this);
	fRejectButton->SetTarget(this);
	fRunButton->SetTarget(this);
	fDenyButton->SetTarget(this);
	fDenyReadButton->SetTarget(this);
	fAllowOnceButton->SetTarget(this);
	fAllowForChatButton->SetTarget(this);
	fModeField->Menu()->SetTargetForItems(this);
	fSendStopButton->SetTarget(this);
	fNewButton->SetTarget(this);
	fHistoryButton->SetTarget(this);
	fCompactButton->SetTarget(this);

	// A messenger to a view needs the view's looper.
	if (fRunner == NULL)
		fRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	if (fCommandRunner == NULL)
		fCommandRunner = new (std::nothrow) BuildRunner(BMessenger(this));
}


void
ChatNavigatorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgChatOutput:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK)
				_RequestOutput(line);
			break;
		}

		case kMsgChatFinished:
			_RequestFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgChatRender:
			// The runner fired. _Render() does not delete it while it waits
			// to follow the end after the layout, so it is deleted here.
			delete fRenderRunner;
			fRenderRunner = NULL;
			_Render();
			fFollowEnd = false;
			break;

		case kMsgChatSend:
			_Send();
			break;

		case kMsgChatStop:
			_Stop();
			break;

		case kMsgChatSendStop:
			if (fState != kIdle)
				_Stop();
			else
				_Send();
			break;

		case kMsgChatHistory:
			_ShowHistoryMenu();
			break;

		case kMsgChatOpenConversation:
		{
			const char* path;
			if (message->FindString("path", &path) == B_OK)
				_OpenConversation(path);
			break;
		}

		case kMsgChatDeleteConversation:
			_AskDeleteConversation();
			break;

		case kMsgChatDeleteConfirmed:
		{
			const char* path;
			if (message->GetInt32("which", 0) == 1
				&& message->FindString("path", &path) == B_OK) {
				_DeleteConversation(path);
			}
			break;
		}

		case kMsgChatNew:
			_ResetConversation();
			break;

		case kMsgChatCompact:
			if (fState == kIdle && fHasProject && fHost != NULL)
				_StartCompaction(true);
			break;

		case kMsgChatApply:
			_Decide(true);
			break;

		case kMsgChatReject:
			_Decide(false);
			break;

		case kMsgChatInputChanged:
			_UpdateControls();
			break;

		case kMsgChatMode:
		{
			int32 mode;
			if (message->FindInt32("mode", &mode) != B_OK)
				break;
			// Auto is confirmed first, every time it is chosen.
			if ((HiLo::ChatMode)mode == HiLo::ChatMode::Auto
				&& fMode != HiLo::ChatMode::Auto) {
				_ConfirmAuto(false);
			} else
				_SetMode((HiLo::ChatMode)mode);
			break;
		}

		case kMsgChatRunAction:
			_Approve(true);
			break;

		case kMsgChatDenyAction:
			_Approve(false);
			break;

		case kMsgChatDenyRead:
			_Permit(kDenyRead);
			break;

		case kMsgChatAllowOnce:
			_Permit(kAllowOnce);
			break;

		case kMsgChatAllowForChat:
			_Permit(kAllowForChat);
			break;

		case kMsgChatAutoAnswer:
			_AutoAnswered(message->GetInt32("which", 1) == 0,
				message->GetBool("send", false));
			break;

		case kMsgChatCommandOutput:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK)
				_CommandOutput(line);
			break;
		}

		case kMsgChatCommandFinished:
			_CommandFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgChatCommandTimeout:
			delete fCommandTimer;
			fCommandTimer = NULL;
			if (fState == kRunningAction && fAction == "command") {
				fCommandTimedOut = true;
				_StopCommand();
			}
			break;

		case kMsgChatCommandKill:
			delete fCommandKillTimer;
			fCommandKillTimer = NULL;
			if (fCommandRunner != NULL && fCommandRunner->IsRunning())
				fCommandRunner->KillHard();
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
ChatNavigatorView::SetHost(ChatHost* host)
{
	fHost = host;
	if (fHost == NULL)
		return;

	// An Auto mode kept in the settings is confirmed at the first Send, not
	// here: a window that is not used for the chat shows no alert.
	fMode = fHost->ChatMode();
	_MarkMode(fMode);
	_UpdateModelLine();
}


void
ChatNavigatorView::SetProject(const HiLo::Project& project)
{
	if (fHasProject && project.directory == fProject.directory) {
		// A save of the project: list_files sees its files now, and the
		// conversation stays.
		fProject = project;
		return;
	}

	if (fHasProject)
		_ResetConversation();
	fHasProject = true;
	fProject = project;
	if (fHost != NULL) {
		fSession.SetModel(fHost->ChatModel().String());
		fSession.SetEndpoint(fHost->ChatEndpointId());
	}
	_ApplyEndpoint();
	_SetStatus(ReadyText());
	_UpdateControls();
}


void
ChatNavigatorView::Clear()
{
	_ResetConversation();
	fHasProject = false;
	fProject = HiLo::Project();
	_SetStatus(B_TRANSLATE("No project"));
	_UpdateControls();
}


void
ChatNavigatorView::FocusInput()
{
	fInputView->MakeFocus(true);
}


void
ChatNavigatorView::BuildFinished(bool stopped, int32 exitCode, int32 errors,
	int32 warnings)
{
	if (fState != kRunningAction || (fAction != "build" && fAction != "clean"))
		return;

	const bool clean = fAction == "clean";
	std::string content;
	bool isError = false;
	BString note;
	if (stopped) {
		content = clean ? kCleanStoppedResult : kBuildStoppedResult;
		isError = true;
		note = clean ? B_TRANSLATE("The clean was stopped")
			: B_TRANSLATE("The build was stopped");
	} else {
		content = HiLo::BuildOutcomeText(fAction, exitCode, errors,
			warnings);
		if (clean && exitCode == 0)
			note = B_TRANSLATE("Cleaned the project");
		else if (clean) {
			note = B_TRANSLATE("The clean failed (exit code %code%)");
			note.ReplaceFirst("%code%", NumberText(exitCode).String());
		} else {
			note = exitCode == 0
				? B_TRANSLATE("The build succeeded (%errors%, %warnings%)")
				: B_TRANSLATE("The build failed (%errors%, %warnings%)");
			note.ReplaceFirst("%errors%", PluralText(
				B_TRANSLATE("{0, plural, one{# error} other{# errors}}"),
				errors).String());
			note.ReplaceFirst("%warnings%", PluralText(
				B_TRANSLATE("{0, plural, one{# warning} other{# warnings}}"),
				warnings).String());
		}
	}
	_ActionFinished(content, isError, note);
}


void
ChatNavigatorView::TestsFinished(bool stopped, int32 exitCode, int32 passed,
	int32 failed, int32 errors)
{
	if (fState != kRunningAction || fAction != "tests")
		return;

	std::string content;
	bool isError = false;
	BString note;
	if (stopped) {
		content = kTestsStoppedResult;
		isError = true;
		note = B_TRANSLATE("The test run was stopped");
	} else if (passed < 0) {
		content = HiLo::TestOutcomeText(exitCode, passed, failed,
			errors) + "\n" + kNoSummaryHint;
		note = B_TRANSLATE("The test run ended without a summary (exit code "
			"%code%)");
		note.ReplaceFirst("%code%", NumberText(exitCode).String());
	} else {
		content = HiLo::TestOutcomeText(exitCode, passed, failed,
			errors);
		note = B_TRANSLATE("Ran the tests: %passed% passed, %failed% failed, "
			"%errors% errors");
		note.ReplaceFirst("%passed%", NumberText(passed).String());
		note.ReplaceFirst("%failed%", NumberText(failed).String());
		note.ReplaceFirst("%errors%", NumberText(errors).String());
	}
	_ActionFinished(content, isError, note);
}


bool
ChatNavigatorView::IsBusy() const
{
	return fState != kIdle;
}


void
ChatNavigatorView::ChatSettingsChanged()
{
	// An endpoint's context window may have changed; the limit is not
	// part of the requests, so the conversation takes it at once.
	_ApplyCompactionLimit();
	_UpdateModelLine();
}


// Stops the turn and forgets the conversation, with the files allowed for
// it; a curl or an action that still runs ends unheard.
void
ChatNavigatorView::_ResetConversation()
{
	fGeneration++;
	fRequestDeferred = false;
	if (fRequestRunning && fRunner != NULL)
		fRunner->Stop();
	if (fState == kRunningAction && fAction == "command")
		_StopCommand();
	else if (fState == kRunningAction && fHost != NULL)
		fHost->StopChatAction();

	fState = kIdle;
	fStopRequested = false;
	fCompacting = false;
	fActionCallId.clear();
	fAction.clear();
	_HideProposal();
	_HideApproval();
	_HidePermission();
	fReadGrants.Clear();
	fSession.Clear();
	// The next turn saves to a new file.
	fConversationPath.clear();
	fParser = HiLo::SseParser();
	_ResetAssemblers();
	_Render();
	_SetStatus(fHasProject ? ReadyText() : B_TRANSLATE("No project"));
	_UpdateControls();
}


void
ChatNavigatorView::_Send()
{
	if (!fHasProject || fState != kIdle || fHost == NULL
		|| IsBlank(fInputView->Text(), fInputView->TextLength())) {
		return;
	}
	// An Auto mode the settings kept is confirmed before this window first
	// sends in it; the text stays in the field until then.
	if (fMode == HiLo::ChatMode::Auto && !fAutoConfirmed) {
		_ConfirmAuto(true);
		return;
	}

	// A model chosen in the settings applies from the next conversation;
	// a conversation stays with the model and the endpoint it started
	// with.
	if (fSession.Messages().empty()) {
		fSession.SetModel(fHost->ChatModel().String());
		fSession.SetEndpoint(fHost->ChatEndpointId());
		_ApplyEndpoint();
	}
	// The mode's note goes to Claude with the first text of a conversation
	// and again after the mode changed.
	fSession.AddUserMessage(ValidUtf8(std::string(fInputView->Text(),
		fInputView->TextLength())), HiLo::ChatModeNote(fMode));
	fInputView->SetText("");
	fStopRequested = false;
	_Render();
	fTranscript->ScrollToBottom();
	_StartRequest();
}


// Stop ends the turn without another request: curl is stopped and its end
// reports the stop, a build or test run is stopped as Product > Stop does
// and its end reports it, and a proposal that waits is answered at once.
void
ChatNavigatorView::_Stop()
{
	switch (fState) {
		case kIdle:
			return;

		case kRequesting:
			fStopRequested = true;
			if (fRequestDeferred) {
				// Nothing was sent yet.
				fRequestDeferred = false;
				_StopTurn();
				return;
			}
			if (fRunner != NULL)
				fRunner->Stop();
			break;

		case kRunningAction:
			fStopRequested = true;
			if (fAction == "command")
				_StopCommand();
			else if (fHost != NULL)
				fHost->StopChatAction();
			break;

		case kAwaitingDecision:
		{
			BString note(B_TRANSLATE("Change to %path%: stopped"));
			note.ReplaceFirst("%path%",
				MarkdownEscaped(fProposal.path).String());
			fSession.SetToolNote(fProposalCallId, note.String());
			_StopPendingCalls();
			_EndTurn(StoppedText());
			_Render();
			return;
		}

		case kAwaitingApproval:
		case kAwaitingPermission:
			// The waiting build, test run or read is answered as not run.
			_StopPendingCalls();
			_EndTurn(StoppedText());
			_Render();
			return;
	}
	_UpdateControls();
}


// The system prompt for the conversation's endpoint: only the Anthropic
// API's model is told it is Claude. With the skills, which are loaded
// again here, and the tools, it is set before a conversation's first
// request and is not changed during it, so that the prompt cache stays
// valid.
void
ChatNavigatorView::_ApplyEndpoint()
{
	if (!fHasProject)
		return;
	_LoadSkills();
	_ApplyCompactionLimit();
	fSession.SetTools(HiLo::ChatToolDefinitions(!fSkills.empty()));
	fSession.SetSystemPrompt(HiLo::ChatSystemPrompt(fProject.name,
		fProject.directory, fSession.Endpoint().empty()
			? "Claude" : "an AI assistant")
		+ HiLo::ChatInstructionsPrompt(fInstructions)
		+ HiLo::ChatSkillsPrompt(fSkills));
}


// The size from which the conversation is compacted, from the context
// window and the reply limit of its model: one of ChatModels() for the
// Anthropic API, the endpoint's for an endpoint; kCompactionTokens when the
// window is not known.
void
ChatNavigatorView::_ApplyCompactionLimit()
{
	int64 window = 0;
	int64 replyLimit = 0;
	const std::string endpointId = fSession.Endpoint();
	HiLo::ChatEndpoint endpoint;
	if (endpointId.empty()) {
		window = HiLo::ChatModelContextTokens(fSession.Model());
		replyLimit = HiLo::ChatRequestOptions().maxTokens;
	} else if (fHost != NULL
		&& fHost->FindChatEndpoint(endpointId, endpoint)) {
		window = endpoint.contextTokens;
		replyLimit = endpoint.maxTokens;
	}
	fSession.SetCompactionLimit(HiLo::ChatCompactionLimit(window,
		replyLimit));
}


// The AGENTS.md of B_USER_SETTINGS_DIRECTORY/HiLo and of the project
// directory, and the skills of B_USER_SETTINGS_DIRECTORY/HiLo/Skills,
// created when needed so that the user finds it, and of the project's
// skill directories; a file that cannot be read is logged.
void
ChatNavigatorView::_LoadSkills()
{
	std::vector<std::string> problems;
	BPath path;
	fInstructions = HiLo::LoadChatInstructions(
		Settings::Directory(path, NULL, true) == B_OK
			? path.Path() : "", fProject.directory, problems);

	std::vector<HiLo::SkillRoot> roots;
	if (Settings::Directory(path, HiLo::kSkillsDirectoryName, true) == B_OK)
		roots.push_back({ path.Path(), "user" });
	for (const HiLo::SkillRoot& root
			: HiLo::ProjectSkillRoots(fProject.directory)) {
		roots.push_back(root);
	}

	fSkills = HiLo::LoadSkills(roots, problems);
	for (const std::string& problem : problems) {
		BString line(B_TRANSLATE("Chat: %problem%"));
		line.ReplaceFirst("%problem%", problem.c_str());
		_Log(line.String());
	}
}


// The name the status line, the panels and the transcript give the model:
// Claude, or the model id of an endpoint's model, which is not translated.
BString
ChatNavigatorView::_AssistantName() const
{
	if (fSession.Endpoint().empty()) {
		return B_TRANSLATE_COMMENT("Claude",
			"Chat transcript: heading of the replies; the name of the model");
	}
	return fSession.Model().c_str();
}


HiLo::ChatReplyAssembler&
ChatNavigatorView::_Assembler()
{
	if (fCompletions)
		return fCompletionsAssembler;
	return fAssembler;
}


const HiLo::ChatReplyAssembler&
ChatNavigatorView::_Assembler() const
{
	if (fCompletions)
		return fCompletionsAssembler;
	return fAssembler;
}


void
ChatNavigatorView::_ResetAssemblers()
{
	fAssembler = HiLo::ChatStreamAssembler();
	fCompletionsAssembler = HiLo::ChatCompletionsAssembler();
}


void
ChatNavigatorView::_StartRequest()
{
	fState = kRequesting;
	_UpdateControls();
	BString waiting(B_TRANSLATE("Waiting for %assistant%" B_UTF8_ELLIPSIS));
	waiting.ReplaceFirst("%assistant%", _AssistantName().String());
	if (fCompacting)
		waiting = B_TRANSLATE("Compacting the conversation" B_UTF8_ELLIPSIS);
	if (fRequestRunning) {
		// A request of a cleared conversation is still ending; this one
		// starts when it has.
		fRequestDeferred = true;
		_SetStatus(waiting.String());
		return;
	}

	// A conversation with an endpoint speaks Chat Completions with it; one
	// without speaks the Messages API.
	const std::string endpointId = fSession.Endpoint();
	const bool completions = !endpointId.empty();
	HiLo::ChatEndpoint endpoint;
	if (completions && (fHost == NULL
			|| !fHost->FindChatEndpoint(endpointId, endpoint))) {
		BString text(B_TRANSLATE("The endpoint \"%endpoint%\" of this "
			"conversation is no longer configured. Add it again in View > "
			"Settings" B_UTF8_ELLIPSIS " > Chat, or start a new "
			"conversation."));
		text.ReplaceFirst("%endpoint%", endpointId.c_str());
		_FailTurn(text.String());
		return;
	}

	BString key;
	BString source;
	const bool needsKey = !completions
		|| endpoint.auth != HiLo::ChatEndpointAuth::None;
	if (needsKey && (fHost == NULL
			|| !fHost->ChatApiKey(endpointId, key, source))) {
		if (!completions) {
			_FailTurn(B_TRANSLATE("No API key is configured. Set one in "
				"View > Settings" B_UTF8_ELLIPSIS " > Chat or export "
				"ANTHROPIC_API_KEY."));
			return;
		}
		BString text;
		if (endpoint.keyVariable.empty()) {
			text = B_TRANSLATE("No API key is configured for %endpoint%. "
				"Set one in View > Settings" B_UTF8_ELLIPSIS " > Chat.");
		} else {
			text = B_TRANSLATE("No API key is configured for %endpoint%. "
				"Set one in View > Settings" B_UTF8_ELLIPSIS " > Chat or "
				"export %variable%.");
			text.ReplaceFirst("%variable%", endpoint.keyVariable.c_str());
		}
		text.ReplaceFirst("%endpoint%", endpoint.name.c_str());
		_FailTurn(text.String());
		return;
	}
	BString keySource(endpointId.c_str());
	keySource << "\n" << source;
	if (needsKey && keySource != fKeySource) {
		fKeySource = keySource;
		BString line;
		if (completions) {
			line = B_TRANSLATE("Chat: the API key of %endpoint% comes from "
				"%source%.");
			line.ReplaceFirst("%endpoint%", endpoint.name.c_str());
		} else
			line = B_TRANSLATE("Chat: the API key comes from %source%.");
		line.ReplaceFirst("%source%", source.String());
		_Log(line.String());
	}

	std::string url;
	if (completions)
		url = HiLo::ChatCompletionsUrl(endpoint);
	else {
		const char* baseUrl = getenv("ANTHROPIC_BASE_URL");
		url = baseUrl != NULL ? baseUrl : "";
	}
	if (url != fBaseUrl) {
		fBaseUrl = url;
		if (completions) {
			BString line(B_TRANSLATE("Chat: requests go to %url% "
				"(%endpoint%)."));
			line.ReplaceFirst("%url%", url.c_str());
			line.ReplaceFirst("%endpoint%", endpoint.name.c_str());
			_Log(line.String());
		} else if (!url.empty()) {
			BString line(B_TRANSLATE("Chat: requests go to %url% "
				"(ANTHROPIC_BASE_URL)."));
			line.ReplaceFirst("%url%", url.c_str());
			_Log(line.String());
		}
	}

	HiLo::ChatRequestFiles files;
	std::string error;
	const std::string directory = fHost->ChatRequestDirectory().String();
	bool written;
	if (completions) {
		written = HiLo::WriteCompletionsRequestFiles(directory,
			endpoint, key.String(), fCompacting
				? fSession.BuildCompactionCompletionsRequest(endpoint)
				: fSession.BuildCompletionsRequest(endpoint),
			files, error);
	} else {
		written = HiLo::WriteChatRequestFiles(directory, key.String(),
			url, HiLo::ChatModelSupportsFallbacks(fSession.Model()),
			fCompacting ? fSession.BuildCompactionRequest()
				: fSession.BuildRequest(), files, error);
	}
	if (!written) {
		BString text(B_TRANSLATE("Could not write the request: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		_FailTurn(text.String());
		return;
	}

	status_t status = B_NO_MEMORY;
	if (fRunner != NULL) {
		status = fRunner->Start(HiLo::ChatCurlCommand(files),
			kMsgChatFinished, error, false, kMsgChatOutput);
	}
	if (status != B_OK) {
		HiLo::RemoveChatRequestFiles(files);
		if (error.empty())
			error = strerror(status);
		BString text(B_TRANSLATE("Could not run curl: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		_FailTurn(text.String());
		return;
	}

	fRequestFiles = files;
	fRequestRunning = true;
	fRequestGeneration = fGeneration;
	fParser = HiLo::SseParser();
	fCompletions = completions;
	_ResetAssemblers();
	fHttpStatus = 0;
	_SetStatus(waiting.String());
}


void
ChatNavigatorView::_RequestOutput(const char* line)
{
	if (!fRequestRunning || fRequestGeneration != fGeneration)
		return;

	int32_t status;
	if (HiLo::ParseChatStatusLine(line, status)) {
		fHttpStatus = status;
		return;
	}
	if (fParser.AddLine(line))
		_DrainEvents();
}


void
ChatNavigatorView::_RequestFinished(int32 exitCode)
{
	const bool current = fRequestRunning
		&& fRequestGeneration == fGeneration && fState == kRequesting;
	HiLo::RemoveChatRequestFiles(fRequestFiles);
	fRequestFiles = HiLo::ChatRequestFiles();
	fRequestRunning = false;
	if (!current) {
		if (fRequestDeferred) {
			fRequestDeferred = false;
			_StartRequest();
		}
		return;
	}

	fParser.Finish();
	_DrainEvents();
	_Assembler().Finish();

	if (fCompacting) {
		_CompactionFinished(exitCode);
		return;
	}

	if (_Assembler().IsComplete()) {
		if (fCompletions)
			fSession.SetUsage(fCompletionsAssembler.Usage(), true);
		else
			fSession.SetUsage(fAssembler.Usage(), false);
		fSession.AddAssistantMessage(_Assembler().Message());
		_ResetAssemblers();
		if (fStopRequested) {
			_StopPendingCalls();
			_EndTurn(StoppedText());
			_Render();
			return;
		}
		_RunPendingTools();
		return;
	}

	if (fStopRequested) {
		// What had streamed of the reply is dropped: a partial reply has
		// no stop reason and possibly thinking blocks without their
		// signatures, so it is not replayed.
		_ResetAssemblers();
		_StopTurn();
		return;
	}

	std::string error;
	if (_Assembler().IsFailed())
		error = _Assembler().Error();
	else if (exitCode == kExitNotExecutable) {
		error = B_TRANSLATE("curl could not be run. Install it with "
			"\"pkgman install curl\".");
	} else {
		error = HiLo::ChatErrorText(fHttpStatus, fParser.StrayLines());
		// A stream that broke off after a good start.
		if (fHttpStatus == 200 && error == "HTTP 200")
			error = B_TRANSLATE("The reply ended before it was complete.");
	}
	_ResetAssemblers();
	_FailTurn(error.c_str());
}


// Starts the request for the summary and returns whether it did: at the
// end of a turn when the conversation has grown to its compaction limit,
// or, with now, between turns when it can be compacted at all (the Compact
// Conversation button). Until the summary came the turn goes on, so that
// nothing is sent meanwhile.
bool
ChatNavigatorView::_StartCompaction(bool now)
{
	if (now ? !fSession.CanCompact() : !fSession.ShouldCompact())
		return false;
	fStopRequested = false;
	fCompacting = true;
	_StartRequest();
	return true;
}


// The summary came, or did not: the conversation goes on from it, or as it
// was, and the turn ends either way, as its reply is complete.
void
ChatNavigatorView::_CompactionFinished(int32 exitCode)
{
	fCompacting = false;
	if (fStopRequested) {
		_ResetAssemblers();
		_EndTurn(StoppedText());
		return;
	}

	std::string error;
	if (_Assembler().IsComplete()) {
		if (fSession.Compact(_Assembler().Message(), error)) {
			_ResetAssemblers();
			const char* note = B_TRANSLATE("Compacted the earlier conversation "
				"into a summary to save context.");
			fSession.AddNote(note);
			BString line(B_TRANSLATE("Chat: %error%"));
			line.ReplaceFirst("%error%", note);
			_Log(line.String());
			_EndTurn(ReadyText());
			_Render();
			return;
		}
	} else if (_Assembler().IsFailed())
		error = _Assembler().Error();
	else if (exitCode == kExitNotExecutable) {
		error = B_TRANSLATE("curl could not be run. Install it with "
			"\"pkgman install curl\".");
	} else
		error = HiLo::ChatErrorText(fHttpStatus, fParser.StrayLines());
	_ResetAssemblers();

	BString note(B_TRANSLATE("Could not compact the conversation: "
		"%error%"));
	note.ReplaceFirst("%error%", error.c_str());
	fSession.AddNote(note.String());
	BString line(B_TRANSLATE("Chat: %error%"));
	line.ReplaceFirst("%error%", note.String());
	_Log(line.String());
	_EndTurn(ReadyText());
	_Render();
}


void
ChatNavigatorView::_DrainEvents()
{
	HiLo::SseEvent event;
	HiLo::ChatReplyAssembler& assembler = _Assembler();
	while (fParser.NextEvent(event)) {
		assembler.HandleEvent(event);
		// The summary streams unseen, under the Compacting status.
		if (fCompacting)
			continue;
		switch (assembler.LastChange()) {
			case HiLo::ChatReplyAssembler::Change::Started:
			{
				BString status(B_TRANSLATE("%assistant% is replying"
					B_UTF8_ELLIPSIS));
				status.ReplaceFirst("%assistant%", _AssistantName().String());
				_SetStatus(status.String());
				break;
			}

			case HiLo::ChatReplyAssembler::Change::TextDelta:
				_ScheduleRender();
				break;

			case HiLo::ChatReplyAssembler::Change::BlockStarted:
			{
				const HiLo::ChatMessage& message = assembler.Message();
				const size_t index = assembler.LastBlockIndex();
				if (index >= message.blocks.size()
					|| message.blocks[index].type != "tool_use") {
					break;
				}
				BString status(B_TRANSLATE("Calling %tool%" B_UTF8_ELLIPSIS));
				status.ReplaceFirst("%tool%",
					message.blocks[index].name.c_str());
				_SetStatus(status.String());
				_ScheduleRender();
				break;
			}

			default:
				break;
		}
	}
}


// Runs the waiting calls in order until one has to wait for a build, the
// tests or the user's decision; when none is left, the results go to Claude
// in the next request, or the turn ends.
void
ChatNavigatorView::_RunPendingTools()
{
	const std::vector<HiLo::ChatToolCall> calls
		= fSession.PendingToolCalls();
	for (const HiLo::ChatToolCall& call : calls) {
		if (!_RunTool(call)) {
			_Render();
			_UpdateControls();
			return;
		}
	}

	_Render();
	if (fSession.NeedsRequest())
		_StartRequest();
	else if (!_StartCompaction(false))
		_EndTurn(ReadyText());
}


// Answers the call at once and returns true, or starts what it waits for
// and returns false.
bool
ChatNavigatorView::_RunTool(const HiLo::ChatToolCall& call)
{
	const HiLo::ChatTool tool = HiLo::ChatToolForName(call.name);
	const HiLo::ChatCallAction action
		= HiLo::ChatCallActionFor(fMode, tool);
	if (action == HiLo::ChatCallAction::Refuse) {
		BString note(B_TRANSLATE("%tool% was refused: the chat is in Plan "
			"mode"));
		note.ReplaceFirst("%tool%", MarkdownEscaped(call.name).String());
		_Answer(call.id, HiLo::ChatModeRefusal(tool), true, note);
		return true;
	}

	std::string error;
	bool valid = !call.inputInvalid;
	if (!valid)
		error = kInvalidJsonResult;
	else
		valid = HiLo::ValidateToolInput(tool, call.input, error);
	if (valid && fHost == NULL) {
		valid = false;
		error = "The IDE cannot run tools now.";
	}
	if (!valid) {
		BString note(B_TRANSLATE("%tool% was called with an invalid input"));
		note.ReplaceFirst("%tool%", MarkdownEscaped(call.name).String());
		_Answer(call.id, error, true, note);
		return true;
	}

	switch (tool) {
		case HiLo::ChatTool::ListFiles:
			_Answer(call.id, HiLo::ListFilesResult(fProject), false,
				B_TRANSLATE("Listed the project's files"));
			return true;

		case HiLo::ChatTool::ReadFile:
			return _ReadFile(call);

		case HiLo::ChatTool::SearchProject:
		{
			const std::string query = call.input.StringAt("query");
			const std::vector<HiLo::SearchMatch> matches
				= fHost->SearchProject(query,
					call.input.BoolAt("match_case", false));
			BString note(B_TRANSLATE("Searched for \xE2\x80\x9C%query%"
				"\xE2\x80\x9D: %matches%"));
			note.ReplaceFirst("%query%", MarkdownEscaped(query).String());
			note.ReplaceFirst("%matches%", PluralText(
				B_TRANSLATE("{0, plural, one{# match} other{# matches}}"),
				(int32)matches.size()).String());
			_Answer(call.id, HiLo::SearchResultText(matches), false,
				note);
			return true;
		}

		case HiLo::ChatTool::BuildIssues:
			_Answer(call.id, HiLo::IssuesResultText(fHost->BuildIssues()),
				false, B_TRANSLATE("Read the build issues"));
			return true;

		case HiLo::ChatTool::BuildOutput:
		{
			const BString console = fHost->ConsoleText();
			_Answer(call.id, HiLo::TailText(
				std::string(console.String(), console.Length()),
				kConsoleToolBytes), false, B_TRANSLATE("Read the Console"));
			return true;
		}

		case HiLo::ChatTool::Build:
		case HiLo::ChatTool::RunTests:
		case HiLo::ChatTool::RunCommand:
			if (action == HiLo::ChatCallAction::AskFirst) {
				_ShowApproval(call);
				return false;
			}
			return _StartAction(call);

		case HiLo::ChatTool::ProposeChange:
			return _ProposeChange(call,
				action == HiLo::ChatCallAction::Apply);

		case HiLo::ChatTool::UseSkill:
		{
			const std::string name = call.input.StringAt("name");
			const HiLo::ChatSkill* skill = HiLo::FindSkill(fSkills, name);
			BString note(skill != nullptr
				? B_TRANSLATE("Used the skill %name%")
				: B_TRANSLATE("There is no skill %name%"));
			note.ReplaceFirst("%name%", MarkdownEscaped(name).String());
			if (skill != nullptr)
				_Answer(call.id, HiLo::UseSkillResult(*skill), false, note);
			else {
				_Answer(call.id, HiLo::UnknownSkillResult(name, fSkills),
					true, note);
			}
			return true;
		}

		case HiLo::ChatTool::Unknown:
			// ValidateToolInput() refuses an unknown tool.
			break;
	}
	return true;
}


// Starts the build, clean or test run of a checked call and returns false;
// answers it at once and returns true when it cannot start.
bool
ChatNavigatorView::_StartAction(const HiLo::ChatToolCall& call)
{
	if (HiLo::ChatToolForName(call.name)
			== HiLo::ChatTool::RunCommand) {
		return _StartCommand(call);
	}

	const bool tests = HiLo::ChatToolForName(call.name)
		== HiLo::ChatTool::RunTests;
	const std::string action = tests ? "tests" : call.input.StringAt("action");
	std::string error;
	const bool started = tests ? fHost->StartChatTests(error)
		: fHost->StartChatBuild(action, error);
	if (!started) {
		if (error.empty())
			error = "It could not start.";
		BString note(tests
			? B_TRANSLATE("The tests could not start: %error%")
			: B_TRANSLATE("The build could not start: %error%"));
		note.ReplaceFirst("%error%", MarkdownEscaped(error).String());
		_Answer(call.id, error, true, note);
		return true;
	}

	fState = kRunningAction;
	fActionCallId = call.id;
	fAction = action;
	if (tests)
		_SetStatus(B_TRANSLATE("Running tests" B_UTF8_ELLIPSIS));
	else if (action == "clean")
		_SetStatus(B_TRANSLATE("Cleaning" B_UTF8_ELLIPSIS));
	else
		_SetStatus(B_TRANSLATE("Building" B_UTF8_ELLIPSIS));
	return false;
}


// Starts the command of a checked run_command call in the project
// directory, without a shell, and returns false; answers it at once and
// returns true when it cannot start. Its output goes to the Console as it
// comes; the time limit stops it.
bool
ChatNavigatorView::_StartCommand(const HiLo::ChatToolCall& call)
{
	HiLo::Command command;
	command.workingDirectory = fProject.directory;
	command.arguments = HiLo::CommandArguments(call.input);
	const std::string line = HiLo::CommandLineText(command.arguments);

	std::string error;
	if (fProject.directory.empty())
		error = "The project has no directory.";
	else if (fCommandRunner == NULL)
		error = "The IDE cannot run commands now.";
	else if (fCommandRunner->Start(command, kMsgChatCommandFinished, error,
			false, kMsgChatCommandOutput) == B_OK) {
		error.clear();
	} else if (error.empty())
		error = "It could not start.";
	if (!error.empty()) {
		BString note(B_TRANSLATE("The command could not start: %error%"));
		note.ReplaceFirst("%error%", MarkdownEscaped(error).String());
		_Answer(call.id, "The command could not start: " + error, true, note);
		return true;
	}

	fState = kRunningAction;
	fActionCallId = call.id;
	fAction = "command";
	fCommandLine = line;
	fCommandOutput.clear();
	fCommandTimedOut = false;
	fCommandTimeout = HiLo::CommandTimeout(call.input);
	delete fCommandTimer;
	BMessage timeout(kMsgChatCommandTimeout);
	fCommandTimer = new (std::nothrow) BMessageRunner(BMessenger(this),
		&timeout, (bigtime_t)fCommandTimeout * 1000000, 1);

	BString logLine(B_TRANSLATE("Chat: %assistant% runs %command%"));
	logLine.ReplaceFirst("%assistant%", _AssistantName().String());
	logLine.ReplaceFirst("%command%", line.c_str());
	_Log(logLine.String());
	_SetStatus(B_TRANSLATE("Running a command" B_UTF8_ELLIPSIS));
	return false;
}


void
ChatNavigatorView::_CommandOutput(const char* line)
{
	if (fState != kRunningAction || fAction != "command")
		return;

	_Log(line);
	fCommandOutput += line;
	fCommandOutput += '\n';
	if (fCommandOutput.size() > 2 * kCommandOutputBytes) {
		fCommandOutput.erase(0,
			fCommandOutput.size() - kCommandOutputBytes);
	}
}


// The command ended, on its own, at its time limit or because the user
// stopped it; a command of a conversation that was reset ends unheard.
void
ChatNavigatorView::_CommandFinished(int32 exitCode)
{
	delete fCommandTimer;
	fCommandTimer = NULL;
	delete fCommandKillTimer;
	fCommandKillTimer = NULL;
	if (fState != kRunningAction || fAction != "command")
		return;

	std::string content;
	bool isError = false;
	BString note;
	if (fCommandTimedOut) {
		content = HiLo::CommandOutcomeText(exitCode, true,
			fCommandTimeout, fCommandOutput);
		isError = true;
		note = B_TRANSLATE("%command% was stopped after %seconds% seconds, "
			"its time limit");
		note.ReplaceFirst("%seconds%", NumberText(fCommandTimeout).String());
	} else if (fStopRequested) {
		content = kCommandStoppedResult;
		isError = true;
		note = B_TRANSLATE("%command% was stopped");
	} else {
		content = HiLo::CommandOutcomeText(exitCode, false,
			fCommandTimeout, fCommandOutput);
		note = B_TRANSLATE("Ran %command% (exit code %code%)");
		note.ReplaceFirst("%code%", NumberText(exitCode).String());
	}
	note.ReplaceFirst("%command%", MarkdownEscaped(fCommandLine).String());
	fCommandLine.clear();
	fCommandOutput.clear();
	fCommandTimedOut = false;
	_ActionFinished(content, isError, note);
}


// SIGTERM to the command's process group, and SIGKILL when it is still
// there after a grace period.
void
ChatNavigatorView::_StopCommand()
{
	if (fCommandRunner == NULL || !fCommandRunner->IsRunning())
		return;

	fCommandRunner->Stop();
	delete fCommandKillTimer;
	BMessage kill(kMsgChatCommandKill);
	fCommandKillTimer = new (std::nothrow) BMessageRunner(BMessenger(this),
		&kill, kCommandKillDelay, 1);
}


// Reads the file of a read_file call and returns true, or shows the
// permission panel for a file outside the project and returns false
// (CheckReadPath).
bool
ChatNavigatorView::_ReadFile(const HiLo::ChatToolCall& call)
{
	const std::string path = call.input.StringAt("path");
	const HiLo::ReadCheck check = HiLo::CheckReadPath(fProject,
		fMode, fReadGrants, path);
	switch (check.decision) {
		case HiLo::ReadDecision::Refuse:
		{
			BString note(B_TRANSLATE("Could not read %path%"));
			note.ReplaceFirst("%path%", MarkdownEscaped(path).String());
			_Answer(call.id, check.error, true, note);
			return true;
		}

		case HiLo::ReadDecision::Ask:
			_ShowPermission(call, check.path);
			return false;

		case HiLo::ReadDecision::Read:
			_ReadFileAt(call, check.path, check.basis);
			return true;
	}
	return true;
}


// Reads the file of a call that may be read at its physical path, so that
// the file read is the file checked. A file of the project, or one it
// lists, keeps the call's spelling in the transcript and the result; a
// file outside the project shows its physical path, and its read is
// logged.
void
ChatNavigatorView::_ReadFileAt(const HiLo::ChatToolCall& call,
	const std::string& physicalPath, HiLo::ReadBasis basis)
{
	const bool outside = basis == HiLo::ReadBasis::Granted
		|| basis == HiLo::ReadBasis::Auto;
	const std::string path = outside ? physicalPath
		: call.input.StringAt("path");
	BString note(B_TRANSLATE("Could not read %path%"));
	note.ReplaceFirst("%path%", MarkdownEscaped(path).String());

	std::string text;
	bool exists = false;
	std::string error;
	if (!fHost->ReadProjectFile(physicalPath, text, exists, error)) {
		_Answer(call.id, "Could not read \"" + path + "\": " + error, true,
			note);
		return;
	}
	if (!exists) {
		_Answer(call.id, "There is no file \"" + path + "\""
			+ (outside ? "." : " in the project directory."), true, note);
		return;
	}
	if (!IsValidUtf8(text)) {
		_Answer(call.id, kNotUtf8Result, true, note);
		return;
	}

	std::string result;
	if (!HiLo::ReadFileResult(text, call.input, result, error)) {
		_Answer(call.id, error, true, note);
		return;
	}
	if (outside) {
		BString line(B_TRANSLATE("Chat: %assistant% read %path% (outside "
			"the project)"));
		line.ReplaceFirst("%assistant%", _AssistantName().String());
		line.ReplaceFirst("%path%", path.c_str());
		_Log(line.String());
		note = B_TRANSLATE("Read %path% (outside the project)");
	} else
		note = B_TRANSLATE("Read %path%");
	note.ReplaceFirst("%path%", MarkdownEscaped(path).String());
	_Answer(call.id, result, false, note);
}


// The proposal is made against the file's current text, the open tab's
// when there is one; an invalid proposal is answered at once, and so is a
// valid one when apply is set (Auto mode), which is applied as if Apply had
// been pressed. Otherwise it waits in the proposal panel. A path that
// IsAllowedToolPath() refuses names a file outside the project: it is
// resolved as a read is (CheckReadPath), so that the file changed is the
// file shown, and the proposal is for its physical path; the review, or
// Auto mode, decides on it as on any other change.
bool
ChatNavigatorView::_ProposeChange(const HiLo::ChatToolCall& call,
	bool apply)
{
	const std::string path = call.input.StringAt("path");
	BString note(B_TRANSLATE("Change to %path%: invalid"));
	note.ReplaceFirst("%path%", MarkdownEscaped(path).String());

	std::string text;
	bool exists = false;
	std::string error;
	std::string outsidePath;
	if (!HiLo::IsAllowedToolPath(fProject, path)) {
		// Only the resolution is wanted: the change is asked about in the
		// review, and Auto mode does not ask.
		const HiLo::ReadCheck check = HiLo::CheckReadPath(
			fProject, HiLo::ChatMode::Auto, fReadGrants, path);
		if (check.decision == HiLo::ReadDecision::Refuse) {
			_Answer(call.id, check.error, true, note);
			return true;
		}
		outsidePath = check.path;
	}
	const std::string readPath = outsidePath.empty() ? path : outsidePath;
	if (!fHost->ReadProjectFile(readPath, text, exists, error)) {
		_Answer(call.id, "Could not read \"" + readPath + "\": " + error,
			true, note);
		return true;
	}
	if (exists && !IsValidUtf8(text)) {
		_Answer(call.id, kNotUtf8Result, true, note);
		return true;
	}

	HiLo::ChangeProposal proposal;
	if (!HiLo::MakeChangeProposal(fProject, call.input, exists, text,
			proposal, error, outsidePath)) {
		_Answer(call.id, error, true, note);
		return true;
	}

	if (apply) {
		_ApplyChange(call.id, proposal, true);
		return true;
	}
	_ShowProposal(call.id, proposal);
	return false;
}


void
ChatNavigatorView::_Answer(const std::string& id, const std::string& content,
	bool isError, const BString& note)
{
	fSession.AddToolResult(id, ValidUtf8(content), isError);
	if (!note.IsEmpty())
		fSession.SetToolNote(id, note.String());
}


// The build, clean or test run of the waiting call ended.
void
ChatNavigatorView::_ActionFinished(const std::string& content, bool isError,
	const BString& note)
{
	const std::string id = fActionCallId;
	fActionCallId.clear();
	fAction.clear();
	_Answer(id, content, isError, note);

	if (fStopRequested) {
		_StopPendingCalls();
		_EndTurn(StoppedText());
		_Render();
		return;
	}
	_RunPendingTools();
}


// Apply or Reject; then the calls after it run, the next proposal among
// them.
void
ChatNavigatorView::_Decide(bool apply)
{
	if (fState != kAwaitingDecision || fProposalCallId.empty())
		return;

	const std::string id = fProposalCallId;
	const HiLo::ChangeProposal proposal = fProposal;
	_HideProposal();

	if (!apply) {
		BString note(B_TRANSLATE("Change to %path%: rejected"));
		note.ReplaceFirst("%path%", MarkdownEscaped(proposal.path).String());
		_Answer(id, kRejectedResult, false, note);
	} else
		_ApplyChange(id, proposal, false);
	_RunPendingTools();
}


// Applies the change through the window, after Apply or at once in Auto
// mode (automatic), and answers the call; a refusal goes to Claude and the
// Console.
void
ChatNavigatorView::_ApplyChange(const std::string& id,
	const HiLo::ChangeProposal& proposal, bool automatic)
{
	const BString path = MarkdownEscaped(proposal.path);
	BString note;
	std::string error;
	if (fHost != NULL && fHost->ApplyChange(proposal, error)) {
		if (automatic) {
			note = B_TRANSLATE("Change to %path% (+%added% "
				"\xE2\x88\x92%removed%): applied automatically");
			note.ReplaceFirst("%added%", NumberText(proposal.added).String());
			note.ReplaceFirst("%removed%",
				NumberText(proposal.removed).String());
		} else
			note = B_TRANSLATE("Change to %path%: applied");
		note.ReplaceFirst("%path%", path.String());
		if (proposal.outside) {
			BString line(B_TRANSLATE("Chat: %assistant% changed %path% "
				"(outside the project)"));
			line.ReplaceFirst("%assistant%", _AssistantName().String());
			line.ReplaceFirst("%path%", proposal.path.c_str());
			_Log(line.String());
		}
		_Answer(id, "The change was applied to " + proposal.path
			+ (automatic ? " without review (Auto mode)." : "."), false,
			note);
		return;
	}

	BString line(B_TRANSLATE("Could not apply the change to %path%: "
		"%error%"));
	line.ReplaceFirst("%path%", proposal.path.c_str());
	line.ReplaceFirst("%error%", error.c_str());
	_Log(line.String());
	note = B_TRANSLATE("Change to %path%: failed");
	note.ReplaceFirst("%path%", path.String());
	_Answer(id, "The change was not applied: " + error, true, note);
}


// Run or Deny in the approval panel; then the calls after it run.
void
ChatNavigatorView::_Approve(bool run)
{
	if (fState != kAwaitingApproval || fApprovalCall.id.empty())
		return;

	const HiLo::ChatToolCall call = fApprovalCall;
	_HideApproval();

	if (run) {
		if (!_StartAction(call)) {
			_Render();
			_UpdateControls();
			return;
		}
	} else {
		const HiLo::ChatTool tool = HiLo::ChatToolForName(call.name);
		const std::string action = call.input.StringAt("action");
		BString note;
		if (tool == HiLo::ChatTool::RunCommand) {
			note = B_TRANSLATE("You denied running %command%");
			note.ReplaceFirst("%command%", MarkdownEscaped(
				HiLo::CommandLineText(
					HiLo::CommandArguments(call.input))).String());
		} else if (tool == HiLo::ChatTool::RunTests)
			note = B_TRANSLATE("You denied the test run");
		else if (action == "clean")
			note = B_TRANSLATE("You denied the clean");
		else
			note = B_TRANSLATE("You denied the build");
		_Answer(call.id, HiLo::ChatDeniedResult(tool, action), false,
			note);
	}
	_RunPendingTools();
}


// Deny, Allow Once or Allow for This Chat in the permission panel; then
// the calls after it run.
void
ChatNavigatorView::_Permit(PermitChoice choice)
{
	if (fState != kAwaitingPermission || fPermissionCall.id.empty())
		return;

	const HiLo::ChatToolCall call = fPermissionCall;
	const std::string path = fPermissionPath;
	_HidePermission();

	if (choice == kDenyRead) {
		BString note(B_TRANSLATE("You denied reading %path%"));
		note.ReplaceFirst("%path%", MarkdownEscaped(path).String());
		_Answer(call.id, HiLo::ChatReadDeniedResult(path), false, note);
	} else {
		if (choice == kAllowForChat)
			fReadGrants.Grant(path);
		_ReadFileAt(call, path, HiLo::ReadBasis::Granted);
	}
	_RunPendingTools();
}


// The new mode decides the calls that are not decided yet: those still to
// run, and the one that waits in the approval or the proposal panel when
// the new mode would treat it otherwise (a build waiting in Ask mode runs
// in Allow, a waiting change is applied in Auto, either is refused in
// Plan); the panel is then hidden and the call runs again under the new
// mode. A read waiting in the permission panel is read when the new mode
// is Auto, and goes on waiting in every other mode, as each asks. A build
// or test run that already runs goes on.
void
ChatNavigatorView::_SetMode(HiLo::ChatMode mode)
{
	if (mode == fMode)
		return;

	const HiLo::ChatMode previous = fMode;
	fMode = mode;
	_MarkMode(fMode);
	if (fHost != NULL)
		fHost->SetChatMode(fMode);

	if (fState == kAwaitingPermission) {
		if (HiLo::ChatModeAsksToReadOutside(fMode))
			return;
		_HidePermission();
		_RunPendingTools();
		return;
	}

	HiLo::ChatTool waiting = HiLo::ChatTool::Unknown;
	if (fState == kAwaitingApproval)
		waiting = HiLo::ChatToolForName(fApprovalCall.name);
	else if (fState == kAwaitingDecision)
		waiting = HiLo::ChatTool::ProposeChange;
	else
		return;
	if (HiLo::ChatCallActionFor(previous, waiting)
			== HiLo::ChatCallActionFor(fMode, waiting)) {
		return;
	}

	// The waiting call is still the first one without a result.
	_HideApproval();
	_HideProposal();
	_RunPendingTools();
}


// Marks the mode's item of the Mode menu, which shows its label, and sets
// the mode's tool tip.
void
ChatNavigatorView::_MarkMode(HiLo::ChatMode mode)
{
	for (int32 i = 0; i < fModeField->Menu()->CountItems(); i++) {
		BMenuItem* item = fModeField->Menu()->ItemAt(i);
		item->SetMarked(item->Message() != NULL
			&& item->Message()->GetInt32("mode", -1) == (int32)mode);
	}
	fModeField->SetToolTip(ModeToolTip(mode));
}


// Auto mode reads any file without asking and applies every change without
// review, so an alert asks first, every time it is chosen in the menu and
// before the first Send in an Auto mode the settings kept (thenSend). Cancel
// is the default and the escape button. The alert does not block the
// window, so that a reply keeps streaming; until it is answered, the menu
// shows the mode in force.
void
ChatNavigatorView::_ConfirmAuto(bool thenSend)
{
	_MarkMode(fMode);
	if (fAutoAlertOpen)
		return;

	BMessage* reply = new (std::nothrow) BMessage(kMsgChatAutoAnswer);
	if (reply == NULL)
		return;
	reply->AddBool("send", thenSend);

	BString text(B_TRANSLATE("Auto mode lets the model read any file your "
		"account can read, anywhere on this computer, without asking; what it "
		"reads is sent to the service the model runs on."));
	text << "\n\n" << B_TRANSLATE("It also builds the project, runs its tests "
		"and every command it asks for, and applies every change it proposes "
		"at once, to files outside the project too, without showing you a "
		"diff.");
	text << "\n\n" << LlmNoticeText();
	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Use Auto Mode?"),
		text.String(), B_TRANSLATE("Use Auto"), B_TRANSLATE("Cancel"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL) {
		delete reply;
		return;
	}
	alert->SetShortcut(1, B_ESCAPE);
	alert->SetDefaultButton(alert->ButtonAt(1));

	fAutoAlertOpen = true;
	alert->Go(new (std::nothrow) BInvoker(reply, this));
}


// The Auto alert was answered. Use Auto switches to it, and sends the text
// that waited. Cancel leaves the mode as it was, or, before a Send in an
// Auto mode the settings kept, falls back to the default mode and leaves
// the text in the field.
void
ChatNavigatorView::_AutoAnswered(bool useAuto, bool thenSend)
{
	fAutoAlertOpen = false;
	if (useAuto) {
		fAutoConfirmed = true;
		_SetMode(HiLo::ChatMode::Auto);
		if (thenSend)
			_Send();
		return;
	}
	if (thenSend && fMode == HiLo::ChatMode::Auto)
		_SetMode(HiLo::kDefaultChatMode);
}


// Every call that still waits gets the stopped result; the transcript says
// that each was not run, except for a proposal whose note says so already.
void
ChatNavigatorView::_StopPendingCalls()
{
	for (const HiLo::ChatToolCall& call : fSession.PendingToolCalls()) {
		if (call.id == fProposalCallId)
			continue;
		BString note(B_TRANSLATE("%tool% was not run: the turn was stopped"));
		note.ReplaceFirst("%tool%", MarkdownEscaped(call.name).String());
		fSession.SetToolNote(call.id, note.String());
	}
	fSession.CancelPendingToolCalls(kStoppedResult);
}


// A failure line in the transcript and the console; the status shows the
// failure.
void
ChatNavigatorView::_FailTurn(const char* error)
{
	fSession.AddFailure(error);
	BString line(B_TRANSLATE("Chat: %error%"));
	line.ReplaceFirst("%error%", error);
	_Log(line.String());
	_EndTurn(FailedText(error).String());
	_Render();
}


// The user stopped the turn before a reply completed: a note in the
// transcript, not a failure, "Chat: Stopped." in the console and the
// Stopped status. As after a failure, the messages are unchanged and the
// next text is appended to the unanswered user message.
void
ChatNavigatorView::_StopTurn()
{
	const char* stopped = B_TRANSLATE_COMMENT("Stopped.",
		"Chat transcript: the user stopped the turn");
	fSession.AddNote(stopped);
	BString line(B_TRANSLATE("Chat: %error%"));
	line.ReplaceFirst("%error%", stopped);
	_Log(line.String());
	_EndTurn(StoppedText());
	_Render();
}


void
ChatNavigatorView::_EndTurn(const char* status)
{
	fState = kIdle;
	fStopRequested = false;
	fCompacting = false;
	fRequestDeferred = false;
	fActionCallId.clear();
	fAction.clear();
	_HideProposal();
	_HideApproval();
	_HidePermission();
	_SetStatus(status);
	_UpdateControls();
	_SaveConversation();
}


// B_USER_SETTINGS_DIRECTORY/HiLo/Conversations, created when needed;
// empty when there is none.
std::string
ChatNavigatorView::_HistoryDirectory() const
{
	BPath path;
	if (Settings::Directory(path, HiLo::kConversationsDirectoryName, true)
			!= B_OK) {
		return std::string();
	}
	return path.Path();
}


// Saves the conversation between turns, to the file it came from or, at
// its first save, to a new one; a failure is logged.
void
ChatNavigatorView::_SaveConversation()
{
	if (!fHasProject || fSession.Messages().empty()
		|| fSession.HasPendingToolCalls()) {
		return;
	}
	const std::string directory = _HistoryDirectory();
	if (directory.empty())
		return;

	const int64_t now = (int64_t)time(NULL);
	if (fConversationPath.empty())
		fConversationPath = HiLo::NewConversationPath(directory, now);
	std::string error;
	if (!HiLo::SaveConversation(fConversationPath, fProject.directory,
			fSession, now, error)) {
		BString line(B_TRANSLATE("Chat: could not save the conversation: "
			"%error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
	}
}


// The project's saved conversations, newest first, under the button; the
// current one is marked. Nothing is opened while a turn runs.
void
ChatNavigatorView::_ShowHistoryMenu()
{
	if (!fHasProject)
		return;

	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("history", false,
		false);
	if (menu == NULL)
		return;

	const std::vector<HiLo::SavedConversation> saved
		= HiLo::ListConversations(_HistoryDirectory(),
			fProject.directory);
	if (saved.empty()) {
		BMenuItem* none = new (std::nothrow) BMenuItem(
			B_TRANSLATE("No saved conversations"), NULL);
		if (none != NULL) {
			none->SetEnabled(false);
			menu->AddItem(none);
		}
	}

	BDateTimeFormat dateFormat;
	const size_t count = std::min(saved.size(), kMaxListedConversations);
	for (size_t i = 0; i < count; i++) {
		const HiLo::SavedConversation& conversation = saved[i];
		BString date;
		if (dateFormat.Format(date, (time_t)conversation.updated,
				B_SHORT_DATE_FORMAT, B_SHORT_TIME_FORMAT) != B_OK) {
			date.Truncate(0);
		}
		BString label(B_TRANSLATE("%title% (%date%)"));
		label.ReplaceFirst("%title%", conversation.title.empty()
			? B_TRANSLATE("Untitled conversation")
			: conversation.title.c_str());
		label.ReplaceFirst("%date%", date.String());

		BMessage* message = new (std::nothrow) BMessage(
			kMsgChatOpenConversation);
		if (message == NULL)
			break;
		message->AddString("path", conversation.path.c_str());
		BMenuItem* item = new (std::nothrow) BMenuItem(label.String(),
			message);
		if (item == NULL) {
			delete message;
			break;
		}
		item->SetMarked(conversation.path == fConversationPath);
		item->SetEnabled(fState == kIdle);
		menu->AddItem(item);
	}

	menu->AddSeparatorItem();
	BMenuItem* deleteItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Delete This Conversation" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgChatDeleteConversation));
	if (deleteItem != NULL) {
		deleteItem->SetEnabled(fState == kIdle
			&& !fConversationPath.empty());
		menu->AddItem(deleteItem);
	}

	menu->SetTargetForItems(this);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(fHistoryButton->ConvertToScreen(
		fHistoryButton->Bounds().LeftBottom()), true, false, true);
}


// Replaces the conversation with a saved one, which then goes on as if it
// had never been left; the files allowed for reading are not kept.
void
ChatNavigatorView::_OpenConversation(const char* path)
{
	if (fState != kIdle || !fHasProject)
		return;

	_ResetConversation();
	std::string error;
	if (!HiLo::LoadConversation(path, fSession, error)) {
		BString line(B_TRANSLATE("Chat: could not open the conversation: "
			"%error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		_SetStatus(FailedText(error.c_str()).String());
		return;
	}
	// The prompt the conversation was made with, for its endpoint.
	_ApplyEndpoint();
	fConversationPath = path;
	_Render();
	_SetStatus(ReadyText());
	_UpdateControls();
}


// A deleted conversation cannot be brought back, so an alert asks first;
// the path goes with the reply.
void
ChatNavigatorView::_AskDeleteConversation()
{
	if (fState != kIdle || fConversationPath.empty())
		return;

	BMessage* reply = new (std::nothrow) BMessage(kMsgChatDeleteConfirmed);
	if (reply == NULL)
		return;
	reply->AddString("path", fConversationPath.c_str());
	BAlert* alert = new (std::nothrow) BAlert(
		B_TRANSLATE("Delete Conversation"),
		B_TRANSLATE("Delete this conversation? It cannot be brought back."),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Delete"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL) {
		delete reply;
		return;
	}
	alert->SetShortcut(0, B_ESCAPE);
	alert->Go(new (std::nothrow) BInvoker(reply, this));
}


// Deletes the file and starts a new conversation, when the conversation
// is still the one the alert asked about.
void
ChatNavigatorView::_DeleteConversation(const char* path)
{
	if (fState != kIdle || fConversationPath != path)
		return;
	if (remove(path) != 0) {
		BString line(B_TRANSLATE("Chat: could not delete the conversation: "
			"%error%"));
		line.ReplaceFirst("%error%", strerror(errno));
		_Log(line.String());
		return;
	}
	_ResetConversation();
}


void
ChatNavigatorView::_ShowProposal(const std::string& id,
	const HiLo::ChangeProposal& proposal)
{
	fState = kAwaitingDecision;
	fProposalCallId = id;
	fProposal = proposal;

	BString title(B_TRANSLATE("Proposed change to %path% (+%added% "
		"\xE2\x88\x92%removed%)"));
	title.ReplaceFirst("%path%", proposal.path.c_str());
	title.ReplaceFirst("%added%", NumberText(proposal.added).String());
	title.ReplaceFirst("%removed%", NumberText(proposal.removed).String());
	fProposalTitleView->SetText(title.String());
	fProposalTitleView->SetToolTip(title.String());
	fProposalDescriptionView->SetText(proposal.description.c_str());
	fDiffView->SetText(proposal.diff.c_str(), (int32)proposal.diff.size());
	fDiffView->ScrollTo(B_ORIGIN);
	if (!fProposalShown) {
		_FollowEndAfterLayout();
		fProposalPanel->Show();
		fProposalShown = true;
	}

	_SetStatus(B_TRANSLATE("Waiting for your decision on the proposed "
		"change"));
	_UpdateControls();
}


void
ChatNavigatorView::_HideProposal()
{
	if (fProposalShown) {
		_FollowEndAfterLayout();
		fProposalPanel->Hide();
		fProposalShown = false;
	}
	fProposalCallId.clear();
	fProposal = HiLo::ChangeProposal();
	fProposalDescriptionView->SetText("");
	fDiffView->SetText("");
}


// The approval panel asks whether the build, clean or test run of call may
// run.
void
ChatNavigatorView::_ShowApproval(const HiLo::ChatToolCall& call)
{
	fState = kAwaitingApproval;
	fApprovalCall = call;

	const HiLo::ChatTool tool = HiLo::ChatToolForName(call.name);
	BString title;
	std::string detail;
	if (tool == HiLo::ChatTool::RunCommand) {
		title = B_TRANSLATE("%assistant% wants to run a command in the "
			"project directory");
		detail = HiLo::CommandLineText(
			HiLo::CommandArguments(call.input));
	} else if (tool == HiLo::ChatTool::RunTests)
		title = B_TRANSLATE("%assistant% wants to run the tests");
	else if (call.input.StringAt("action") == "clean")
		title = B_TRANSLATE("%assistant% wants to clean the project");
	else
		title = B_TRANSLATE("%assistant% wants to build the project");
	title.ReplaceFirst("%assistant%", _AssistantName().String());
	fApprovalTitleView->SetText(title.String());
	fApprovalTitleView->SetToolTip(title.String());
	fApprovalDetailView->SetText(detail.c_str(), (int32)detail.size());
	fApprovalDetailView->SetToolTip(detail.empty() ? NULL : detail.c_str());
	// The scroll view that gives it its border is shown and hidden.
	BView* detailFrame = fApprovalDetailView->Parent();
	if (detail.empty() == fApprovalDetailShown && detailFrame != NULL) {
		if (fApprovalDetailShown)
			detailFrame->Hide();
		else
			detailFrame->Show();
		fApprovalDetailShown = !detail.empty();
	}
	if (!fApprovalShown) {
		_FollowEndAfterLayout();
		fApprovalPanel->Show();
		fApprovalShown = true;
	}

	_SetStatus(B_TRANSLATE("Waiting for your approval"));
	_UpdateControls();
}


void
ChatNavigatorView::_HideApproval()
{
	if (fApprovalShown) {
		_FollowEndAfterLayout();
		fApprovalPanel->Hide();
		fApprovalShown = false;
	}
	fApprovalCall = HiLo::ChatToolCall();
}


// The permission panel asks whether the read_file call may read the file
// at physicalPath, outside the project.
void
ChatNavigatorView::_ShowPermission(const HiLo::ChatToolCall& call,
	const std::string& physicalPath)
{
	fState = kAwaitingPermission;
	fPermissionCall = call;
	fPermissionPath = physicalPath;

	BString title(B_TRANSLATE("%assistant% wants to read a file outside "
		"the project (%tool%)"));
	title.ReplaceFirst("%assistant%", _AssistantName().String());
	title.ReplaceFirst("%tool%", call.name.c_str());
	fPermissionTitleView->SetText(title.String());
	fPermissionTitleView->SetToolTip(title.String());
	fPermissionPathView->SetText(physicalPath.c_str(),
		(int32)physicalPath.size());
	fPermissionPathView->SetToolTip(physicalPath.c_str());
	if (!fPermissionShown) {
		_FollowEndAfterLayout();
		fPermissionPanel->Show();
		fPermissionShown = true;
	}

	_SetStatus(B_TRANSLATE("Waiting for your permission"));
	_UpdateControls();
}


void
ChatNavigatorView::_HidePermission()
{
	if (fPermissionShown) {
		_FollowEndAfterLayout();
		fPermissionPanel->Hide();
		fPermissionShown = false;
	}
	fPermissionCall = HiLo::ChatToolCall();
	fPermissionPath.clear();
	fPermissionPathView->SetText("");
}


// Showing or hiding the proposal panel changes the transcript's height only
// when the window lays its views out again, after the current message. A
// render before that scrolls to the old end; when the panel appears, the
// shrunk transcript then has the last lines below its bottom and is no
// longer within a line of its end, so that no later render would follow
// the end either. So when the transcript is at its end before the change,
// a render is deferred, by the render runner, until the layout settled,
// and it scrolls to the new end; a render before it updates the text and
// leaves it waiting. A reader who scrolled up is not moved.
void
ChatNavigatorView::_FollowEndAfterLayout()
{
	if (Window() == NULL || !fTranscript->IsScrolledToBottom())
		return;
	fFollowEnd = true;
	_ScheduleRender();
	// Without a runner the render ran at once; none waits.
	if (fRenderRunner == NULL)
		fFollowEnd = false;
}


// The reply so far: its texts, and a line for each tool call.
std::string
ChatNavigatorView::_StreamingText() const
{
	if (fState != kRequesting || !fRequestRunning
		|| fRequestGeneration != fGeneration || fCompacting) {
		return std::string();
	}

	std::string text;
	for (const HiLo::ChatContentBlock& block
			: _Assembler().Message().blocks) {
		std::string part;
		if (block.type == "text")
			part = block.text;
		else if (block.type == "tool_use") {
			BString calling(B_TRANSLATE("Calling %tool%" B_UTF8_ELLIPSIS));
			calling.ReplaceFirst("%tool%",
				MarkdownEscaped(block.name).String());
			part = std::string("_") + calling.String() + "_";
		}
		if (part.empty())
			continue;
		if (!text.empty())
			text += "\n\n";
		text += part;
	}
	return text;
}


// Coalesces the renders of a streaming reply, as DocumentView does with its
// preview sync.
void
ChatNavigatorView::_ScheduleRender()
{
	if (fRenderRunner != NULL)
		return;
	if (Window() == NULL) {
		_Render();
		return;
	}

	BMessage message(kMsgChatRender);
	fRenderRunner = new (std::nothrow) BMessageRunner(BMessenger(this),
		&message, kRenderDelay, 1);
	if (fRenderRunner == NULL || fRenderRunner->InitCheck() != B_OK) {
		delete fRenderRunner;
		fRenderRunner = NULL;
		_Render();
	}
}


// Renders the whole transcript; it follows the end unless the reader had
// scrolled up. While the render that follows the end after a change of the
// proposal panel waits, that render stays scheduled.
void
ChatNavigatorView::_Render()
{
	if (!fFollowEnd) {
		delete fRenderRunner;
		fRenderRunner = NULL;
	}

	HiLo::ChatTranscriptLabels labels;
	labels.user = B_TRANSLATE_COMMENT("You",
		"Chat transcript: heading of the user's messages");
	// A model id may hold characters that Markdown reads.
	const BString assistant = MarkdownEscaped(_AssistantName().String());
	labels.assistant = assistant.String();
	labels.calling = B_TRANSLATE("Calling %tool%" B_UTF8_ELLIPSIS);
	BString declined(B_TRANSLATE("%assistant% declined this request "
		"(%category%)."));
	declined.ReplaceFirst("%assistant%", assistant.String());
	labels.declined = declined.String();
	BString declinedNoCategory(B_TRANSLATE("%assistant% declined this "
		"request."));
	declinedNoCategory.ReplaceFirst("%assistant%", assistant.String());
	labels.declinedNoCategory = declinedNoCategory.String();
	labels.cutOff = B_TRANSLATE("The reply was cut off at the token limit.");
	labels.failed = B_TRANSLATE("The request failed: %error%");
	std::string markdown = fSession.TranscriptMarkdown(_StreamingText(),
		labels);

	const bool atBottom = fFollowEnd || fTranscript->IsScrolledToBottom();
	fTranscript->SetMarkdown(markdown.c_str(), (int32)markdown.size());
	if (atBottom)
		fTranscript->ScrollToBottom();
}


// The model's product name (for a Claude model the chat lists) or id, and
// the provider: Anthropic, or the endpoint's name.
static BString
ModelText(ChatHost* host, const std::string& model,
	const std::string& endpointId)
{
	BString modelName(model.c_str());
	BString provider;
	if (endpointId.empty()) {
		// The product names are not translated.
		provider = "Anthropic";
		for (const HiLo::ChatModelInfo& info : HiLo::ChatModels()) {
			if (model == info.id)
				modelName = info.label;
		}
	} else {
		HiLo::ChatEndpoint endpoint;
		if (host != NULL && host->FindChatEndpoint(endpointId, endpoint))
			provider = endpoint.name.c_str();
		else {
			provider = B_TRANSLATE("%endpoint% (no longer configured)");
			provider.ReplaceFirst("%endpoint%", endpointId.c_str());
		}
	}
	BString text(modelName);
	text << " \xE2\x80\x94 " << provider;
	return text;
}


// An empty conversation shows the model its first message will use, the
// one Chat Settings names; a started one shows its own, which it keeps.
void
ChatNavigatorView::_UpdateModelLine()
{
	if (fModelView == NULL)
		return;

	std::string nextModel;
	std::string nextEndpoint;
	if (fHost != NULL) {
		nextModel = fHost->ChatModel().String();
		nextEndpoint = fHost->ChatEndpointId();
	}
	const bool started = !fSession.Messages().empty();
	const std::string model = started ? fSession.Model() : nextModel;
	const std::string endpoint = started ? fSession.Endpoint() : nextEndpoint;
	if (model.empty()) {
		fModelView->SetText("");
		fModelView->SetToolTip((const char*)NULL);
		return;
	}

	BString text(B_TRANSLATE_COMMENT("Model: %model%",
		"Chat: the line above the transcript; %model% is the model and its "
		"provider, such as \"Claude Opus 5.5 \xE2\x80\x94 Anthropic\""));
	text.ReplaceFirst("%model%", ModelText(fHost, model, endpoint).String());
	BString toolTip;
	if (started && (model != nextModel || endpoint != nextEndpoint)
		&& !nextModel.empty()) {
		toolTip = B_TRANSLATE("This conversation keeps the model it started "
			"with; New Conversation uses %model%.");
		toolTip.ReplaceFirst("%model%",
			ModelText(fHost, nextModel, nextEndpoint).String());
	} else {
		toolTip = B_TRANSLATE("Chosen in View > Settings"
			B_UTF8_ELLIPSIS " > Chat; a conversation keeps the model it "
			"started with.");
	}
	fModelView->SetText(text.String());
	fModelView->SetToolTip(toolTip.String());
}


void
ChatNavigatorView::_SetStatus(const char* status)
{
	fStatusView->SetText(status);
	fStatusView->SetToolTip(status);
}


void
ChatNavigatorView::_UpdateControls()
{
	const bool idle = fState == kIdle;
	if (fSendStopShowsStop == idle) {
		fSendStopShowsStop = !idle;
		SetButtonIcon(fSendStopButton, HiLo::ToolBarIconData(idle
				? HiLo::ToolBarIcon::Send : HiLo::ToolBarIcon::Stop),
			idle ? B_TRANSLATE_COMMENT("Send",
					"Button: send the message to Claude")
				: B_TRANSLATE_COMMENT("Stop", "Button: stop Claude's turn"),
			fIconButtonHeight);
	}
	fSendStopButton->SetEnabled(!idle || (fHasProject
		&& !IsBlank(fInputView->Text(), fInputView->TextLength())));
	fNewButton->SetEnabled(!fSession.Messages().empty());
	_UpdateModelLine();
	fHistoryButton->SetEnabled(fHasProject);
	fCompactButton->SetEnabled(idle && fHasProject
		&& fSession.CanCompact());
	fInputView->MakeEditable(fHasProject);
	fApplyButton->SetEnabled(fState == kAwaitingDecision);
	fRejectButton->SetEnabled(fState == kAwaitingDecision);
	fRunButton->SetEnabled(fState == kAwaitingApproval);
	fDenyButton->SetEnabled(fState == kAwaitingApproval);
	fDenyReadButton->SetEnabled(fState == kAwaitingPermission);
	fAllowOnceButton->SetEnabled(fState == kAwaitingPermission);
	fAllowForChatButton->SetEnabled(fState == kAwaitingPermission);
}


void
ChatNavigatorView::_Log(const char* line)
{
	if (fHost != NULL)
		fHost->Log(line);
}
