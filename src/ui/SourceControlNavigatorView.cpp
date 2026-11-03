/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SourceControlNavigatorView.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <new>
#include <set>

#include "BuildRunner.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SourceControlNavigatorView"


using HaikuCode::ChangeKind;
using HaikuCode::ChangedFile;


enum {
	kMsgGitOutput				= 'gOut',
		// string "line"
	kMsgGitFinished				= 'gFin',
		// int32 "exit_code"
	kMsgGitRefresh				= 'gRef',
	kMsgGitCommit				= 'gCom',
	kMsgGitFileSelected			= 'gSel',
	kMsgGitFileInvoked			= 'gInv',
		// int32 "index" (one per selected item)
	kMsgGitMessageModified		= 'gMsg',
	kMsgGitOpenSelected			= 'gOpn',
	kMsgGitShowChanges			= 'gShC'
		// Both from the context menu, for the selected items.
};


// The list of changes with a context menu on the secondary mouse button,
// whose items go to the navigator.
class ChangeListView : public BListView {
public:
								ChangeListView(BHandler* target);

	virtual	void				MouseDown(BPoint where);

private:
			void				_ShowContextMenu(BPoint where);

			BHandler*			fTarget;
};


// A changed file, labelled like "M  src/main.cpp" or, for a rename,
// "R  src/new.cpp <- src/old.cpp".
class ChangeItem : public BStringItem {
public:
								ChangeItem(const ChangedFile& file);

			const ChangedFile&	File() const;

private:
			ChangedFile			fFile;
};


static BString
ChangeLabel(const ChangedFile& file)
{
	BString label;
	label << HaikuCode::ChangeBadge(file.kind) << "  " << file.path.c_str();
	if (!file.originalPath.empty())
		label << " \xE2\x86\x90 " << file.originalPath.c_str();
	return label;
}


ChangeItem::ChangeItem(const ChangedFile& file)
	:
	BStringItem(ChangeLabel(file).String()),
	fFile(file)
{
}


const ChangedFile&
ChangeItem::File() const
{
	return fFile;
}


ChangeListView::ChangeListView(BHandler* target)
	:
	BListView("changes", B_MULTIPLE_SELECTION_LIST),
	fTarget(target)
{
}


// A click on an item that is not selected selects only it; one on a
// selected item keeps the selection, so that the menu acts on all of it.
void
ChangeListView::MouseDown(BPoint where)
{
	int32 buttons = 0;
	BMessage* message = Window() != NULL ? Window()->CurrentMessage() : NULL;
	if (message != NULL)
		message->FindInt32("buttons", &buttons);

	if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
		BListView::MouseDown(where);
		return;
	}

	const int32 index = IndexOf(where);
	if (index >= 0 && !IsItemSelected(index))
		Select(index);
	_ShowContextMenu(where);
}


void
ChangeListView::_ShowContextMenu(BPoint where)
{
	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("context", false,
		false);
	if (menu == NULL)
		return;

	BMenuItem* openItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Open",
			"Context menu of the Source Control navigator"),
		new (std::nothrow) BMessage(kMsgGitOpenSelected));
	BMenuItem* changesItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Show Changes"),
		new (std::nothrow) BMessage(kMsgGitShowChanges));
	const bool hasSelection = CurrentSelection() >= 0;
	if (openItem != NULL)
		openItem->SetEnabled(hasSelection);
	if (changesItem != NULL)
		changesItem->SetEnabled(hasSelection);
	menu->AddItem(openItem);
	menu->AddItem(changesItem);

	menu->SetTargetForItems(fTarget);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


SourceControlNavigatorView::SourceControlNavigatorView()
	:
	BGroupView("sourceControlNavigator", B_VERTICAL, 0),
	fRunner(NULL),
	fStep(kStepNone),
	fGeneration(0),
	fRunGeneration(0),
	fRefreshPending(false),
	fGitMissingLogged(false)
{
	fBranchView = new (std::nothrow) BStringView("branch",
		B_TRANSLATE("No project"));
	// Neither the text width nor its maximum may size the navigator pane.
	fBranchView->SetTruncation(B_TRUNCATE_END);
	fBranchView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fBranchView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fListView = new (std::nothrow) ChangeListView(this);
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgGitFileSelected));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgGitFileInvoked));

	BScrollView* scrollView = new (std::nothrow) BScrollView("changesScroll",
		fListView, 0, false, true, B_NO_BORDER);

	fMessageControl = new (std::nothrow) BTextControl("commitMessage",
		B_TRANSLATE("Message:"), "", NULL);
	fMessageControl->SetModificationMessage(
		new (std::nothrow) BMessage(kMsgGitMessageModified));
	fMessageControl->SetExplicitMinSize(BSize(100, B_SIZE_UNSET));
	fMessageControl->SetExplicitMaxSize(
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fRefreshButton = new (std::nothrow) BButton("refresh",
		B_TRANSLATE_COMMENT("Refresh",
			"Button: read the repository status again"),
		new (std::nothrow) BMessage(kMsgGitRefresh));
	fCommitButton = new (std::nothrow) BButton("commit",
		B_TRANSLATE_COMMENT("Commit", "Button: commit the checked files"),
		new (std::nothrow) BMessage(kMsgGitCommit));
	fCommitButton->SetEnabled(false);

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fBranchView)
		.End()
		.Add(scrollView)
		.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fMessageControl)
			.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
				.Add(fRefreshButton)
				.AddGlue()
				.Add(fCommitButton)
			.End()
		.End();
}


SourceControlNavigatorView::~SourceControlNavigatorView()
{
	delete fRunner;
	_RemoveItems();
}


void
SourceControlNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(this);
	fMessageControl->SetTarget(this);
	fRefreshButton->SetTarget(this);
	fCommitButton->SetTarget(this);

	if (fRunner == NULL) {
		fRunner = new (std::nothrow) BuildRunner(BMessenger(this));
		// A SetProject() or Refresh() before attachment.
		if (fRefreshPending)
			_SequenceEnded();
	}
}


void
SourceControlNavigatorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgGitOutput:
		{
			const char* line;
			if (fStep != kStepNone
				&& message->FindString("line", &line) == B_OK) {
				fOutput.push_back(line);
			}
			break;
		}

		case kMsgGitFinished:
			_StepFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgGitRefresh:
			Refresh();
			break;

		case kMsgGitCommit:
			_StartCommit();
			break;

		case kMsgGitFileSelected:
		case kMsgGitMessageModified:
			_UpdateCommitButton();
			break;

		case kMsgGitFileInvoked:
		{
			std::vector<int32> indexes;
			int32 index;
			for (int32 i = 0;
					message->FindInt32("index", i, &index) == B_OK; i++) {
				indexes.push_back(index);
			}
			_OpenItems(indexes, false);
			break;
		}

		case kMsgGitOpenSelected:
			_OpenItems(_SelectedIndexes(), false);
			break;

		case kMsgGitShowChanges:
			_OpenItems(_SelectedIndexes(), true);
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
SourceControlNavigatorView::SetProject(const HaikuCode::Project& project)
{
	fGeneration++;
	fDirectory = project.directory;
	fRoot.clear();
	fGitMissingLogged = false;
	_ShowState("");
	Refresh();
}


void
SourceControlNavigatorView::Clear()
{
	// A run still in flight finishes, but its results are ignored.
	fGeneration++;
	fDirectory.clear();
	fRoot.clear();
	fRefreshPending = false;
	_ShowState(B_TRANSLATE("No project"));
}


void
SourceControlNavigatorView::Refresh()
{
	if (fDirectory.empty())
		return;

	if (fRunner == NULL || fStep != kStepNone) {
		fRefreshPending = true;
		return;
	}
	_StartRefresh();
}


void
SourceControlNavigatorView::_StartRefresh()
{
	fRefreshPending = false;
	fRunGeneration = fGeneration;
	_StartStep(kStepRoot);
}


// Stages the selected files that have work tree changes, then commits
// exactly the selected paths. Paths without work tree changes (a staged
// deletion, the old name of a rename) are only committed: "git add" fails
// on a path that exists neither in the work tree nor in the index.
void
SourceControlNavigatorView::_StartCommit()
{
	if (fStep != kStepNone || fRoot.empty()
		|| fMessageControl->TextLength() == 0) {
		return;
	}

	fAddPaths.clear();
	fCommitPaths.clear();
	for (int32 i = 0; fListView->CurrentSelection(i) >= 0; i++) {
		ChangeItem* item = dynamic_cast<ChangeItem*>(
			fListView->ItemAt(fListView->CurrentSelection(i)));
		if (item == NULL)
			continue;

		const ChangedFile& file = item->File();
		if (file.workTreeStatus != '.')
			fAddPaths.push_back(file.path);
		fCommitPaths.push_back(file.path);
		if (!file.originalPath.empty())
			fCommitPaths.push_back(file.originalPath);
	}
	if (fCommitPaths.empty())
		return;

	fCommitMessage = fMessageControl->Text();
	fRefreshPending = false;
	fRunGeneration = fGeneration;
	_StartStep(fAddPaths.empty() ? kStepCommit : kStepAdd);
}


void
SourceControlNavigatorView::_StartStep(Step step)
{
	HaikuCode::Command command;
	switch (step) {
		case kStepRoot:
			command = HaikuCode::GitRootCommand(fDirectory);
			break;
		case kStepStatus:
			// At the root, so that the paths are relative to it even when
			// the project lives in a subdirectory of the repository.
			command = HaikuCode::GitStatusCommand(fRoot);
			break;
		case kStepAdd:
			command = HaikuCode::GitAddCommand(fRoot, fAddPaths);
			break;
		case kStepCommit:
			command = HaikuCode::GitCommitCommand(fRoot, fCommitMessage,
				fCommitPaths);
			break;
		case kStepNone:
			return;
	}

	fOutput.clear();
	std::string error;
	if (fRunner == NULL || fRunner->Start(command, kMsgGitFinished, error,
			false, kMsgGitOutput) != B_OK) {
		fStep = kStepNone;
		_ShowState(B_TRANSLATE("git failed"));
		if (!error.empty())
			_Log(error.c_str());
		_SequenceEnded();
		return;
	}

	fStep = step;
	_UpdateCommitButton();
}


void
SourceControlNavigatorView::_StepFinished(int32 exitCode)
{
	Step step = fStep;
	fStep = kStepNone;
	if (fRunGeneration != fGeneration) {
		// Cleared or switched to another project while git ran.
		fOutput.clear();
		_SequenceEnded();
		return;
	}

	switch (step) {
		case kStepRoot:
			_RootFinished(exitCode);
			break;
		case kStepStatus:
			_StatusFinished(exitCode);
			break;
		case kStepAdd:
		case kStepCommit:
			_CommitStepFinished(step, exitCode);
			break;
		case kStepNone:
			break;
	}
}


void
SourceControlNavigatorView::_RootFinished(int32 exitCode)
{
	if (exitCode == 0 && !fOutput.empty()) {
		BString root(fOutput[0].c_str());
		root.Trim();
		if (!root.IsEmpty()) {
			fRoot = root.String();
			_StartStep(kStepStatus);
			return;
		}
	}

	fRoot.clear();
	if (exitCode == 128)
		_ShowState(B_TRANSLATE("Not a git repository"));
	else if (exitCode == 127) {
		_ShowState(B_TRANSLATE("git is not installed"));
		if (!fGitMissingLogged) {
			fGitMissingLogged = true;
			_Log(B_TRANSLATE("git is not installed; install it with "
				"\"pkgman install git\"."));
		}
	} else {
		_ShowState(B_TRANSLATE("git failed"));
		_LogOutput();
		_LogExitCode(exitCode);
	}
	_SequenceEnded();
}


void
SourceControlNavigatorView::_StatusFinished(int32 exitCode)
{
	HaikuCode::RepositoryStatus status;
	if (exitCode != 0) {
		_ShowState(B_TRANSLATE("git failed"));
		_LogOutput();
		_LogExitCode(exitCode);
	} else {
		std::string output;
		for (const std::string& line : fOutput)
			output += line + "\n";
		if (HaikuCode::ParseGitStatus(output, status))
			_ShowStatus(status);
		else {
			_ShowState(B_TRANSLATE("git failed"));
			_LogOutput();
			_Log(B_TRANSLATE("Could not read the output of git status."));
		}
	}
	// Open documents compare themselves with HEAD again, which a commit
	// or a checkout may have moved.
	if (Window() != NULL)
		Window()->PostMessage(kMsgSourceControlRefreshed);
	_SequenceEnded();
}


// git's own messages, such as a missing user.name, go to the console.
// Either way the list is refreshed afterwards.
void
SourceControlNavigatorView::_CommitStepFinished(Step step, int32 exitCode)
{
	_LogOutput();
	if (exitCode != 0)
		_LogExitCode(exitCode);
	else if (step == kStepAdd) {
		_StartStep(kStepCommit);
		return;
	} else {
		fMessageControl->SetText("");
		_UpdateCommitButton();
	}
	_StartRefresh();
}


// Runs the refresh that was asked for while git ran.
void
SourceControlNavigatorView::_SequenceEnded()
{
	_UpdateCommitButton();
	if (fRefreshPending && fStep == kStepNone && !fDirectory.empty())
		_StartRefresh();
}


void
SourceControlNavigatorView::_ShowState(const char* label)
{
	fBranchView->SetText(label);
	_RemoveItems();
	_UpdateCommitButton();
}


// Rebuilds the list, keeping the selection of paths that are still listed.
void
SourceControlNavigatorView::_ShowStatus(
	const HaikuCode::RepositoryStatus& status)
{
	if (status.branch == "(detached)")
		fBranchView->SetText(B_TRANSLATE("Detached HEAD"));
	else {
		BString label;
		if (status.upstream.empty())
			label = B_TRANSLATE("Branch: %branch%");
		else if (status.upstreamGone)
			label = B_TRANSLATE("Branch: %branch%, %upstream% is gone");
		else if (status.ahead > 0 && status.behind > 0) {
			label = B_TRANSLATE("Branch: %branch%, %ahead% ahead and "
				"%behind% behind %upstream%");
		} else if (status.ahead > 0) {
			label = B_TRANSLATE("Branch: %branch%, %ahead% ahead of "
				"%upstream%");
		} else if (status.behind > 0)
			label = B_TRANSLATE("Branch: %branch%, %behind% behind %upstream%");
		else
			label = B_TRANSLATE("Branch: %branch%, up to date with %upstream%");

		BString ahead;
		ahead << status.ahead;
		BString behind;
		behind << status.behind;
		label.ReplaceFirst("%branch%", status.branch.c_str());
		label.ReplaceFirst("%ahead%", ahead.String());
		label.ReplaceFirst("%behind%", behind.String());
		label.ReplaceFirst("%upstream%", status.upstream.c_str());
		fBranchView->SetText(label.String());
	}

	std::set<std::string> selected;
	for (int32 i = 0; fListView->CurrentSelection(i) >= 0; i++) {
		ChangeItem* item = dynamic_cast<ChangeItem*>(
			fListView->ItemAt(fListView->CurrentSelection(i)));
		if (item != NULL)
			selected.insert(item->File().path);
	}

	_RemoveItems();
	for (const ChangedFile& file : status.files) {
		ChangeItem* item = new (std::nothrow) ChangeItem(file);
		if (item == NULL)
			continue;
		if (!fListView->AddItem(item)) {
			delete item;
			continue;
		}
		if (selected.count(file.path) != 0)
			fListView->Select(fListView->CountItems() - 1, true);
	}
	_UpdateCommitButton();
}


void
SourceControlNavigatorView::_RemoveItems()
{
	for (int32 i = fListView->CountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);
}


// Opens the files at the indexes; deleted and ignored entries and
// untracked directories have nothing to open.
void
SourceControlNavigatorView::_OpenItems(const std::vector<int32>& indexes,
	bool changes)
{
	if (Window() == NULL || fRoot.empty())
		return;

	for (int32 index : indexes) {
		ChangeItem* item = dynamic_cast<ChangeItem*>(
			fListView->ItemAt(index));
		if (item == NULL)
			continue;

		const ChangedFile& file = item->File();
		if (file.kind == ChangeKind::Deleted
			|| file.kind == ChangeKind::Ignored
			|| (!file.path.empty() && file.path.back() == '/')) {
			continue;
		}

		std::string path = fRoot + "/" + file.path;
		BMessage open(kMsgOpenFileAtLine);
		open.AddString("path", path.c_str());
		open.AddInt32("line", 1);
		open.AddInt32("column", 0);
		open.AddInt32("length", 0);
		if (changes)
			open.AddBool("changes", true);
		Window()->PostMessage(&open);
	}
}


std::vector<int32>
SourceControlNavigatorView::_SelectedIndexes() const
{
	std::vector<int32> indexes;
	for (int32 i = 0; fListView->CurrentSelection(i) >= 0; i++)
		indexes.push_back(fListView->CurrentSelection(i));
	return indexes;
}


// Commit needs a message and a selection, and waits while git runs.
void
SourceControlNavigatorView::_UpdateCommitButton()
{
	fCommitButton->SetEnabled(fStep == kStepNone
		&& fMessageControl->TextLength() > 0
		&& fListView->CurrentSelection() >= 0);
}


void
SourceControlNavigatorView::_LogOutput()
{
	for (const std::string& line : fOutput)
		_Log(line.c_str());
}


void
SourceControlNavigatorView::_LogExitCode(int32 exitCode)
{
	BString code;
	code << exitCode;
	BString line(B_TRANSLATE("git exited with code %code%"));
	line.ReplaceFirst("%code%", code.String());
	_Log(line.String());
}


void
SourceControlNavigatorView::_Log(const char* line)
{
	if (Window() == NULL)
		return;

	BMessage message(kMsgLogLine);
	message.AddString("line", line);
	Window()->PostMessage(&message);
}
