/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatNavigatorView.h"

#include <Button.h>
#include <Catalog.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <Looper.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>
#include <Window.h>
#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "BuildRunner.h"
#include "MarkdownPreviewView.h"
#include "PluralText.h"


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
		// int32 "mode", a HaikuCode::ChatMode
	kMsgChatRunAction		= 'chRa',
	kMsgChatDenyAction		= 'chDa'
};


// The modes in the order of the Mode menu, which is the order of rising
// autonomy.
static const HaikuCode::ChatMode kModes[] = {
	HaikuCode::ChatMode::Plan,
	HaikuCode::ChatMode::Ask,
	HaikuCode::ChatMode::Allow,
	HaikuCode::ChatMode::Auto
};


// While a reply streams, the transcript is rendered at most this often.
static const bigtime_t kRenderDelay = 150000;
// The most of the Console that build_output returns.
static const size_t kConsoleToolBytes = 64 * 1024;
// ProcessRunner's exit code when the program cannot be executed.
static const int32 kExitNotExecutable = 127;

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


static const char*
ModeLabel(HaikuCode::ChatMode mode)
{
	switch (mode) {
		case HaikuCode::ChatMode::Plan:
			return B_TRANSLATE_COMMENT("Plan", "Chat mode: Claude only reads "
				"and answers with a plan");
		case HaikuCode::ChatMode::Ask:
			return B_TRANSLATE_COMMENT("Ask", "Chat mode: builds, test runs "
				"and changes are approved first");
		case HaikuCode::ChatMode::Allow:
			return B_TRANSLATE_COMMENT("Allow", "Chat mode: builds and tests "
				"run, changes are reviewed");
		case HaikuCode::ChatMode::Auto:
			return B_TRANSLATE_COMMENT("Auto", "Chat mode: nothing asks");
	}
	return "";
}


static const char*
ModeToolTip(HaikuCode::ChatMode mode)
{
	switch (mode) {
		case HaikuCode::ChatMode::Plan:
			return B_TRANSLATE("Plan: Claude reads and searches the project "
				"and answers with a plan; it cannot build, run the tests or "
				"propose changes.");
		case HaikuCode::ChatMode::Ask:
			return B_TRANSLATE("Ask: Claude asks before each build and test "
				"run; you review each proposed change.");
		case HaikuCode::ChatMode::Allow:
			return B_TRANSLATE("Allow: builds and test runs start without "
				"asking; you review each proposed change.");
		case HaikuCode::ChatMode::Auto:
			return B_TRANSLATE("Auto: nothing asks; each proposed change is "
				"applied at once, and Undo reverts it in an open tab.");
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
	fHttpStatus(0),
	fProposalShown(false),
	fApprovalShown(false),
	fMode(HaikuCode::kDefaultChatMode)
{
	fTranscript = new (std::nothrow) MarkdownPreviewView();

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
		.Add(fProposalDescriptionView)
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

	BGroupView* approvalPanel = new (std::nothrow) BGroupView(
		"approvalPanel", B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(approvalPanel)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fApprovalTitleView)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.AddGlue()
			.Add(fDenyButton)
			.Add(fRunButton)
		.End();
	fApprovalPanel = approvalPanel;

	BPopUpMenu* modeMenu = new (std::nothrow) BPopUpMenu("mode");
	for (HaikuCode::ChatMode mode : kModes) {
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

	fSendButton = new (std::nothrow) BButton("send",
		B_TRANSLATE_COMMENT("Send", "Button: send the message to Claude"),
		new (std::nothrow) BMessage(kMsgChatSend));
	fStopButton = new (std::nothrow) BButton("stop",
		B_TRANSLATE_COMMENT("Stop", "Button: stop Claude's turn"),
		new (std::nothrow) BMessage(kMsgChatStop));
	fNewButton = new (std::nothrow) BButton("newConversation",
		B_TRANSLATE("New Conversation"),
		new (std::nothrow) BMessage(kMsgChatNew));
	// The column's buttons are as wide as its widest.
	fSendButton->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fStopButton->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fNewButton->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fStatusView = new (std::nothrow) BStringView("chatStatus", "");
	// Neither the text width nor its maximum may size the navigator pane.
	fStatusView->SetTruncation(B_TRUNCATE_END);
	fStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	// The transcript takes the height the rest does not need.
	BLayoutBuilder::Group<>(this)
		.Add(fTranscript, 1.0f)
		.Add(fProposalPanel, 0.0f)
		.Add(fApprovalPanel, 0.0f)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING, 0.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(inputScroll, 1.0f)
			.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING, 0.0f)
				.Add(fSendButton)
				.Add(fStopButton)
				.Add(fNewButton)
				.AddGlue()
			.End()
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING, 0.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fModeField, 0.0f)
			.Add(fStatusView, 1.0f)
		.End();

	fProposalPanel->Hide();
	fApprovalPanel->Hide();
	_SetStatus(B_TRANSLATE("No project"));
	_UpdateControls();
}


ChatNavigatorView::~ChatNavigatorView()
{
	delete fRenderRunner;
	// Waits for the runner thread; a curl still running is stopped.
	delete fRunner;
	HaikuCode::RemoveChatRequestFiles(fRequestFiles);
}


void
ChatNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fApplyButton->SetTarget(this);
	fRejectButton->SetTarget(this);
	fRunButton->SetTarget(this);
	fDenyButton->SetTarget(this);
	fModeField->Menu()->SetTargetForItems(this);
	fSendButton->SetTarget(this);
	fStopButton->SetTarget(this);
	fNewButton->SetTarget(this);

	// A messenger to a view needs the view's looper.
	if (fRunner == NULL)
		fRunner = new (std::nothrow) BuildRunner(BMessenger(this));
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

		case kMsgChatNew:
			_ResetConversation();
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
			if (message->FindInt32("mode", &mode) == B_OK)
				_SetMode((HaikuCode::ChatMode)mode);
			break;
		}

		case kMsgChatRunAction:
			_Approve(true);
			break;

		case kMsgChatDenyAction:
			_Approve(false);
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

	fMode = fHost->ChatMode();
	for (int32 i = 0; i < fModeField->Menu()->CountItems(); i++) {
		BMenuItem* item = fModeField->Menu()->ItemAt(i);
		item->SetMarked(item->Message() != NULL
			&& item->Message()->GetInt32("mode", -1) == (int32)fMode);
	}
	fModeField->SetToolTip(ModeToolTip(fMode));
}


void
ChatNavigatorView::SetProject(const HaikuCode::Project& project)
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
	fSession.SetSystemPrompt(HaikuCode::ChatSystemPrompt(project.name,
		project.directory));
	fSession.SetTools(HaikuCode::ChatToolDefinitions());
	if (fHost != NULL)
		fSession.SetModel(fHost->ChatModel().String());
	_SetStatus(ReadyText());
	_UpdateControls();
}


void
ChatNavigatorView::Clear()
{
	_ResetConversation();
	fHasProject = false;
	fProject = HaikuCode::Project();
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
		content = HaikuCode::BuildOutcomeText(fAction, exitCode, errors,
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
		content = HaikuCode::TestOutcomeText(exitCode, passed, failed,
			errors) + "\n" + kNoSummaryHint;
		note = B_TRANSLATE("The test run ended without a summary (exit code "
			"%code%)");
		note.ReplaceFirst("%code%", NumberText(exitCode).String());
	} else {
		content = HaikuCode::TestOutcomeText(exitCode, passed, failed,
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


// Stops the turn and forgets the conversation; a curl or an action that
// still runs ends unheard.
void
ChatNavigatorView::_ResetConversation()
{
	fGeneration++;
	fRequestDeferred = false;
	if (fRequestRunning && fRunner != NULL)
		fRunner->Stop();
	if (fState == kRunningAction && fHost != NULL)
		fHost->StopChatAction();

	fState = kIdle;
	fStopRequested = false;
	fActionCallId.clear();
	fAction.clear();
	_HideProposal();
	_HideApproval();
	fSession.Clear();
	fParser = HaikuCode::SseParser();
	fAssembler = HaikuCode::ChatStreamAssembler();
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

	// A model chosen in the settings applies from the next conversation;
	// a conversation stays with the model it started with.
	if (fSession.Messages().empty())
		fSession.SetModel(fHost->ChatModel().String());
	// The mode's note goes to Claude with the first text of a conversation
	// and again after the mode changed.
	fSession.AddUserMessage(ValidUtf8(std::string(fInputView->Text(),
		fInputView->TextLength())), HaikuCode::ChatModeNote(fMode));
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
			if (fHost != NULL)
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
			// The waiting build or test run is answered as not run.
			_StopPendingCalls();
			_EndTurn(StoppedText());
			_Render();
			return;
	}
	_UpdateControls();
}


void
ChatNavigatorView::_StartRequest()
{
	fState = kRequesting;
	_UpdateControls();
	if (fRequestRunning) {
		// A request of a cleared conversation is still ending; this one
		// starts when it has.
		fRequestDeferred = true;
		_SetStatus(B_TRANSLATE("Waiting for Claude" B_UTF8_ELLIPSIS));
		return;
	}

	BString key;
	BString source;
	if (fHost == NULL || !fHost->ChatApiKey(key, source)) {
		_FailTurn(B_TRANSLATE("No API key is configured. Set one in View > "
			"Chat Settings" B_UTF8_ELLIPSIS " or export ANTHROPIC_API_KEY."));
		return;
	}
	if (source != fKeySource) {
		fKeySource = source;
		BString line(B_TRANSLATE("Chat: the API key comes from %source%."));
		line.ReplaceFirst("%source%", source.String());
		_Log(line.String());
	}

	const char* baseUrl = getenv("ANTHROPIC_BASE_URL");
	const std::string url = baseUrl != NULL ? baseUrl : "";
	if (url != fBaseUrl) {
		fBaseUrl = url;
		if (!url.empty()) {
			BString line(B_TRANSLATE("Chat: requests go to %url% "
				"(ANTHROPIC_BASE_URL)."));
			line.ReplaceFirst("%url%", url.c_str());
			_Log(line.String());
		}
	}

	HaikuCode::ChatRequestFiles files;
	std::string error;
	if (!HaikuCode::WriteChatRequestFiles(
			fHost->ChatRequestDirectory().String(), key.String(), url,
			HaikuCode::ChatModelSupportsFallbacks(fSession.Model()),
			fSession.BuildRequest(), files, error)) {
		BString text(B_TRANSLATE("Could not write the request: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		_FailTurn(text.String());
		return;
	}

	status_t status = B_NO_MEMORY;
	if (fRunner != NULL) {
		status = fRunner->Start(HaikuCode::ChatCurlCommand(files),
			kMsgChatFinished, error, false, kMsgChatOutput);
	}
	if (status != B_OK) {
		HaikuCode::RemoveChatRequestFiles(files);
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
	fParser = HaikuCode::SseParser();
	fAssembler = HaikuCode::ChatStreamAssembler();
	fHttpStatus = 0;
	_SetStatus(B_TRANSLATE("Waiting for Claude" B_UTF8_ELLIPSIS));
}


void
ChatNavigatorView::_RequestOutput(const char* line)
{
	if (!fRequestRunning || fRequestGeneration != fGeneration)
		return;

	int32_t status;
	if (HaikuCode::ParseChatStatusLine(line, status)) {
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
	HaikuCode::RemoveChatRequestFiles(fRequestFiles);
	fRequestFiles = HaikuCode::ChatRequestFiles();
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

	if (fAssembler.IsComplete()) {
		fSession.AddAssistantMessage(fAssembler.Message());
		fAssembler = HaikuCode::ChatStreamAssembler();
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
		fAssembler = HaikuCode::ChatStreamAssembler();
		_StopTurn();
		return;
	}

	std::string error;
	if (fAssembler.IsFailed())
		error = fAssembler.Error();
	else if (exitCode == kExitNotExecutable) {
		error = B_TRANSLATE("curl could not be run. Install it with "
			"\"pkgman install curl\".");
	} else {
		error = HaikuCode::ChatErrorText(fHttpStatus, fParser.StrayLines());
		// A stream that broke off after a good start.
		if (fHttpStatus == 200 && error == "HTTP 200")
			error = B_TRANSLATE("The reply ended before it was complete.");
	}
	fAssembler = HaikuCode::ChatStreamAssembler();
	_FailTurn(error.c_str());
}


void
ChatNavigatorView::_DrainEvents()
{
	HaikuCode::SseEvent event;
	while (fParser.NextEvent(event)) {
		fAssembler.HandleEvent(event);
		switch (fAssembler.LastChange()) {
			case HaikuCode::ChatStreamAssembler::Change::Started:
				_SetStatus(B_TRANSLATE("Claude is replying" B_UTF8_ELLIPSIS));
				break;

			case HaikuCode::ChatStreamAssembler::Change::TextDelta:
				_ScheduleRender();
				break;

			case HaikuCode::ChatStreamAssembler::Change::BlockStarted:
			{
				const HaikuCode::ChatMessage& message = fAssembler.Message();
				const size_t index = fAssembler.LastBlockIndex();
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
	const std::vector<HaikuCode::ChatToolCall> calls
		= fSession.PendingToolCalls();
	for (const HaikuCode::ChatToolCall& call : calls) {
		if (!_RunTool(call)) {
			_Render();
			_UpdateControls();
			return;
		}
	}

	_Render();
	if (fSession.NeedsRequest())
		_StartRequest();
	else
		_EndTurn(ReadyText());
}


// Answers the call at once and returns true, or starts what it waits for
// and returns false.
bool
ChatNavigatorView::_RunTool(const HaikuCode::ChatToolCall& call)
{
	const HaikuCode::ChatTool tool = HaikuCode::ChatToolForName(call.name);
	const HaikuCode::ChatCallAction action
		= HaikuCode::ChatCallActionFor(fMode, tool);
	if (action == HaikuCode::ChatCallAction::Refuse) {
		BString note(B_TRANSLATE("%tool% was refused: the chat is in Plan "
			"mode"));
		note.ReplaceFirst("%tool%", MarkdownEscaped(call.name).String());
		_Answer(call.id, HaikuCode::ChatModeRefusal(tool), true, note);
		return true;
	}

	std::string error;
	bool valid = !call.inputInvalid;
	if (!valid)
		error = kInvalidJsonResult;
	else
		valid = HaikuCode::ValidateToolInput(tool, call.input, error);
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
		case HaikuCode::ChatTool::ListFiles:
			_Answer(call.id, HaikuCode::ListFilesResult(fProject), false,
				B_TRANSLATE("Listed the project's files"));
			return true;

		case HaikuCode::ChatTool::ReadFile:
			_ReadFile(call);
			return true;

		case HaikuCode::ChatTool::SearchProject:
		{
			const std::string query = call.input.StringAt("query");
			const std::vector<HaikuCode::SearchMatch> matches
				= fHost->SearchProject(query,
					call.input.BoolAt("match_case", false));
			BString note(B_TRANSLATE("Searched for \xE2\x80\x9C%query%"
				"\xE2\x80\x9D: %matches%"));
			note.ReplaceFirst("%query%", MarkdownEscaped(query).String());
			note.ReplaceFirst("%matches%", PluralText(
				B_TRANSLATE("{0, plural, one{# match} other{# matches}}"),
				(int32)matches.size()).String());
			_Answer(call.id, HaikuCode::SearchResultText(matches), false,
				note);
			return true;
		}

		case HaikuCode::ChatTool::BuildIssues:
			_Answer(call.id, HaikuCode::IssuesResultText(fHost->BuildIssues()),
				false, B_TRANSLATE("Read the build issues"));
			return true;

		case HaikuCode::ChatTool::BuildOutput:
		{
			const BString console = fHost->ConsoleText();
			_Answer(call.id, HaikuCode::TailText(
				std::string(console.String(), console.Length()),
				kConsoleToolBytes), false, B_TRANSLATE("Read the Console"));
			return true;
		}

		case HaikuCode::ChatTool::Build:
		case HaikuCode::ChatTool::RunTests:
			if (action == HaikuCode::ChatCallAction::AskFirst) {
				_ShowApproval(call);
				return false;
			}
			return _StartAction(call);

		case HaikuCode::ChatTool::ProposeChange:
			return _ProposeChange(call,
				action == HaikuCode::ChatCallAction::Apply);

		case HaikuCode::ChatTool::Unknown:
			// ValidateToolInput() refuses an unknown tool.
			break;
	}
	return true;
}


// Starts the build, clean or test run of a checked call and returns false;
// answers it at once and returns true when it cannot start.
bool
ChatNavigatorView::_StartAction(const HaikuCode::ChatToolCall& call)
{
	const bool tests = HaikuCode::ChatToolForName(call.name)
		== HaikuCode::ChatTool::RunTests;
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


void
ChatNavigatorView::_ReadFile(const HaikuCode::ChatToolCall& call)
{
	const std::string path = call.input.StringAt("path");
	BString note(B_TRANSLATE("Could not read %path%"));
	note.ReplaceFirst("%path%", MarkdownEscaped(path).String());
	if (!HaikuCode::IsAllowedToolPath(fProject, path)) {
		_Answer(call.id, "\"" + path + "\" is not a safe project-relative "
			"path: give the path relative to the project directory, as "
			"list_files prints it.", true, note);
		return;
	}

	std::string text;
	bool exists = false;
	std::string error;
	if (!fHost->ReadProjectFile(path, text, exists, error)) {
		_Answer(call.id, "Could not read \"" + path + "\": " + error, true,
			note);
		return;
	}
	if (!exists) {
		_Answer(call.id, "There is no file \"" + path + "\" in the project "
			"directory.", true, note);
		return;
	}
	if (!IsValidUtf8(text)) {
		_Answer(call.id, kNotUtf8Result, true, note);
		return;
	}

	std::string result;
	if (!HaikuCode::ReadFileResult(text, call.input, result, error)) {
		_Answer(call.id, error, true, note);
		return;
	}
	note = B_TRANSLATE("Read %path%");
	note.ReplaceFirst("%path%", MarkdownEscaped(path).String());
	_Answer(call.id, result, false, note);
}


// The proposal is made against the file's current text, the open tab's
// when there is one; an invalid proposal is answered at once, and so is a
// valid one when apply is set (Auto mode), which is applied as if Apply had
// been pressed. Otherwise it waits in the proposal panel.
bool
ChatNavigatorView::_ProposeChange(const HaikuCode::ChatToolCall& call,
	bool apply)
{
	const std::string path = call.input.StringAt("path");
	BString note(B_TRANSLATE("Change to %path%: invalid"));
	note.ReplaceFirst("%path%", MarkdownEscaped(path).String());

	std::string text;
	bool exists = false;
	std::string error;
	// MakeChangeProposal() itself refuses a path that IsAllowedToolPath()
	// refuses.
	if (HaikuCode::IsAllowedToolPath(fProject, path)) {
		if (!fHost->ReadProjectFile(path, text, exists, error)) {
			_Answer(call.id, "Could not read \"" + path + "\": " + error,
				true, note);
			return true;
		}
		if (exists && !IsValidUtf8(text)) {
			_Answer(call.id, kNotUtf8Result, true, note);
			return true;
		}
	}

	HaikuCode::ChangeProposal proposal;
	if (!HaikuCode::MakeChangeProposal(fProject, call.input, exists, text,
			proposal, error)) {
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
	const HaikuCode::ChangeProposal proposal = fProposal;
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
	const HaikuCode::ChangeProposal& proposal, bool automatic)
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

	const HaikuCode::ChatToolCall call = fApprovalCall;
	_HideApproval();

	if (run) {
		if (!_StartAction(call)) {
			_Render();
			_UpdateControls();
			return;
		}
	} else {
		const HaikuCode::ChatTool tool = HaikuCode::ChatToolForName(call.name);
		const std::string action = call.input.StringAt("action");
		BString note;
		if (tool == HaikuCode::ChatTool::RunTests)
			note = B_TRANSLATE("You denied the test run");
		else if (action == "clean")
			note = B_TRANSLATE("You denied the clean");
		else
			note = B_TRANSLATE("You denied the build");
		_Answer(call.id, HaikuCode::ChatDeniedResult(tool, action), false,
			note);
	}
	_RunPendingTools();
}


// The new mode decides the calls that are not decided yet: those still to
// run, and the one that waits in the approval or the proposal panel when
// the new mode would treat it otherwise (a build waiting in Ask mode runs
// in Allow, a waiting change is applied in Auto, either is refused in
// Plan); the panel is then hidden and the call runs again under the new
// mode. A build or test run that already runs goes on.
void
ChatNavigatorView::_SetMode(HaikuCode::ChatMode mode)
{
	if (mode == fMode)
		return;

	const HaikuCode::ChatMode previous = fMode;
	fMode = mode;
	fModeField->SetToolTip(ModeToolTip(fMode));
	if (fHost != NULL)
		fHost->SetChatMode(fMode);

	HaikuCode::ChatTool waiting = HaikuCode::ChatTool::Unknown;
	if (fState == kAwaitingApproval)
		waiting = HaikuCode::ChatToolForName(fApprovalCall.name);
	else if (fState == kAwaitingDecision)
		waiting = HaikuCode::ChatTool::ProposeChange;
	else
		return;
	if (HaikuCode::ChatCallActionFor(previous, waiting)
			== HaikuCode::ChatCallActionFor(fMode, waiting)) {
		return;
	}

	// The waiting call is still the first one without a result.
	_HideApproval();
	_HideProposal();
	_RunPendingTools();
}


// Every call that still waits gets the stopped result; the transcript says
// that each was not run, except for a proposal whose note says so already.
void
ChatNavigatorView::_StopPendingCalls()
{
	for (const HaikuCode::ChatToolCall& call : fSession.PendingToolCalls()) {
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
	fRequestDeferred = false;
	fActionCallId.clear();
	fAction.clear();
	_HideProposal();
	_HideApproval();
	_SetStatus(status);
	_UpdateControls();
}


void
ChatNavigatorView::_ShowProposal(const std::string& id,
	const HaikuCode::ChangeProposal& proposal)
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
	fProposal = HaikuCode::ChangeProposal();
	fProposalDescriptionView->SetText("");
	fDiffView->SetText("");
}


// The approval panel asks whether the build, clean or test run of call may
// run.
void
ChatNavigatorView::_ShowApproval(const HaikuCode::ChatToolCall& call)
{
	fState = kAwaitingApproval;
	fApprovalCall = call;

	const char* title;
	if (HaikuCode::ChatToolForName(call.name) == HaikuCode::ChatTool::RunTests)
		title = B_TRANSLATE("Claude wants to run the tests");
	else if (call.input.StringAt("action") == "clean")
		title = B_TRANSLATE("Claude wants to clean the project");
	else
		title = B_TRANSLATE("Claude wants to build the project");
	fApprovalTitleView->SetText(title);
	fApprovalTitleView->SetToolTip(title);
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
	fApprovalCall = HaikuCode::ChatToolCall();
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
		|| fRequestGeneration != fGeneration) {
		return std::string();
	}

	std::string text;
	for (const HaikuCode::ChatContentBlock& block
			: fAssembler.Message().blocks) {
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

	HaikuCode::ChatTranscriptLabels labels;
	labels.user = B_TRANSLATE_COMMENT("You",
		"Chat transcript: heading of the user's messages");
	labels.assistant = B_TRANSLATE_COMMENT("Claude",
		"Chat transcript: heading of the replies; the name of the model");
	labels.calling = B_TRANSLATE("Calling %tool%" B_UTF8_ELLIPSIS);
	labels.declined = B_TRANSLATE("Claude declined this request "
		"(%category%).");
	labels.declinedNoCategory = B_TRANSLATE("Claude declined this request.");
	labels.cutOff = B_TRANSLATE("The reply was cut off at the token limit.");
	labels.failed = B_TRANSLATE("The request failed: %error%");
	std::string markdown = fSession.TranscriptMarkdown(_StreamingText(),
		labels);

	const bool atBottom = fFollowEnd || fTranscript->IsScrolledToBottom();
	fTranscript->SetMarkdown(markdown.c_str(), (int32)markdown.size());
	if (atBottom)
		fTranscript->ScrollToBottom();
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
	fSendButton->SetEnabled(fHasProject && idle
		&& !IsBlank(fInputView->Text(), fInputView->TextLength()));
	fStopButton->SetEnabled(!idle);
	fNewButton->SetEnabled(!fSession.Messages().empty());
	fInputView->MakeEditable(fHasProject);
	fApplyButton->SetEnabled(fState == kAwaitingDecision);
	fRejectButton->SetEnabled(fState == kAwaitingDecision);
	fRunButton->SetEnabled(fState == kAwaitingApproval);
	fDenyButton->SetEnabled(fState == kAwaitingApproval);
}


void
ChatNavigatorView::_Log(const char* line)
{
	if (fHost != NULL)
		fHost->Log(line);
}
