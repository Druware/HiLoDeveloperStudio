/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SOURCE_CONTROL_NAVIGATOR_VIEW_H
#define SOURCE_CONTROL_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <string>
#include <vector>

#include "GitStatus.h"
#include "Project.h"


class BButton;
class BListView;
class BMenuField;
class BStringView;
class BTextControl;
class BuildRunner;


// The Source Control navigator: the git branch and the changed files of
// the project's repository, with a commit field. Double-clicking a file
// posts kMsgOpenFileAtLine to the window, and so do the context menu's
// Open and Show Changes; the context menu also stages, ignores (in the
// root's .gitignore) and deletes the selected files, and the Repository
// pop-up pulls, pushes, stashes and pops the latest stash. git output goes
// out as kMsgLogLine, and every status read as
// kMsgSourceControlRefreshed. The list's selection chooses what Commit and
// the file actions act on.
class SourceControlNavigatorView : public BGroupView {
public:
								SourceControlNavigatorView();
	virtual						~SourceControlNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HaikuCode::Project& project);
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
				kStepStatus,
				kStepAdd,
				kStepCommit,
				kStepAction
			};

			void				_StartRefresh();
			void				_StartCommit();
			void				_StartStep(Step step);
			void				_StepFinished(int32 exitCode);
			void				_RootFinished(int32 exitCode);
			void				_StatusFinished(int32 exitCode);
			void				_CommitStepFinished(Step step,
									int32 exitCode);
			void				_StartAction(const std::vector<
									HaikuCode::Command>& commands);
			void				_ActionStepFinished(int32 exitCode);
			void				_StageSelected();
			void				_IgnoreSelected();
			void				_AskDeleteSelected();
			void				_DeleteFiles(BMessage* message);
			std::vector<HaikuCode::ChangedFile> _SelectedFiles() const;
			void				_SequenceEnded();
			void				_ShowState(const char* label);
									// Empties the list.
			void				_ShowStatus(
									const HaikuCode::RepositoryStatus&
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
			BuildRunner*		fRunner;

			std::string			fDirectory;
			std::string			fRoot;
			std::vector<std::string> fOutput;
				// The lines of the running step.
			std::vector<std::string> fAddPaths;
			std::vector<std::string> fCommitPaths;
			std::string			fCommitMessage;
			std::vector<HaikuCode::Command> fActionCommands;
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
