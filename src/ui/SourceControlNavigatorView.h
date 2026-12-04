/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SOURCE_CONTROL_NAVIGATOR_VIEW_H
#define SOURCE_CONTROL_NAVIGATOR_VIEW_H


#include <GroupView.h>
#include <Messenger.h>

#include <string>
#include <vector>

#include "GitStatus.h"
#include "Project.h"


class BButton;
class BListView;
class BMenu;
class BMenuItem;
class BMenuField;
class BStringView;
class BTextControl;
class BuildRunner;


// The Source Control navigator: the git branch and the changed files of
// the project's repository, with a commit field. Double-clicking a file
// posts kMsgOpenFileAtLine to the window, and so do the context menu's
// Open and Show Changes; its Compare with HEAD posts kMsgCompareWithHead
// for a modified file. The context menu also stages, ignores (in the
// root's .gitignore) and deletes the selected files, and the Repository
// pop-up pulls, pushes, stashes and pops the latest stash. git output goes
// out as kMsgLogLine, and every status read as
// kMsgSourceControlRefreshed. The list's selection chooses what Commit and
// the file actions act on.
//
// When the repository's remote is reached over SSH, the first Pull, Push or
// Commit asks for a password in a dialog (an empty one means none is
// needed). It is kept in memory until the project changes or git reports a
// refused login, and given to ssh through SSH_ASKPASS, so it is never
// written to disk or into a command line. The dialog's Store password
// securely option also keeps it in Haiku's key store, per remote URL, so
// that the next session does not ask; a stored password that git reports
// as refused is removed from the key store.
class SourceControlNavigatorView : public BGroupView {
public:
								SourceControlNavigatorView();
	virtual						~SourceControlNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HiLo::Project& project);
									// Remembers the directory and
									// refreshes.
			void				Clear();
			void				Refresh();
									// Runs git status again; coalesced
									// while git runs.

private:
			// One git process at a time: a refresh runs root then status,
			// a commit runs add (when needed), commit, then a refresh, and
			// an action runs its commands in turn, then a refresh.
			enum Step {
				kStepNone,
				kStepRoot,
				kStepRemote,
				kStepStatus,
				kStepAdd,
				kStepCommit,
				kStepAction,
				kStepBranches
					// Lists the local branches after a status.
			};

			void				_StartRefresh();
			void				_StartCommit();
			void				_StartStep(Step step);
			void				_StepFinished(int32 exitCode);
			void				_RootFinished(int32 exitCode);
			void				_RemoteFinished(int32 exitCode);
			void				_StatusFinished(int32 exitCode);
			void				_BranchesFinished(int32 exitCode);
									// Refills Repository > Switch Branch.
			void				_CommitStepFinished(Step step,
									int32 exitCode);
			void				_StartAction(const std::vector<
									HiLo::Command>& commands);
			void				_ActionStepFinished(int32 exitCode);
			bool				_AskForPassword(uint32 what);
									// True when it opened the dialog, which
									// sends what again once answered.
			void				_PasswordEntered(BMessage* message);
			void				_ForgetPassword();
			void				_PasswordRefused();
									// git refused the login: forgets the
									// password, in the key store too.
			bool				_EnsureAskPassScript();
			void				_ApplyPassword(HiLo::Command& command);
			void				_StageSelected();
			void				_IgnoreSelected();
			void				_AskDeleteSelected();
			void				_DeleteFiles(BMessage* message);
			std::vector<HiLo::ChangedFile> _SelectedFiles() const;
			void				_SequenceEnded();
			void				_ShowState(const char* label);
									// Empties the list.
			void				_ShowStatus(
									const HiLo::RepositoryStatus&
										status);
			void				_RemoveItems();
			void				_OpenItems(const std::vector<int32>& indexes,
									bool changes);
									// changes: in their Changes view.
			std::vector<int32>	_SelectedIndexes() const;
			void				_UpdateCommitButton();
			void				_LogOutput();
			void				_LogExitCode(int32 exitCode);
			void				_Log(const char* line);

			BStringView*		fBranchView;
			BListView*			fListView;
			BTextControl*		fMessageControl;
			BButton*			fRefreshButton;
			BButton*			fCommitButton;
			BMenuField*			fRepositoryField;
			BMenu*				fBranchMenu;
									// Switch Branch: the local branches.
			BMenuItem*			fPullRequestItem;
									// Create Pull Request; enabled for a
									// branch of a github.com remote.
			BuildRunner*		fRunner;

			std::string			fDirectory;
			std::string			fRoot;
			std::vector<std::string> fOutput;
				// The lines of the running step.
			std::vector<std::string> fAddPaths;
			std::vector<std::string> fCommitPaths;
			std::string			fCommitMessage;
			bool				fSshRemote;
				// The remote that pull and push use is reached over SSH.
			std::string			fRemoteUrl;
				// Its URL; empty unless fSshRemote.
			std::string			fAnyRemoteUrl;
				// The URL of that remote over any protocol, as git prints it.
			std::string			fBranch;
				// The branch of the last status, "" before one.
			bool				fPasswordAsked;
			bool				fPasswordStored;
				// The password is in the key store.
			std::string			fPassword;
				// Empty when the answer was that none is needed.
			uint32				fPendingWhat;
				// The action waiting for the password.
			BMessenger			fPasswordPrompt;
			std::string			fAskPassPath;
				// The script that answers ssh; made when first needed.
			std::vector<HiLo::Command> fActionCommands;
				// The commands of the running action still to run, the
				// running one first.
			Step				fStep;
			int32				fGeneration;
				// Bumped by SetProject() and Clear().
			int32				fRunGeneration;
				// fGeneration when the running sequence started.
			bool				fRefreshPending;
			bool				fGitMissingLogged;
};


#endif	// SOURCE_CONTROL_NAVIGATOR_VIEW_H
