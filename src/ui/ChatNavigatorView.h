/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_NAVIGATOR_VIEW_H
#define CHAT_NAVIGATOR_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <string>
#include <vector>

#include "ChatCompletions.h"
#include "ChatEndpoint.h"
#include "ChatInstructions.h"
#include "ChatMode.h"
#include "ChatProtocol.h"
#include "ChatReadAccess.h"
#include "ChatSession.h"
#include "ChatSkills.h"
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
class ChatNoticeView;
class MarkdownPreviewView;


// What the Chat navigator needs from the window: the project's files and
// editors, the issues and the Console, the builds and test runs, the API
// keys, the model and its endpoint. Every call is made on the window
// thread.
class ChatHost {
public:
	virtual						~ChatHost();

	virtual	bool				ReadProjectFile(const std::string& relativePath,
									std::string& text, bool& exists,
									std::string& error) = 0;
									// The open tab's text when the file is
									// open, else the file on disk; exists
									// false and B_OK-like true when there
									// is no such file. relativePath may
									// also be absolute, which the navigator
									// passes only after its read check
									// (CheckReadPath).
	virtual	std::vector<HiLo::SearchMatch> SearchProject(
									const std::string& query,
									bool matchCase) = 0;
									// The project's files, open tabs with
									// their unsaved text; none without a
									// project.
	virtual	std::vector<HiLo::Diagnostic> BuildIssues() = 0;
									// The Issues navigator's, with
									// project-relative paths where they
									// are inside the project.
	virtual	BString				ConsoleText() = 0;
									// The Console's whole text.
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
									const HiLo::ChangeProposal&
										proposal,
									std::string& error) = 0;
									// Writes proposal.newText to the file,
									// reopening its tab when it is open;
									// false with the reason, for instance
									// for a read-only tab.
	virtual	bool				ChatApiKey(const std::string& endpointId,
									BString& key, BString& source) = 0;
									// The key of the endpoint, or of the
									// Anthropic API for an empty id; false
									// when none is configured; source
									// names where it came from, for the
									// log.
	virtual	BString				ChatModel() = 0;
									// The model id of new conversations.
	virtual	std::string			ChatEndpointId() = 0;
									// The endpoint of ChatModel(): the id
									// of a configured endpoint, or empty
									// for the Anthropic API.
	virtual	bool				FindChatEndpoint(const std::string& id,
									HiLo::ChatEndpoint& endpoint) = 0;
									// false when no endpoint has the id
									// (any longer).
	virtual	HiLo::ChatMode		ChatMode() = 0;
	virtual	void				SetChatMode(HiLo::ChatMode mode) = 0;
									// The mode the navigator starts in, and
									// the one the user picked, to be kept
									// in the settings.
	virtual	BString				ChatRequestDirectory() = 0;
									// Where the private request files go.
	virtual	void				Log(const char* line) = 0;
									// Adds a line to the Console.
};


// The Chat navigator: a conversation with Claude, or with a model of a
// configured OpenAI-compatible endpoint, about the open project. A
// conversation stays with the model and the endpoint it started with.
// Replies stream into the transcript as they arrive; the tools the model
// calls run through the host, one after the other in the order of the
// calls, as the mode picked in the Mode menu lets them (ChatCallActionFor):
// a build or test run may wait in the approval panel until the user runs
// or denies it, a proposed file change in the proposal panel until the
// user applies or rejects it, and a read of a file outside the project in
// the permission panel until the user allows or denies it (CheckReadPath;
// a file allowed for the chat is read without asking until the
// conversation ends). A command (run_command) waits in the approval panel
// in every mode but Auto, then runs in the project directory on the view's
// own runner, within its time limit; a change to a file outside the
// project is reviewed, or applied in Auto mode, like any other change. Choosing Auto mode asks for confirmation in an
// alert, and so does the first Send in an Auto mode the settings kept.
// The loop goes on until a reply calls no tool. Requests are made by curl
// on the view's own BuildRunner, one at a time; New Conversation and
// Clear() bump a generation counter, so that the output of a request made
// before is dropped. A notice at the top says that code generated by the
// LLM cannot be committed to the Haiku core project; it is only shown.
// Each conversation is saved after every turn (ChatHistory), and the
// Saved Conversations button opens one of the project's again or deletes
// the current one; one icon button sends or, while a turn runs, stops.
class ChatNavigatorView : public BGroupView {
public:
								ChatNavigatorView();
	virtual						~ChatNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetHost(ChatHost* host);
									// Takes the mode from the host, which
									// the view does not own.
			void				SetProject(const HiLo::Project& project);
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
									// Makes the message field the focus.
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
			void				ChatSettingsChanged();
									// The model, its endpoint or the
									// endpoints changed: the model line
									// follows.

private:
			enum TurnState {
				kIdle,
				kRequesting,
				kRunningAction,
				kAwaitingDecision,
				kAwaitingApproval,
				kAwaitingPermission
			};

			enum PermitChoice {
				kDenyRead,
				kAllowOnce,
				kAllowForChat
			};

			void				_ResetConversation();
			void				_ApplyEndpoint();
			void				_LoadSkills();
			void				_ApplyCompactionLimit();
			BString				_AssistantName() const;
			HiLo::ChatReplyAssembler& _Assembler();
			const HiLo::ChatReplyAssembler& _Assembler() const;
			void				_ResetAssemblers();
			void				_Send();
			void				_Stop();
			std::string			_HistoryDirectory() const;
			void				_SaveConversation();
			void				_ShowHistoryMenu();
			void				_OpenConversation(const char* path);
			void				_AskDeleteConversation();
			void				_DeleteConversation(const char* path);
			void				_StartRequest();
			void				_RequestOutput(const char* line);
			void				_RequestFinished(int32 exitCode);
			bool				_StartCompaction(bool now);
			void				_CompactionFinished(int32 exitCode);
			void				_DrainEvents();
			void				_RunPendingTools();
			bool				_RunTool(const HiLo::ChatToolCall& call);
			bool				_StartAction(
									const HiLo::ChatToolCall& call);
			bool				_StartCommand(
									const HiLo::ChatToolCall& call);
			void				_CommandOutput(const char* line);
			void				_CommandFinished(int32 exitCode);
			void				_StopCommand();
			bool				_ReadFile(const HiLo::ChatToolCall& call);
			void				_ReadFileAt(
									const HiLo::ChatToolCall& call,
									const std::string& physicalPath,
									HiLo::ReadBasis basis);
			bool				_ProposeChange(
									const HiLo::ChatToolCall& call,
									bool apply);
			void				_ApplyChange(const std::string& id,
									const HiLo::ChangeProposal&
										proposal,
									bool automatic);
			void				_Answer(const std::string& id,
									const std::string& content, bool isError,
									const BString& note);
			void				_ActionFinished(const std::string& content,
									bool isError, const BString& note);
			void				_Decide(bool apply);
			void				_Approve(bool run);
			void				_Permit(PermitChoice choice);
			void				_SetMode(HiLo::ChatMode mode);
			void				_MarkMode(HiLo::ChatMode mode);
			void				_ConfirmAuto(bool thenSend);
			void				_AutoAnswered(bool useAuto, bool thenSend);
			void				_StopPendingCalls();
			void				_FailTurn(const char* error);
			void				_StopTurn();
			void				_EndTurn(const char* status);

			void				_ShowProposal(const std::string& id,
									const HiLo::ChangeProposal&
										proposal);
			void				_HideProposal();
			void				_ShowApproval(
									const HiLo::ChatToolCall& call);
			void				_HideApproval();
			void				_ShowPermission(
									const HiLo::ChatToolCall& call,
									const std::string& physicalPath);
			void				_HidePermission();
			void				_FollowEndAfterLayout();
			std::string			_StreamingText() const;
			void				_ScheduleRender();
			void				_Render();
			void				_SetStatus(const char* status);
			void				_UpdateModelLine();
			void				_UpdateControls();
			void				_Log(const char* line);

			ChatHost*			fHost;
			ChatNoticeView*		fNoticeView;
									// The notice on LLM-generated code, at
									// the top; never sent to the model.
			BStringView*		fModelView;
									// The model and provider of the
									// conversation, or of the next one
									// while it is empty.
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
			BView*				fPermissionPanel;
			BStringView*		fPermissionTitleView;
			BTextView*			fPermissionPathView;
			BButton*			fDenyReadButton;
			BButton*			fAllowOnceButton;
			BButton*			fAllowForChatButton;
			BMenuField*			fModeField;
			ChatInputView*		fInputView;
			BButton*			fSendStopButton;
			BButton*			fNewButton;
			BButton*			fHistoryButton;
			BButton*			fCompactButton;
									// Compacts the conversation now; only
									// between turns, after a reply.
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
			HiLo::Project		fProject;
			HiLo::ChatSession fSession;
			std::vector<HiLo::ChatSkill> fSkills;
									// The user's and the project's skills,
									// loaded when a conversation starts or
									// is opened (ChatSkills.h).
			std::vector<HiLo::ChatInstructions> fInstructions;
									// The user's and the project's
									// AGENTS.md, loaded with the skills
									// (ChatInstructions.h).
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
			bool				fCompacting;
									// The request asks for the summary that
									// compacts the conversation; its reply
									// is not shown.
			HiLo::ChatRequestFiles fRequestFiles;
									// Of the running curl.
			HiLo::SseParser fParser;
			HiLo::ChatStreamAssembler fAssembler;
			HiLo::ChatCompletionsAssembler fCompletionsAssembler;
			bool				fCompletions;
									// The running request speaks Chat
									// Completions: fCompletionsAssembler
									// reads its stream, else fAssembler.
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
			HiLo::ChangeProposal fProposal;
			bool				fProposalShown;
			HiLo::ChatToolCall fApprovalCall;
									// The build or test run that waits in
									// the approval panel; its id is empty
									// when none does.
			bool				fApprovalShown;
			HiLo::ChatMode		fMode;
			HiLo::ChatToolCall fPermissionCall;
			std::string			fPermissionPath;
									// The read_file call that waits in the
									// permission panel, and the physical
									// path it would read; the id is empty
									// when none does.
			bool				fPermissionShown;
			HiLo::ChatReadGrants fReadGrants;
									// The files outside the project the
									// user allowed for this conversation;
									// never stored.
			bool				fAutoAlertOpen;
			bool				fAutoConfirmed;
									// The user chose Auto in its alert in
									// this window: an Auto mode restored
									// from the settings is confirmed at
									// the first Send.
			BuildRunner*		fCommandRunner;
			BMessageRunner*		fCommandTimer;
									// Fires at the command's time limit.
			BMessageRunner*		fCommandKillTimer;
									// Kills a command that outlived its
									// SIGTERM by a grace period.
			std::string			fCommandLine;
			std::string			fCommandOutput;
									// Of the running command; only its
									// end is kept.
			int32				fCommandTimeout;
			bool				fCommandTimedOut;
			BTextView*			fApprovalDetailView;
									// The command line of a run_command
									// that waits in the approval panel.
			bool				fApprovalDetailShown;
			float				fIconButtonHeight;
			bool				fSendStopShowsStop;
									// The button shows Stop: a turn runs.
			std::string			fConversationPath;
									// The file the conversation is saved
									// to; empty until its first save.
};


#endif	// CHAT_NAVIGATOR_VIEW_H
