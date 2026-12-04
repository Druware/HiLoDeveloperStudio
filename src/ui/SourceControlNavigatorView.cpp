/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SourceControlNavigatorView.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <FindDirectory.h>
#include <Invoker.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <Url.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <fcntl.h>
#include <fstream>
#include <new>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

#include "ApiKeyStore.h"
#include "BuildRunner.h"
#include "Messages.h"
#include "NamePromptWindow.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SourceControlNavigatorView"


using HiLo::ChangeKind;
using HiLo::ChangedFile;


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
	kMsgGitShowChanges			= 'gShC',
	kMsgGitCompareHead			= 'gCmH',
	kMsgGitStageSelected		= 'gStg',
	kMsgGitIgnoreSelected		= 'gIgn',
	kMsgGitDeleteSelected		= 'gDel',
		// From the context menu, for the selected items.
	kMsgGitDeleteConfirmed		= 'gDlC',
		// int32 "which" (1: Delete), strings "tracked" and "untracked"
	kMsgGitPull					= 'gPul',
	kMsgGitPush					= 'gPus',
	kMsgGitPullRequest			= 'gPRq',
	kMsgGitSwitch				= 'gSwb',
	kMsgGitStash				= 'gSta',
	kMsgGitStashPop				= 'gPop',
		// From the Repository pop-up.
	kMsgGitPasswordEntered		= 'gPwd'
		// string "name" (the password, possibly empty), from the dialog
};


// What the file actions of the context menu apply to.
static bool
CanStage(const ChangedFile& file)
{
	return file.kind != ChangeKind::Ignored && file.workTreeStatus != '.';
}


static bool
CanIgnore(const ChangedFile& file)
{
	return file.kind == ChangeKind::Untracked;
}


// Untracked and ignored files are deleted by git clean, the others by
// git rm.
static bool
IsTracked(const ChangedFile& file)
{
	return file.kind != ChangeKind::Untracked
		&& file.kind != ChangeKind::Ignored;
}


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
	label << HiLo::ChangeBadge(file.kind) << "  " << file.path.c_str();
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
	BMenuItem* compareItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Compare with HEAD"),
		new (std::nothrow) BMessage(kMsgGitCompareHead));
	BMenuItem* stageItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Stage",
			"Context menu of the Source Control navigator: git add"),
		new (std::nothrow) BMessage(kMsgGitStageSelected));
	BMenuItem* ignoreItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Add to .gitignore"),
		new (std::nothrow) BMessage(kMsgGitIgnoreSelected));
	BMenuItem* deleteItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE("Delete" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgGitDeleteSelected));

	const bool hasSelection = CurrentSelection() >= 0;
	bool canStage = false;
	bool canIgnore = false;
	for (int32 i = 0; CurrentSelection(i) >= 0; i++) {
		ChangeItem* item = dynamic_cast<ChangeItem*>(
			ItemAt(CurrentSelection(i)));
		if (item == NULL)
			continue;
		canStage = canStage || CanStage(item->File());
		canIgnore = canIgnore || CanIgnore(item->File());
	}
	if (openItem != NULL)
		openItem->SetEnabled(hasSelection);
	if (changesItem != NULL)
		changesItem->SetEnabled(hasSelection);
	if (compareItem != NULL) {
		// HEAD has the file under the same path.
		ChangeItem* item = dynamic_cast<ChangeItem*>(
			ItemAt(CurrentSelection()));
		compareItem->SetEnabled(CurrentSelection(1) < 0 && item != NULL
			&& item->File().kind == ChangeKind::Modified);
	}
	if (stageItem != NULL)
		stageItem->SetEnabled(canStage);
	if (ignoreItem != NULL)
		ignoreItem->SetEnabled(canIgnore);
	if (deleteItem != NULL)
		deleteItem->SetEnabled(hasSelection);
	menu->AddItem(openItem);
	menu->AddItem(changesItem);
	menu->AddItem(compareItem);
	menu->AddSeparatorItem();
	menu->AddItem(stageItem);
	menu->AddItem(ignoreItem);
	menu->AddSeparatorItem();
	menu->AddItem(deleteItem);

	menu->SetTargetForItems(fTarget);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


SourceControlNavigatorView::SourceControlNavigatorView()
	:
	BGroupView("sourceControlNavigator", B_VERTICAL, 0),
	fRunner(NULL),
	fSshRemote(false),
	fPasswordAsked(false),
	fPasswordStored(false),
	fPendingWhat(0),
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
		fListView, 0, false, true, B_FANCY_BORDER);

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

	// Not labelled from the marked item, so that it always reads
	// "Repository".
	BPopUpMenu* repositoryMenu = new (std::nothrow) BPopUpMenu(
		B_TRANSLATE_COMMENT("Repository",
			"Pop-up of the Source Control navigator: pull, push, stash"),
		false, false);
	repositoryMenu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Pull", "git pull"),
		new (std::nothrow) BMessage(kMsgGitPull)));
	repositoryMenu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Push", "git push"),
		new (std::nothrow) BMessage(kMsgGitPush)));
	fPullRequestItem = new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Create Pull Request",
			"Opens GitHub's page for a pull request of the branch"),
		new (std::nothrow) BMessage(kMsgGitPullRequest));
	fPullRequestItem->SetEnabled(false);
	repositoryMenu->AddItem(fPullRequestItem);
	fBranchMenu = new (std::nothrow) BMenu(B_TRANSLATE_COMMENT(
		"Switch Branch", "git switch: a submenu of the local branches"));
	repositoryMenu->AddItem(fBranchMenu);
	fBranchMenu->Superitem()->SetEnabled(false);
	repositoryMenu->AddSeparatorItem();
	repositoryMenu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Stash Changes",
			"git stash push --include-untracked"),
		new (std::nothrow) BMessage(kMsgGitStash)));
	repositoryMenu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE_COMMENT("Pop Latest Stash", "git stash pop"),
		new (std::nothrow) BMessage(kMsgGitStashPop)));
	fRepositoryField = new (std::nothrow) BMenuField("repository", NULL,
		repositoryMenu);
	fRepositoryField->SetEnabled(false);

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fBranchView, 1.0f)
			.Add(fRepositoryField, 0.0f)
		.End()
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS, 0, B_USE_HALF_ITEM_INSETS, 0)
			.Add(scrollView)
		.End()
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
	if (!fAskPassPath.empty())
		unlink(fAskPassPath.c_str());
}


void
SourceControlNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(this);
	fMessageControl->SetTarget(this);
	fRefreshButton->SetTarget(this);
	fCommitButton->SetTarget(this);
	fRepositoryField->Menu()->SetTargetForItems(this);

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
			if (!_AskForPassword(message->what))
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

		case kMsgGitCompareHead:
		{
			ChangeItem* item = dynamic_cast<ChangeItem*>(
				fListView->ItemAt(fListView->CurrentSelection()));
			if (item != NULL && Window() != NULL && !fRoot.empty()) {
				BMessage compare(kMsgCompareWithHead);
				compare.AddString("root", fRoot.c_str());
				compare.AddString("path", item->File().path.c_str());
				Window()->PostMessage(&compare);
			}
			break;
		}

		case kMsgGitStageSelected:
			_StageSelected();
			break;

		case kMsgGitIgnoreSelected:
			_IgnoreSelected();
			break;

		case kMsgGitDeleteSelected:
			_AskDeleteSelected();
			break;

		case kMsgGitDeleteConfirmed:
			if (message->GetInt32("which", 0) == 1)
				_DeleteFiles(message);
			break;

		case kMsgGitPull:
			if (!_AskForPassword(message->what))
				_StartAction({ HiLo::GitPullCommand(fRoot) });
			break;

		case kMsgGitPush:
			if (!_AskForPassword(message->what))
				_StartAction({ HiLo::GitPushCommand(fRoot) });
			break;

		case kMsgGitSwitch:
		{
			const char* branch = message->GetString("branch", "");
			if (branch[0] != '\0' && branch[0] != '-')
				_StartAction({ HiLo::GitSwitchCommand(fRoot, branch) });
			break;
		}

		// The branch has to be on GitHub already, or its page says so.
		case kMsgGitPullRequest:
		{
			const std::string url = HiLo::GitHubPullRequestUrl(
				fAnyRemoteUrl, fBranch);
			if (!url.empty())
				BUrl(url.c_str(), false).OpenWithPreferredApplication();
			break;
		}

		case kMsgGitPasswordEntered:
			_PasswordEntered(message);
			break;

		case kMsgGitStash:
			_StartAction({ HiLo::GitStashCommand(fRoot) });
			break;

		case kMsgGitStashPop:
			_StartAction({ HiLo::GitStashPopCommand(fRoot) });
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
SourceControlNavigatorView::SetProject(const HiLo::Project& project)
{
	fGeneration++;
	fDirectory = project.directory;
	fRoot.clear();
	fSshRemote = false;
	_ForgetPassword();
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
	fSshRemote = false;
	_ForgetPassword();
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
	HiLo::Command command;
	switch (step) {
		case kStepRoot:
			command = HiLo::GitRootCommand(fDirectory);
			break;
		case kStepRemote:
			command = HiLo::GitRemoteUrlCommand(fRoot);
			break;
		case kStepStatus:
			// At the root, so that the paths are relative to it even when
			// the project lives in a subdirectory of the repository.
			command = HiLo::GitStatusCommand(fRoot);
			break;
		case kStepBranches:
			command = HiLo::GitBranchesCommand(fRoot);
			break;
		case kStepAdd:
			command = HiLo::GitAddCommand(fRoot, fAddPaths);
			break;
		case kStepCommit:
			command = HiLo::GitCommitCommand(fRoot, fCommitMessage,
				fCommitPaths);
			// A signing key may have a passphrase.
			_ApplyPassword(command);
			break;
		case kStepAction:
		{
			if (fActionCommands.empty())
				return;
			command = fActionCommands.front();
			_ApplyPassword(command);
			// Pull and push can take a while; the Console says what runs.
			std::string line;
			for (const std::string& argument : command.arguments)
				line += (line.empty() ? "" : " ") + argument;
			_Log(line.c_str());
			break;
		}
		case kStepNone:
			return;
	}

	fOutput.clear();
	std::string error;
	if (fRunner == NULL || fRunner->Start(command, kMsgGitFinished, error,
			false, kMsgGitOutput) != B_OK) {
		fStep = kStepNone;
		fActionCommands.clear();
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
		fActionCommands.clear();
		_SequenceEnded();
		return;
	}

	switch (step) {
		case kStepRoot:
			_RootFinished(exitCode);
			break;
		case kStepRemote:
			_RemoteFinished(exitCode);
			break;
		case kStepStatus:
			_StatusFinished(exitCode);
			break;
		case kStepBranches:
			_BranchesFinished(exitCode);
			break;
		case kStepAdd:
		case kStepCommit:
			_CommitStepFinished(step, exitCode);
			break;
		case kStepAction:
			_ActionStepFinished(exitCode);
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
			_StartStep(kStepRemote);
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


// Whether the remote is reached over SSH decides if Pull, Push and Commit
// ask for a password. A failure only means that none is asked for.
void
SourceControlNavigatorView::_RemoteFinished(int32 exitCode)
{
	BString url;
	if (exitCode == 0 && !fOutput.empty()
		&& HiLo::IsSshRemoteUrl(fOutput[0])) {
		url = fOutput[0].c_str();
		url.Trim();
	}
	fSshRemote = !url.IsEmpty();
	fAnyRemoteUrl = exitCode == 0 && !fOutput.empty() ? fOutput[0] : "";
	// Another remote has another password.
	if (url != fRemoteUrl.c_str())
		_ForgetPassword();
	fRemoteUrl = url.String();
	_StartStep(kStepStatus);
}


void
SourceControlNavigatorView::_StatusFinished(int32 exitCode)
{
	HiLo::RepositoryStatus status;
	bool listBranches = false;
	if (exitCode != 0) {
		_ShowState(B_TRANSLATE("git failed"));
		_LogOutput();
		_LogExitCode(exitCode);
	} else {
		std::string output;
		for (const std::string& line : fOutput)
			output += line + "\n";
		if (HiLo::ParseGitStatus(output, status)) {
			_ShowStatus(status);
			listBranches = true;
		} else {
			_ShowState(B_TRANSLATE("git failed"));
			_LogOutput();
			_Log(B_TRANSLATE("Could not read the output of git status."));
		}
	}
	// Open documents compare themselves with HEAD again, which a commit
	// or a checkout may have moved.
	if (Window() != NULL)
		Window()->PostMessage(kMsgSourceControlRefreshed);
	if (listBranches)
		_StartStep(kStepBranches);
	else
		_SequenceEnded();
}


// A failure only leaves the submenu empty. The current branch is marked and
// cannot be chosen.
void
SourceControlNavigatorView::_BranchesFinished(int32 exitCode)
{
	while (BMenuItem* old = fBranchMenu->RemoveItem((int32)0))
		delete old;

	if (exitCode == 0) {
		for (const std::string& line : fOutput) {
			BString name(line.c_str());
			name.Trim();
			if (name.IsEmpty())
				continue;

			BMessage* message = new (std::nothrow) BMessage(kMsgGitSwitch);
			message->AddString("branch", name.String());
			BMenuItem* item = new (std::nothrow) BMenuItem(name.String(),
				message);
			item->SetTarget(this);
			if (name == fBranch.c_str()) {
				item->SetMarked(true);
				item->SetEnabled(false);
			}
			fBranchMenu->AddItem(item);
		}
	}
	fBranchMenu->Superitem()->SetEnabled(fBranchMenu->CountItems() > 0);
	_SequenceEnded();
}


// git's own messages, such as a missing user.name, go to the console.
// Either way the list is refreshed afterwards.
void
SourceControlNavigatorView::_CommitStepFinished(Step step, int32 exitCode)
{
	_LogOutput();
	if (exitCode != 0) {
		if (HiLo::GitAuthenticationFailed(fOutput))
			_PasswordRefused();
		_LogExitCode(exitCode);
	}
	else if (step == kStepAdd) {
		_StartStep(kStepCommit);
		return;
	} else {
		fMessageControl->SetText("");
		_UpdateCommitButton();
	}
	_StartRefresh();
}


// Runs the commands one after the other, then refreshes; nothing starts
// while git runs.
void
SourceControlNavigatorView::_StartAction(
	const std::vector<HiLo::Command>& commands)
{
	if (fStep != kStepNone || fRoot.empty() || commands.empty())
		return;

	fActionCommands = commands;
	fRefreshPending = false;
	fRunGeneration = fGeneration;
	_StartStep(kStepAction);
}


// git's output goes to the Console; a failed command ends the action.
void
SourceControlNavigatorView::_ActionStepFinished(int32 exitCode)
{
	_LogOutput();
	if (!fActionCommands.empty())
		fActionCommands.erase(fActionCommands.begin());
	if (exitCode != 0) {
		if (HiLo::GitAuthenticationFailed(fOutput))
			_PasswordRefused();
		_LogExitCode(exitCode);
		fActionCommands.clear();
	} else if (!fActionCommands.empty()) {
		_StartStep(kStepAction);
		return;
	}
	_StartRefresh();
}


// Opens the password dialog when the action needs one that was not asked
// for yet. The dialog sends the action's message again once it is answered;
// Cancel drops the action.
bool
SourceControlNavigatorView::_AskForPassword(uint32 what)
{
	if (fStep != kStepNone || fRoot.empty() || !fSshRemote || fPasswordAsked
		|| Window() == NULL) {
		return false;
	}
	if (fPasswordPrompt.IsValid())
		return true;

	// A password stored earlier saves the dialog.
	BString stored;
	if (ApiKeyStore::LoadGitPassword(fRemoteUrl.c_str(), stored)) {
		fPassword = stored.String();
		fPasswordAsked = true;
		fPasswordStored = true;
		return false;
	}

	fPendingWhat = what;
	NamePromptWindow* window = new (std::nothrow) NamePromptWindow(
		B_TRANSLATE("Password for git over SSH"), B_TRANSLATE("Password:"),
		BMessage(kMsgGitPasswordEntered), BMessenger(this), "", true, true,
		B_TRANSLATE("Store password securely"));
	if (window == NULL)
		return false;
	fPasswordPrompt = BMessenger(window);
	window->Show();
	return true;
}


void
SourceControlNavigatorView::_PasswordEntered(BMessage* message)
{
	fPassword = message->GetString("name", "");
	fPasswordAsked = true;
	fPasswordStored = false;
	if (message->GetBool("option", false) && !fPassword.empty()
		&& !fRemoteUrl.empty()) {
		if (ApiKeyStore::StoreGitPassword(fRemoteUrl.c_str(),
				fPassword.c_str()) == B_OK) {
			fPasswordStored = true;
		} else {
			_Log(B_TRANSLATE("Could not store the password in the key "
				"store."));
		}
	}

	const uint32 what = fPendingWhat;
	fPendingWhat = 0;
	if (what == 0 || Window() == NULL)
		return;

	if (fStep != kStepNone) {
		// A refresh started while the dialog was open.
		_Log(B_TRANSLATE("git was busy; choose the action again."));
		return;
	}
	Window()->PostMessage(what, this);
}


// After a refused login the next action asks again.
void
SourceControlNavigatorView::_ForgetPassword()
{
	fPassword.clear();
	fPasswordAsked = false;
	fPasswordStored = false;
}


// A password that does not work must not come back from the key store at
// the next try.
void
SourceControlNavigatorView::_PasswordRefused()
{
	if (fPasswordStored) {
		ApiKeyStore::RemoveGitPassword(fRemoteUrl.c_str());
		_Log(B_TRANSLATE("git refused the stored password; it was removed "
			"from the key store."));
	}
	_ForgetPassword();
}


// The script ssh runs to ask for a password. It holds no secret, since the
// password reaches it through the environment, so it is made once per
// process in the temporary directory and removed with the view.
bool
SourceControlNavigatorView::_EnsureAskPassScript()
{
	if (!fAskPassPath.empty())
		return true;

	BPath path;
	if (find_directory(B_SYSTEM_TEMP_DIRECTORY, &path) != B_OK)
		path.SetTo("/tmp");
	BString name("HiLo-askpass-");
	name << (int32)getpid();
	path.Append(name.String());

	unlink(path.Path());
	const int file = open(path.Path(), O_WRONLY | O_CREAT | O_EXCL, S_IRWXU);
	if (file < 0)
		return false;
	const std::string script = HiLo::GitAskPassScript();
	const bool written = write(file, script.data(), script.size())
		== (ssize_t)script.size();
	close(file);
	if (!written) {
		unlink(path.Path());
		return false;
	}

	fAskPassPath = path.Path();
	return true;
}


// Makes the command answer ssh's password prompts with the dialog's
// answer; without one, or when the script cannot be made, it runs as it is.
void
SourceControlNavigatorView::_ApplyPassword(HiLo::Command& command)
{
	if (!fSshRemote || fPassword.empty())
		return;
	if (!_EnsureAskPassScript()) {
		_Log(B_TRANSLATE("Could not make the script that gives the password "
			"to ssh."));
		return;
	}
	HiLo::AddGitPassword(command, fAskPassPath, fPassword);
}


std::vector<ChangedFile>
SourceControlNavigatorView::_SelectedFiles() const
{
	std::vector<ChangedFile> files;
	for (int32 i = 0; fListView->CurrentSelection(i) >= 0; i++) {
		ChangeItem* item = dynamic_cast<ChangeItem*>(
			fListView->ItemAt(fListView->CurrentSelection(i)));
		if (item != NULL)
			files.push_back(item->File());
	}
	return files;
}


void
SourceControlNavigatorView::_StageSelected()
{
	std::vector<std::string> paths;
	for (const ChangedFile& file : _SelectedFiles()) {
		if (CanStage(file))
			paths.push_back(file.path);
	}
	if (!paths.empty())
		_StartAction({ HiLo::GitAddCommand(fRoot, paths) });
}


// Adds a pattern per selected untracked file to the .gitignore at the
// root, creating it when needed.
void
SourceControlNavigatorView::_IgnoreSelected()
{
	if (fStep != kStepNone || fRoot.empty())
		return;

	std::vector<std::string> patterns;
	for (const ChangedFile& file : _SelectedFiles()) {
		if (CanIgnore(file))
			patterns.push_back(HiLo::GitIgnorePattern(file.path));
	}
	if (patterns.empty())
		return;

	const std::string path = fRoot + "/.gitignore";
	std::string text;
	{
		std::ifstream input(path, std::ios::binary);
		if (input) {
			std::ostringstream stream;
			stream << input.rdbuf();
			text = stream.str();
		}
	}
	for (const std::string& pattern : patterns)
		text = HiLo::AddGitIgnorePattern(text, pattern);

	std::ofstream output(path, std::ios::binary | std::ios::trunc);
	output << text;
	output.close();
	if (!output) {
		BString line(B_TRANSLATE("Could not write \"%path%\"."));
		line.ReplaceFirst("%path%", path.c_str());
		_Log(line.String());
	}
	Refresh();
}


// Deleting cannot be undone, so it asks first; the paths go with the
// reply, so that a refresh in between changes nothing.
void
SourceControlNavigatorView::_AskDeleteSelected()
{
	if (fStep != kStepNone || fRoot.empty())
		return;

	BMessage* reply = new (std::nothrow) BMessage(kMsgGitDeleteConfirmed);
	if (reply == NULL)
		return;
	int32 count = 0;
	for (const ChangedFile& file : _SelectedFiles()) {
		if (IsTracked(file)) {
			reply->AddString("tracked", file.path.c_str());
			if (!file.originalPath.empty())
				reply->AddString("tracked", file.originalPath.c_str());
		} else
			reply->AddString("untracked", file.path.c_str());
		count++;
	}
	if (count == 0) {
		delete reply;
		return;
	}

	BString countText;
	countText << count;
	BString text(B_TRANSLATE("Delete the %count% selected files from the "
		"disk? Their changes that are not committed are lost; this cannot "
		"be undone."));
	text.ReplaceFirst("%count%", countText.String());
	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Delete files"),
		text.String(), B_TRANSLATE("Cancel"), B_TRANSLATE("Delete"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL) {
		delete reply;
		return;
	}
	alert->SetShortcut(0, B_ESCAPE);
	alert->Go(new (std::nothrow) BInvoker(reply, this));
}


void
SourceControlNavigatorView::_DeleteFiles(BMessage* message)
{
	std::vector<std::string> tracked;
	std::vector<std::string> untracked;
	const char* path;
	for (int32 i = 0; message->FindString("tracked", i, &path) == B_OK; i++)
		tracked.push_back(path);
	for (int32 i = 0; message->FindString("untracked", i, &path) == B_OK;
			i++) {
		untracked.push_back(path);
	}

	std::vector<HiLo::Command> commands;
	if (!tracked.empty())
		commands.push_back(HiLo::GitRemoveCommand(fRoot, tracked));
	if (!untracked.empty())
		commands.push_back(HiLo::GitCleanCommand(fRoot, untracked));
	_StartAction(commands);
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
	fPullRequestItem->SetEnabled(false);
	fBranchMenu->Superitem()->SetEnabled(false);
	_RemoveItems();
	_UpdateCommitButton();
}


// Rebuilds the list, keeping the selection of paths that are still listed.
void
SourceControlNavigatorView::_ShowStatus(
	const HiLo::RepositoryStatus& status)
{
	fBranch = status.branch;
	fPullRequestItem->SetEnabled(
		!HiLo::GitHubPullRequestUrl(fAnyRemoteUrl, fBranch).empty());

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


// Commit needs a message and a selection, the Repository pop-up a
// repository, and both wait while git runs.
void
SourceControlNavigatorView::_UpdateCommitButton()
{
	fCommitButton->SetEnabled(fStep == kStepNone
		&& fMessageControl->TextLength() > 0
		&& fListView->CurrentSelection() >= 0);
	fRepositoryField->SetEnabled(fStep == kStepNone && !fRoot.empty());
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
