/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_NAVIGATOR_VIEW_H
#define CHAT_NAVIGATOR_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <string>
#include <vector>

#include "ChatMode.h"
#include "ChatProtocol.h"
#include "ChatSession.h"
#include "ChatTools.h"
#include "ChatTransport.h"
#include "Diagnostic.h"
#include "Project.h"
#include "ProjectSearch.h"
#include "SseParser.h"


class BButton;
class BMenuField;
class BMessageRunner;
class BStringView;
class BTextView;
class BuildRunner;
class ChatInputView;
class MarkdownPreviewView;


// What the Chat navigator needs from the window: the project's files and
// editors, the issues and the Console, the builds and test runs, the API
// key and the model. Every call is made on the window thread.
class ChatHost {
public:
	virtual						~ChatHost();

	virtual	bool				ReadProjectFile(const std::string& relativePath,
									std::string& text, bool& exists,
									std::string& error) = 0;
									// The open tab's text when the file is
									// open, else the file on disk; exists
									// false and B_OK-like true when there
									// is no such file.
	virtual	std::vector<HaikuCode::SearchMatch> SearchProject(
									const std::string& query,
									bool matchCase) = 0;
	virtual	std::vector<HaikuCode::Diagnostic> BuildIssues() = 0;
	virtual	BString				ConsoleText() = 0;
	virtual	bool				StartChatBuild(const std::string& action,
									std::string& error) = 0;
									// "build" or "clean"; false with the
									// reason when it cannot start (no
									// project or scheme, another action
									// running). The outcome comes back
									// through
									// ChatNavigatorView::BuildFinished().
	virtual	bool				StartChatTests(std::string& error) = 0;
									// Every unit-test target; outcome
									// through TestsFinished().
	virtual	void				StopChatAction() = 0;
									// Stops the build or tests the chat
									// started (as Product > Stop).
	virtual	bool				ApplyChange(
									const HaikuCode::ChangeProposal&
										proposal,
									std::string& error) = 0;
	virtual	bool				ChatApiKey(BString& key,
									BString& source) = 0;
									// false when none is configured;
									// source names where it came from, for
									// the log.
	virtual	BString				ChatModel() = 0;
	virtual	HaikuCode::ChatMode	ChatMode() = 0;
	virtual	void				SetChatMode(HaikuCode::ChatMode mode) = 0;
									// The mode the navigator starts in, and
									// the one the user picked, to be kept
									// in the settings.
	virtual	BString				ChatRequestDirectory() = 0;
									// Where the private request files go.
	virtual	void				Log(const char* line) = 0;
};


// The Chat navigator: a conversation with Claude about the open project.
// Replies stream into the transcript as they arrive; the tools the model
// calls run through the host, one after the other in the order of the
// calls, as the mode picked in the Mode menu lets them (ChatCallActionFor):
// a build or test run may wait in the approval panel until the user runs
// or denies it, and a proposed file change in the proposal panel until the
// user applies or rejects it. The loop goes on until a reply calls no
// tool. Requests are made by curl on the view's own BuildRunner, one at a
// time; New Conversation and Clear() bump a generation counter, so that
// the output of a request made before is dropped.
class ChatNavigatorView : public BGroupView {
public:
								ChatNavigatorView();
	virtual						~ChatNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetHost(ChatHost* host);
			void				SetProject(const HaikuCode::Project& project);
									// Starts the conversation's system
									// prompt, tools and model for the
									// project. The same project directory
									// again keeps the conversation and
									// takes the new file list.
			void				Clear();
									// No project: stops the turn and
									// clears the conversation, the
									// proposal and the transcript.
			void				FocusInput();
			void				BuildFinished(bool stopped, int32 exitCode,
									int32 errors, int32 warnings);
			void				TestsFinished(bool stopped, int32 exitCode,
									int32 passed, int32 failed,
									int32 errors);
									// Both only for an action the chat
									// started; passed is negative when no
									// summary was seen.
			bool				IsBusy() const;
									// A turn is in progress.

private:
			enum TurnState {
				kIdle,
				kRequesting,
				kRunningAction,
				kAwaitingDecision,
				kAwaitingApproval
			};

			void				_ResetConversation();
			void				_Send();
			void				_Stop();
			void				_StartRequest();
			void				_RequestOutput(const char* line);
			void				_RequestFinished(int32 exitCode);
			void				_DrainEvents();
			void				_RunPendingTools();
			bool				_RunTool(const HaikuCode::ChatToolCall& call);
			bool				_StartAction(
									const HaikuCode::ChatToolCall& call);
			void				_ReadFile(const HaikuCode::ChatToolCall& call);
			bool				_ProposeChange(
									const HaikuCode::ChatToolCall& call,
									bool apply);
			void				_ApplyChange(const std::string& id,
									const HaikuCode::ChangeProposal&
										proposal,
									bool automatic);
			void				_Answer(const std::string& id,
									const std::string& content, bool isError,
									const BString& note);
			void				_ActionFinished(const std::string& content,
									bool isError, const BString& note);
			void				_Decide(bool apply);
			void				_Approve(bool run);
			void				_SetMode(HaikuCode::ChatMode mode);
			void				_StopPendingCalls();
			void				_FailTurn(const char* error);
			void				_StopTurn();
			void				_EndTurn(const char* status);

			void				_ShowProposal(const std::string& id,
									const HaikuCode::ChangeProposal&
										proposal);
			void				_HideProposal();
			void				_ShowApproval(
									const HaikuCode::ChatToolCall& call);
			void				_HideApproval();
			void				_FollowEndAfterLayout();
			std::string			_StreamingText() const;
			void				_ScheduleRender();
			void				_Render();
			void				_SetStatus(const char* status);
			void				_UpdateControls();
			void				_Log(const char* line);

			ChatHost*			fHost;
			MarkdownPreviewView* fTranscript;
			BView*				fProposalPanel;
			BStringView*		fProposalTitleView;
			BTextView*			fProposalDescriptionView;
			BTextView*			fDiffView;
			BButton*			fApplyButton;
			BButton*			fRejectButton;
			BView*				fApprovalPanel;
			BStringView*		fApprovalTitleView;
			BButton*			fRunButton;
			BButton*			fDenyButton;
			BMenuField*			fModeField;
			ChatInputView*		fInputView;
			BButton*			fSendButton;
			BButton*			fStopButton;
			BButton*			fNewButton;
			BStringView*		fStatusView;
			BuildRunner*		fRunner;
			BMessageRunner*		fRenderRunner;
									// Pending while a render waits.
			bool				fFollowEnd;
									// The transcript was at its end when
									// the proposal panel was shown or
									// hidden: the waiting render scrolls to
									// the end after the layout.

			bool				fHasProject;
			HaikuCode::Project	fProject;
			HaikuCode::ChatSession fSession;
			TurnState			fState;
			bool				fStopRequested;
									// Stop was pressed during this turn.

			uint32				fGeneration;
									// Bumped when the conversation is
									// cleared.
			uint32				fRequestGeneration;
									// fGeneration when the running curl
									// started.
			bool				fRequestRunning;
									// curl runs; cleared only by its
									// finished message.
			bool				fRequestDeferred;
									// A request waits for an earlier curl
									// to end.
			HaikuCode::ChatRequestFiles fRequestFiles;
									// Of the running curl.
			HaikuCode::SseParser fParser;
			HaikuCode::ChatStreamAssembler fAssembler;
			int32				fHttpStatus;
			BString				fKeySource;
			std::string			fBaseUrl;
									// Last logged.

			std::string			fActionCallId;
			std::string			fAction;
									// The call that waits for a build
									// ("build" or "clean") or the tests
									// ("tests").
			std::string			fProposalCallId;
			HaikuCode::ChangeProposal fProposal;
			bool				fProposalShown;
			HaikuCode::ChatToolCall fApprovalCall;
									// The build or test run that waits in
									// the approval panel; its id is empty
									// when none does.
			bool				fApprovalShown;
			HaikuCode::ChatMode	fMode;
};


#endif	// CHAT_NAVIGATOR_VIEW_H
