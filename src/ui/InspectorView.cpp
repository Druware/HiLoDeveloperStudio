/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "InspectorView.h"

#include <Catalog.h>
#include <CheckBox.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Path.h>
#include <ScrollView.h>
#include <StorageDefs.h>
#include <StringItem.h>
#include <StringView.h>
#include <TabView.h>
#include <TextView.h>
#include <Window.h>
#include <fstream>
#include <new>
#include <sstream>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "BuildRunner.h"
#include "IconTabView.h"
#include "MarkdownPreviewView.h"
#include "Messages.h"
#include "NavigatorIcons.h"
#include "PluralText.h"
#include "ProjectEdit.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "InspectorView"


enum {
	kMsgMembershipBoxToggled	= 'mbTg',
	kMsgInspectorTabSelected	= 'iTab',
	kMsgHistoryLine				= 'iHLn',
	kMsgHistoryFinished			= 'iHFn',
	kMsgHistoryOpen				= 'iHOp',
	kMsgHeadersOutput			= 'iXOt',
	kMsgHeadersIndexed			= 'iXFn',
	kMsgCommitLine				= 'cmLn',
	kMsgCommitFinished			= 'cmFn'
};

enum {
	kFileTab = 0,
	kHistoryTab,
	kQuickReferenceTab
};

// The exit status of a command that could not be run.
static const int32 kCommandNotFound = 127;


// Icon tabs (IconTabView) that tell the Inspector which tab was selected,
// by the user or otherwise.
class InspectorTabView : public IconTabView {
public:
								InspectorTabView(BHandler* owner);

	virtual	void				Select(int32 index);

private:
			BHandler*			fOwner;
};


InspectorTabView::InspectorTabView(BHandler* owner)
	:
	IconTabView("inspectorTabs"),
	fOwner(owner)
{
}


void
InspectorTabView::Select(int32 index)
{
	BTabView::Select(index);
	if (fOwner->Looper() == NULL)
		return;
	BMessage selected(kMsgInspectorTabSelected);
	selected.AddInt32("index", index);
	BMessenger(fOwner).SendMessage(&selected);
}


// The History list: a single click opens the commit, as do a double-click
// and Enter (the list's own invocations).
class HistoryListView : public BListView {
public:
								HistoryListView();

	virtual	void				MouseDown(BPoint where);
};


HistoryListView::HistoryListView()
	:
	BListView("history")
{
}


void
HistoryListView::MouseDown(BPoint where)
{
	BListView::MouseDown(where);
	int32 clicks = 1;
	if (Window() != NULL && Window()->CurrentMessage() != NULL)
		Window()->CurrentMessage()->FindInt32("clicks", &clicks);
	if (clicks == 1 && IndexOf(where) >= 0)
		Invoke();
}


// One commit, as git show --stat prints it, read on a runner of its own.
class CommitWindow : public BWindow {
public:
								CommitWindow(BRect parentFrame,
									const char* title,
									const HiLo::Command& command);
	virtual						~CommitWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			BTextView*			fTextView;
			BuildRunner*		fRunner;
			bool				fHasOutput;
};


CommitWindow::CommitWindow(BRect parentFrame, const char* title,
	const HiLo::Command& command)
	:
	BWindow(BRect(0, 0, 599, 459), title, B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fRunner(NULL),
	fHasOutput(false)
{
	fTextView = new (std::nothrow) BTextView("commit");
	fTextView->SetExplicitMinSize(BSize(300, 200));
	fTextView->SetStylable(false);
	fTextView->SetFontAndColor(be_fixed_font);
	fTextView->SetWordWrap(false);
	// SetWordWrap() scrolls the still unattached view by its left inset.
	fTextView->ScrollTo(B_ORIGIN);
	fTextView->MakeEditable(false);
	BScrollView* scrollView = new (std::nothrow) BScrollView("commitScroll",
		fTextView, 0, true, true, B_NO_BORDER);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(scrollView);
	CenterIn(parentFrame);

	fRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	std::string error;
	if (fRunner == NULL || fRunner->Start(command, kMsgCommitFinished, error,
			false, kMsgCommitLine) != B_OK) {
		BString text(B_TRANSLATE("Could not run git: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		fTextView->SetText(text.String());
	}
}


CommitWindow::~CommitWindow()
{
	delete fRunner;
}


void
CommitWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCommitLine:
		{
			const char* line;
			if (message->FindString("line", &line) != B_OK)
				break;
			fTextView->Insert(fTextView->TextLength(), line, strlen(line));
			fTextView->Insert(fTextView->TextLength(), "\n", 1);
			fHasOutput = true;
			break;
		}

		case kMsgCommitFinished:
			if (message->GetInt32("exit_code", 0) != 0 && !fHasOutput) {
				fTextView->SetText(
					B_TRANSLATE("git could not show the commit."));
			}
			fTextView->ScrollTo(B_ORIGIN);
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


// The leaf and the directory of an absolute path.
static void
SplitPath(const BString& path, std::string& directory, std::string& leaf)
{
	const std::string text = path.String();
	const size_t slash = text.rfind('/');
	directory = slash == std::string::npos ? "." : text.substr(0, slash);
	if (directory.empty())
		directory = "/";
	leaf = slash == std::string::npos ? text : text.substr(slash + 1);
}


static bool
ReadWholeFile(const std::string& path, std::string& text)
{
	std::ifstream file(path, std::ios::binary);
	if (!file.is_open())
		return false;
	std::ostringstream contents;
	contents << file.rdbuf();
	text = contents.str();
	return !file.bad();
}


// A comment as Markdown: its lines as they are, escaped, Doxygen's \param
// and \return lines (or @param and @return) as a list.
static void
AppendComment(BString& markdown, const std::string& comment)
{
	std::istringstream stream(comment);
	std::string line;
	bool inList = false;
	while (std::getline(stream, line)) {
		size_t start = line.find_first_not_of(" \t");
		const std::string text = start == std::string::npos
			? std::string() : line.substr(start);
		const bool param = text.compare(0, 7, "\\param ") == 0
			|| text.compare(0, 7, "@param ") == 0;
		const bool returns = text.compare(0, 7, "\\return") == 0
			|| text.compare(0, 7, "@return") == 0;
		if (param) {
			std::string rest = text.substr(7);
			const size_t space = rest.find(' ');
			const std::string name = rest.substr(0, space);
			const std::string description = space == std::string::npos
				? std::string() : rest.substr(space + 1);
			if (!inList)
				markdown << "\n";
			markdown << "- **" << HiLo::EscapeMarkdown(name).c_str() << "** "
				<< HiLo::EscapeMarkdown(description).c_str() << "\n";
			inList = true;
		} else if (returns) {
			const size_t space = text.find(' ');
			const std::string description = space == std::string::npos
				? std::string() : text.substr(space + 1);
			if (!inList)
				markdown << "\n";
			markdown << "- *" << B_TRANSLATE_COMMENT("Returns",
				"Quick Reference: before the description of a function's "
				"return value") << "* "
				<< HiLo::EscapeMarkdown(description).c_str() << "\n";
			inList = true;
		} else if (text.empty()) {
			markdown << "\n";
			inList = false;
		} else {
			if (inList)
				markdown << "\n";
			inList = false;
			markdown << HiLo::EscapeMarkdown(text).c_str() << "\n";
		}
	}
	markdown << "\n";
}


static BStringView*
LabelView(const char* label)
{
	BStringView* view = new (std::nothrow) BStringView(NULL, label);
	view->SetAlignment(B_ALIGN_RIGHT);
	return view;
}


static BStringView*
ValueView(const char* name)
{
	BStringView* view = new (std::nothrow) BStringView(name, "");
	view->SetTruncation(B_TRUNCATE_MIDDLE);
	view->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return view;
}


static BStringView*
HeadingView(const char* name, const char* text)
{
	BStringView* view = new (std::nothrow) BStringView(name, text);
	view->SetFont(be_bold_font);
	return view;
}


InspectorView::InspectorView()
	:
	BGroupView("inspector", B_VERTICAL, 0),
	fHistoryRunner(NULL),
	fHistoryRestart(false),
	fReferenceShown(false),
	fHeaderRunner(NULL),
	fHeaderState(kHeadersNotIndexed)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fNameView = ValueView("name");
	fTypeView = ValueView("type");
	fPathView = ValueView("fullPath");
	fMembershipGroup = new (std::nothrow) BGroupView("membership",
		B_VERTICAL, 0);

	BGroupView* fileTab = new (std::nothrow) BGroupView("fileTab",
		B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(fileTab)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(HeadingView("fileInspector", B_TRANSLATE("File Inspector")))
		.AddGrid(B_USE_HALF_ITEM_SPACING, B_USE_HALF_ITEM_SPACING)
			.Add(LabelView(B_TRANSLATE("Name")), 0, 0)
			.Add(fNameView, 1, 0)
			.Add(LabelView(B_TRANSLATE("Type")), 0, 1)
			.Add(fTypeView, 1, 1)
			.Add(LabelView(B_TRANSLATE("Full Path")), 0, 2)
			.Add(fPathView, 1, 2)
			.SetColumnWeight(1, 1.0f)
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(HeadingView("targetMembership",
			B_TRANSLATE("Target Membership")))
		.Add(fMembershipGroup)
		.AddGlue();

	fHistoryView = new (std::nothrow) HistoryListView();
	// Fixed limits, so that neither the items nor their absence size the
	// pane.
	fHistoryView->SetExplicitMinSize(BSize(100, 60));
	fHistoryView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED,
		B_SIZE_UNLIMITED));
	fHistoryView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgHistoryOpen));
	BScrollView* historyScroll = new (std::nothrow) BScrollView(
		"historyScroll", fHistoryView, 0, true, true, B_FANCY_BORDER);
	fHistoryStatus = new (std::nothrow) BStringView("historyStatus", "");
	fHistoryStatus->SetTruncation(B_TRUNCATE_END);
	fHistoryStatus->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fHistoryStatus->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED,
		B_SIZE_UNSET));

	BGroupView* historyTab = new (std::nothrow) BGroupView("historyTab",
		B_VERTICAL, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Group<>(historyTab)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fHistoryStatus)
		.Add(historyScroll);

	fReferenceView = new (std::nothrow) MarkdownPreviewView(B_FANCY_BORDER);
	BGroupView* referenceTab = new (std::nothrow) BGroupView("referenceTab",
		B_VERTICAL, 0);
	BLayoutBuilder::Group<>(referenceTab)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fReferenceView);

	fTabView = new (std::nothrow) InspectorTabView(this);
	fTabView->SetBorder(B_NO_BORDER);
	// A tab view's maximum is its container's, which the tabs would cap.
	fTabView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	// In the order of kFileTab, kHistoryTab and kQuickReferenceTab.
	fTabView->AddIconTab(fileTab, B_TRANSLATE_COMMENT("File",
		"Inspector tab: the current document's file and target membership"),
		HiLo::InspectorIconData(HiLo::InspectorIcon::File));
	fTabView->AddIconTab(historyTab, B_TRANSLATE_COMMENT("History",
		"Inspector tab: the git commits that changed the file"),
		HiLo::InspectorIconData(HiLo::InspectorIcon::History));
	fTabView->AddIconTab(referenceTab, B_TRANSLATE_COMMENT(
		"Quick Reference", "Inspector tab: the documentation of the name at "
		"the caret"),
		HiLo::InspectorIconData(HiLo::InspectorIcon::QuickReference));

	BLayoutBuilder::Group<>(this)
		.Add(fTabView);

	SetQuickReference(HiLo::SymbolReference(),
		std::vector<HiLo::IndexedSymbol>(), std::string(),
		std::vector<std::string>());
}


// The runners' destructors stop their processes.
InspectorView::~InspectorView()
{
	delete fHistoryRunner;
	delete fHeaderRunner;
	if (!fHeaderTagsPath.empty())
		unlink(fHeaderTagsPath.c_str());
}


void
InspectorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fHistoryView->SetTarget(this);
	if (fHistoryRunner == NULL)
		fHistoryRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	if (fHeaderRunner == NULL)
		fHeaderRunner = new (std::nothrow) BuildRunner(BMessenger(this));
}


void
InspectorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgMembershipBoxToggled:
			break;

		case kMsgInspectorTabSelected:
			_TabSelected(message->GetInt32("index", -1));
			return;

		case kMsgHistoryLine:
			_HistoryLine(message->GetString("line", ""));
			return;

		case kMsgHistoryFinished:
			_HistoryFinished(message->GetInt32("exit_code", -1));
			return;

		case kMsgHistoryOpen:
			_ShowCommit(message->GetInt32("index", -1));
			return;

		case kMsgHeadersOutput:
			// ctags writes the tags to a file; this is only its chatter.
			return;

		case kMsgHeadersIndexed:
			_HeadersIndexed(message->GetInt32("exit_code", -1));
			return;

		default:
			BGroupView::MessageReceived(message);
			return;
	}

	// A check box changed: tell the window which target and what it wants.
	const char* target;
	if (message->FindString("target", &target) != B_OK || Window() == NULL)
		return;

	for (BCheckBox* box : fMembershipBoxes) {
		if (strcmp(box->Label(), target) != 0)
			continue;

		BMessage request(kMsgToggleTargetMembership);
		request.AddString("path", fRelativePath.String());
		request.AddString("target", target);
		request.AddBool("member", box->Value() == B_CONTROL_ON);
		Window()->PostMessage(&request);
		break;
	}
}


void
InspectorView::SetFile(const entry_ref& ref)
{
	fNameView->SetText(ref.name);

	BPath path(&ref);
	fPathView->SetText(path.InitCheck() == B_OK ? path.Path() : "");
	fFilePath = path.InitCheck() == B_OK ? path.Path() : "";
	if (fTabView->Selection() == kHistoryTab)
		_LoadHistory();

	char type[B_MIME_TYPE_LENGTH];
	BNode node(&ref);
	BNodeInfo info(&node);
	if (node.InitCheck() == B_OK && info.InitCheck() == B_OK
		&& info.GetType(type) == B_OK) {
		fTypeView->SetText(type);
		return;
	}

	const char* extension = ref.name != NULL ? strrchr(ref.name, '.') : NULL;
	if (extension != NULL && extension != ref.name && extension[1] != '\0')
		fTypeView->SetText(extension + 1);
	else
		fTypeView->SetText(B_TRANSLATE("Unknown"));
}


void
InspectorView::SetProjectFile(const HiLo::Project* project,
	const char* relativePath)
{
	for (BCheckBox* box : fMembershipBoxes) {
		box->RemoveSelf();
		delete box;
	}
	fMembershipBoxes.clear();
	fRelativePath = relativePath != NULL ? relativePath : "";
	if (project == NULL || relativePath == NULL)
		return;

	const std::vector<std::string> members
		= HiLo::TargetsContaining(*project, relativePath);
	for (const HiLo::Target& target : project->targets) {
		BMessage* message
			= new (std::nothrow) BMessage(kMsgMembershipBoxToggled);
		if (message != NULL)
			message->AddString("target", target.name.c_str());
		BCheckBox* box = new (std::nothrow) BCheckBox(target.name.c_str(),
			target.name.c_str(), message);
		if (box == NULL)
			continue;

		bool member = false;
		for (const std::string& name : members)
			member = member || name == target.name;
		box->SetValue(member ? B_CONTROL_ON : B_CONTROL_OFF);
		fMembershipGroup->GroupLayout()->AddView(box);
		box->SetTarget(this);
		fMembershipBoxes.push_back(box);
	}
}


void
InspectorView::Clear()
{
	fNameView->SetText("");
	fTypeView->SetText("");
	fPathView->SetText("");
	SetProjectFile(NULL, NULL);
	fFilePath = "";
	if (fTabView->Selection() == kHistoryTab)
		_LoadHistory();
}


bool
InspectorView::IsQuickReferenceShown() const
{
	return fTabView->Selection() == kQuickReferenceTab;
}


// The same reference is not shown again, unless the Haiku headers were
// indexed meanwhile.
void
InspectorView::SetQuickReference(const HiLo::SymbolReference& reference,
	const std::vector<HiLo::IndexedSymbol>& projectSymbols,
	const std::string& projectDirectory,
	const std::vector<std::string>& documents)
{
	if (fReferenceShown && reference == fReference
		&& projectDirectory == fProjectDirectory && documents == fDocuments) {
		return;
	}

	if (!(reference == fReference))
		fServerReference.clear();
	fReference = reference;
	fProjectSymbols = projectSymbols;
	fProjectDirectory = projectDirectory;
	fDocuments = documents;
	if (!fReference.name.empty())
		_IndexHeaders();
	_ShowQuickReference();
}


void
InspectorView::SetServerReference(const std::string& markdown)
{
	if (markdown == fServerReference)
		return;
	fServerReference = markdown;
	if (IsQuickReferenceShown())
		_ShowQuickReference();
}


void
InspectorView::_TabSelected(int32 index)
{
	if (index == kHistoryTab)
		_LoadHistory();
	else if (index == kQuickReferenceTab && Window() != NULL)
		Window()->PostMessage(kMsgQuickReferenceShown);
}


// git log for the file the File tab shows, unless its history is listed
// already. A git log still running for another file is stopped first; its
// end starts this one.
void
InspectorView::_LoadHistory()
{
	if (fFilePath == fHistoryPath)
		return;
	if (fHistoryRunner != NULL && fHistoryRunner->IsRunning()) {
		if (!fHistoryRestart) {
			fHistoryRestart = true;
			fHistoryRunner->Stop();
		}
		return;
	}

	_ClearHistory();
	fHistoryPath = fFilePath;
	if (fFilePath.IsEmpty()) {
		fHistoryStatus->SetText(
			B_TRANSLATE("Open a file to see its history."));
		return;
	}
	if (fHistoryRunner == NULL)
		return;

	std::string directory;
	std::string leaf;
	SplitPath(fFilePath, directory, leaf);
	std::string error;
	if (fHistoryRunner->Start(HiLo::GitLogCommand(directory, leaf),
			kMsgHistoryFinished, error, false, kMsgHistoryLine) != B_OK) {
		BString text(B_TRANSLATE("Could not run git: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		fHistoryStatus->SetText(text.String());
		return;
	}
	fHistoryStatus->SetText(B_TRANSLATE("Reading the history" B_UTF8_ELLIPSIS));
}


void
InspectorView::_ClearHistory()
{
	for (int32 i = fHistoryView->CountItems() - 1; i >= 0; i--)
		delete fHistoryView->RemoveItem(i);
	fCommits.clear();
	fHistoryStatus->SetText("");
}


// "abc1234  2026-11-06  Subject"
void
InspectorView::_HistoryLine(const char* line)
{
	HiLo::GitCommit commit;
	if (fHistoryRestart || !HiLo::ParseGitLogLine(line, commit))
		return;

	BString label;
	label << commit.shortHash.c_str() << "  " << commit.date.c_str() << "  "
		<< commit.subject.c_str();
	BStringItem* item = new (std::nothrow) BStringItem(label.String());
	if (item == NULL || !fHistoryView->AddItem(item)) {
		delete item;
		return;
	}
	fCommits.push_back(commit);
}


void
InspectorView::_HistoryFinished(int32 exitCode)
{
	if (fHistoryRestart) {
		fHistoryRestart = false;
		fHistoryPath = "";
		_LoadHistory();
		return;
	}

	if (exitCode == kCommandNotFound)
		fHistoryStatus->SetText(B_TRANSLATE("git is not installed."));
	else if (exitCode != 0)
		fHistoryStatus->SetText(B_TRANSLATE("Not in a git repository."));
	else if (fCommits.empty())
		fHistoryStatus->SetText(B_TRANSLATE("No commit changed this file."));
	else {
		fHistoryStatus->SetText(PluralText(B_TRANSLATE(
			"{0, plural, one{# commit} other{# commits}}"),
			(int32)fCommits.size()));
	}
}


// The commit's window, or a new one when it has none.
void
InspectorView::_ShowCommit(int32 index)
{
	if (index < 0 || index >= (int32)fCommits.size() || Window() == NULL)
		return;
	const HiLo::GitCommit& commit = fCommits[index];

	auto open = fCommitWindows.find(commit.hash);
	if (open != fCommitWindows.end() && open->second.LockTarget()) {
		BLooper* looper = NULL;
		open->second.Target(&looper);
		BWindow* window = dynamic_cast<BWindow*>(looper);
		if (window != NULL)
			window->Activate();
		looper->Unlock();
		return;
	}

	std::string directory;
	std::string leaf;
	SplitPath(fHistoryPath, directory, leaf);
	BString title(B_TRANSLATE("Commit %hash% \xE2\x80\x93 %file%"));
	title.ReplaceFirst("%hash%", commit.shortHash.c_str());
	title.ReplaceFirst("%file%", leaf.c_str());
	CommitWindow* window = new (std::nothrow) CommitWindow(
		Window()->Frame(), title.String(),
		HiLo::GitShowCommitCommand(directory, commit.hash));
	if (window == NULL)
		return;
	fCommitWindows[commit.hash] = BMessenger(window);
	window->Show();
}


// ctags over the Haiku headers into a temporary file, once; the Quick
// Reference is shown again when it is done.
void
InspectorView::_IndexHeaders()
{
	if (fHeaderState != kHeadersNotIndexed || fHeaderRunner == NULL)
		return;

	BPath headers;
	BPath temporary;
	if (find_directory(B_SYSTEM_DEVELOP_DIRECTORY, &headers) != B_OK
		|| headers.Append("headers/os") != B_OK
		|| !BEntry(headers.Path()).IsDirectory()
		|| find_directory(B_SYSTEM_TEMP_DIRECTORY, &temporary) != B_OK) {
		fHeaderState = kHeadersFailed;
		return;
	}

	char name[64];
	snprintf(name, sizeof(name), "HiLo-headers-%d-%p.tags", (int)getpid(),
		(void*)this);
	if (temporary.Append(name) != B_OK) {
		fHeaderState = kHeadersFailed;
		return;
	}

	fHeaderDirectory = headers.Path();
	fHeaderTagsPath = temporary.Path();
	std::string error;
	if (fHeaderRunner->Start(HiLo::HeaderCtagsCommand(fHeaderDirectory,
			fHeaderTagsPath), kMsgHeadersIndexed, error, false,
			kMsgHeadersOutput) != B_OK) {
		fHeaderState = kHeadersFailed;
		return;
	}
	fHeaderState = kHeadersIndexing;
}


void
InspectorView::_HeadersIndexed(int32 exitCode)
{
	std::string tags;
	if (exitCode == 0 && ReadWholeFile(fHeaderTagsPath, tags)) {
		fHeaderSymbols = HiLo::ParseCtagsOutput(tags);
		for (HiLo::IndexedSymbol& symbol : fHeaderSymbols) {
			if (symbol.path.compare(0, 2, "./") == 0)
				symbol.path.erase(0, 2);
		}
		fHeaderState = kHeadersIndexed;
	} else
		fHeaderState = kHeadersFailed;
	unlink(fHeaderTagsPath.c_str());
	fHeaderTagsPath.clear();

	fReferenceShown = false;
	if (IsQuickReferenceShown())
		_ShowQuickReference();
}


void
InspectorView::_ShowQuickReference()
{
	fReferenceShown = true;
	BString markdown;
	if (fReference.name.empty()) {
		markdown << "*" << B_TRANSLATE("Put the caret on a name in the "
			"editor to see what is known about it.") << "*\n";
		fReferenceView->SetMarkdown(markdown.String(), markdown.Length());
		return;
	}

	HiLo::QuickReferenceRequest request;
	request.reference = fReference;
	request.projectSymbols = &fProjectSymbols;
	request.projectDirectory = fProjectDirectory;
	if (fHeaderState == kHeadersIndexed) {
		request.systemSymbols = &fHeaderSymbols;
		request.systemDirectory = fHeaderDirectory;
	}
	request.documents = fDocuments;
	request.readFile = ReadWholeFile;
	const HiLo::QuickReferenceResult result
		= HiLo::FindQuickReference(request);

	const std::string title = fReference.qualifier.empty()
		? fReference.name : fReference.qualifier + "::" + fReference.name;
	markdown << "# " << HiLo::EscapeMarkdown(title).c_str() << "\n\n";
	if (!fServerReference.empty())
		markdown << fServerReference.c_str() << "\n\n";

	for (const HiLo::ReferenceEntry& entry : result.entries) {
		const HiLo::IndexedSymbol& symbol = entry.symbol;
		const std::string heading = symbol.scope.empty()
			? symbol.name : symbol.scope + "::" + symbol.name;
		markdown << "## " << HiLo::EscapeMarkdown(heading).c_str() << "\n\n"
			<< "*" << HiLo::EscapeMarkdown(symbol.kind).c_str() << "*";
		// Not part of the class's interface: flagged with C++'s own word.
		if (symbol.access == "private" || symbol.access == "protected") {
			markdown << " \xC2\xB7 **" << symbol.access.c_str() << "**";
		}
		markdown << "\n\n```cpp\n" << entry.declaration.text.c_str()
			<< "\n```\n\n";
		if (!entry.declaration.comment.empty())
			AppendComment(markdown, entry.declaration.comment);

		if (!entry.parameters.empty()) {
			markdown << "**" << B_TRANSLATE("Parameters") << "**\n\n";
			for (const HiLo::ReferenceParameter& parameter
					: entry.parameters) {
				markdown << "- `" << parameter.text.c_str() << "`\n";
				if (parameter.options.empty())
					continue;
				BString values;
				for (const std::string& option : parameter.options) {
					if (!values.IsEmpty())
						values << ", ";
					values << "`" << option.c_str() << "`";
				}
				markdown << "    - " << B_TRANSLATE_COMMENT("Values:",
					"Quick Reference: before the values an enum parameter "
					"takes") << " " << values << "\n";
			}
			markdown << "\n";
		}

		BString location;
		location << symbol.path.c_str() << ":" << symbol.line;
		BString in(B_TRANSLATE_COMMENT("In %location%",
			"Quick Reference: the file and line of a declaration"));
		in.ReplaceFirst("%location%", location);
		markdown << "*" << HiLo::EscapeMarkdown(in.String()).c_str()
			<< "*\n\n";
		if (!entry.haikuBookUrl.empty()) {
			markdown << "[" << B_TRANSLATE("Haiku Book") << "]("
				<< entry.haikuBookUrl.c_str() << ")";
			if (!entry.beBookUrl.empty()) {
				markdown << " \xC2\xB7 [" << B_TRANSLATE("Be Book") << "]("
					<< entry.beBookUrl.c_str() << ")";
			}
			markdown << "\n\n";
		}
	}

	if (result.moreEntries > 0) {
		markdown << "*" << PluralText(B_TRANSLATE("{0, plural, "
			"one{# more declaration is not shown.} "
			"other{# more declarations are not shown.}}"),
			(int32)result.moreEntries) << "*\n\n";
	}

	if (result.entries.empty() && fServerReference.empty()) {
		BString none(B_TRANSLATE("No declaration of %name% was found."));
		none.ReplaceFirst("%name%", fReference.name.c_str());
		markdown << "*" << HiLo::EscapeMarkdown(none.String()).c_str()
			<< "*\n\n";
		if (fHeaderState == kHeadersIndexing) {
			markdown << "*" << B_TRANSLATE("The Haiku headers are still "
				"being indexed.") << "*\n\n";
		} else if (fHeaderState == kHeadersFailed) {
			markdown << "*" << B_TRANSLATE("The Haiku headers could not be "
				"indexed; that needs ctags.") << "*\n\n";
		}
	}

	if (!result.documentMatches.empty()) {
		markdown << "## " << B_TRANSLATE("In the project's documents")
			<< "\n\n";
		for (const HiLo::DocumentMatch& match : result.documentMatches) {
			markdown << "- `" << match.path.c_str() << ":" << match.line
				<< "` " << HiLo::EscapeMarkdown(match.text).c_str() << "\n";
		}
		if (result.moreDocumentMatches > 0) {
			markdown << "\n*" << PluralText(B_TRANSLATE("{0, plural, "
				"one{# more line is not shown.} "
				"other{# more lines are not shown.}}"),
				(int32)result.moreDocumentMatches) << "*\n";
		}
	}

	fReferenceView->SetMarkdown(markdown.String(), markdown.Length());
}
