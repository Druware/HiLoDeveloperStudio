/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <MessageFilter.h>
#include <Messenger.h>
#include <Path.h>
#include <String.h>
#include <Window.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "BreakpointStore.h"
#include "BuildPlanner.h"
#include "ChatNavigatorView.h"
#include "DebugSession.h"
#include "FileChange.h"
#include "KeyBindings.h"
#include "MarkdownLayout.h"
#include "Project.h"
#include "QuickReference.h"
#include "SchemeEdit.h"


struct entry_ref;
class BFilePanel;
class BMenu;
class BMenuBar;
class BMenuItem;
class BMessageRunner;
class BRefFilter;
class BSplitView;
class BuildRunner;
class DebugAreaView;
class DocumentView;
class EditorAreaView;
class EditorPluginView;
class InspectorView;
class LanguageServers;
class NavigatorView;
class Settings;
class ToolBarView;


class MainWindow : public BWindow, private ChatHost {
public:
								MainWindow(Settings* settings,
									int32 windowIndex = 0);
									// windowIndex: how many project
									// windows are open already; each
									// offsets the frame a little.
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				MenusBeginning();
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			enum Action {
				kNoAction,
				kBuildAction,
				kCleanAction,
				kRunAction,
				kTestAction
					// Builds a unit-test target, then the Tests navigator
					// runs it.
			};

			struct TestRequest {
				std::string		target;
				std::string		name;
					// Empty for all of the target's tests.
			};

	// ChatHost
	virtual	bool				ReadProjectFile(const std::string& relativePath,
									std::string& text, bool& exists,
									std::string& error);
	virtual	std::vector<HiLo::SearchMatch> SearchProject(
									const std::string& query,
									bool matchCase);
	virtual	std::vector<HiLo::Diagnostic> BuildIssues();
	virtual	BString				ConsoleText();
	virtual	bool				StartChatBuild(const std::string& action,
									std::string& error);
	virtual	bool				StartChatTests(std::string& error);
	virtual	void				StopChatAction();
	virtual	bool				ApplyChange(
									const HiLo::ChangeProposal&
										proposal,
									std::string& error);
	virtual	bool				ChatApiKey(const std::string& endpointId,
									BString& key, BString& source);
	virtual	BString				ChatModel();
	virtual	std::string			ChatEndpointId();
	virtual	bool				FindChatEndpoint(const std::string& id,
									HiLo::ChatEndpoint& endpoint);
	virtual	HiLo::ChatMode		ChatMode();
	virtual	void				SetChatMode(HiLo::ChatMode mode);
	virtual	BString				ChatRequestDirectory();
	virtual	void				Log(const char* line);

	static	BRect				_InitialFrame(const Settings* settings,
									int32 windowIndex);

			BMenuBar*			_BuildMenuBar();
			void				_Log(const char* line);
			void				_HandleRef(const entry_ref& ref,
									bool routed = false);
			status_t			_OpenRef(const entry_ref& ref,
									bool readOnly = false);
			status_t			_SaveDocument(DocumentView* document);
			status_t			_SavePluginView(EditorPluginView* view);
			bool				_SaveAllModified();
			void				_CloseCurrentFile();
			void				_CloseTab(int32 index);
			void				_DocumentSelected();
			bool				_IsQuickReferenceVisible() const;
			void				_ScheduleQuickReference();
			void				_UpdateQuickReference();
			void				_ShowOpenPanel();
			void				_ShowImportPanel();
			void				_ImportBuildFile(const entry_ref& ref);
			void				_ShowAlert(const char* text);
			void				_ShowComparePanel(uint32 what);
			void				_CompareFiles(const BPath& left,
									const BPath& right,
									const char* headPath = NULL);
			void				_CompareWithHead(const char* root,
									const char* path);
			void				_ApplyPatch(const BPath& patch,
									const BPath& target);
			void				_CheckDiskChanges();
			void				_TogglePane(BSplitView* splitView,
									int32 index);
			void				_UpdatePaneButtons();
			void				_SetPaneLayout(MarkdownLayout layout);
			void				_ShowHelp();

			void				_OpenProject(const char* path);
			void				_OpenDirectory(const BPath& directory);
			void				_RequestProject(const entry_ref& ref);
			void				_ReportProject();
			void				_SetWindowList(const BMessage* message);
			void				_UpdateWindowMenu();
			void				_AddRecentPath(const char* path);
			void				_UpdateRecentMenu();
			void				_ShowNewProjectWindow();
			bool				_SaveProject();
			status_t			_ReadProjectStamp(
									HiLo::FileStamp& stamp) const;
			void				_CheckProjectFile();
			bool				_ConfirmProjectOverwrite();
			bool				_ConfirmProjectFileReplace(const char* path);
			void				_UseProjectFile(const char* path);
			void				_ReloadProject();
			void				_RefreshProjectTree();
			const HiLo::Group* _FindGroup(
									const std::vector<std::string>& path)
										const;
			std::string			_DefaultTargetName() const;
			void				_PromptName(uint32 what, const char* title);
			void				_CreateFile(const char* name,
									const std::vector<std::string>& group);
			void				_CreateGroup(const char* name,
									const std::vector<std::string>& parent);
			void				_CreateUnitTestTarget(const char* name);
			void				_ShowAddFilesPanel();
			void				_AddFiles(BMessage* message);
			void				_RemoveSelectedFile();
			void				_DeleteSelectedGroup();
			void				_ToggleTargetMembership(BMessage* message);
			void				_NavigatorSelectionChanged();
			void				_ShowInspectorFile(const char* path);
			void				_ShowProjectEditor();

			void				_ToggleBreakpoint(const char* path,
									int32 line);
			void				_DeleteBreakpoint(const char* path,
									int32 line);
			void				_DeleteAllBreakpoints();
			void				_AddWatch(const char* expression);
			void				_RemoveWatch(int32 index);
			void				_ApplyWatches();
			void				_ShowWatches();
			void				_EditBreakpointCondition(const char* path,
									int32 line, bool add);
			void				_SetBreakpointCondition(const char* path,
									int32 line, const char* condition,
									bool add);
			void				_ShowBreakpoints();
			void				_RefreshBreakpoints();
			void				_SelectBreakpoint(int32 index);
			void				_ConsoleInput(const char* text);

			void				_StartDebugging();
			void				_SendDebugCommand(const std::string& command);
			void				_DebugOutput(const char* line);
			void				_HandleDebugEvent(
									const HiLo::DebugEvent& event);
			void				_DebugFinished(int32 exitCode);
			void				_StopDebugging();
			void				_SelectDebugFrame(int32 index);
			void				_SelectDebugThread(int32 index);
			void				_ReadDebugMemory();
			void				_RefreshDebugState();
			void				_ClearDebugState();
			status_t			_ShowSourceLine(const std::string& file,
									int32 line);
			void				_SetExecutionMarker(const char* path,
									int32 line);
			void				_UpdateDebugControls();
			void				_ApplyBuildSetting(BMessage* message);
			void				_CloseProject();
			void				_SetSchemes();
			void				_RefreshSchemes(BString activeName);
			void				_SelectScheme(const char* name);
			bool				_ActiveScheme(HiLo::Scheme& scheme,
									bool* stored = NULL) const;
			void				_ShowSchemeEditor(bool newScheme);
			void				_CloseSchemeEditor();
			void				_SaveScheme(BMessage* message);
			void				_AskDeleteScheme();
			void				_DeleteScheme(BMessage* message);
			void				_InvokeNavigatorItem(int32 index);
			void				_OpenProjectFile(const char* relativePath,
									bool asText);
			void				_SelectIssue(int32 index);
			void				_OpenFileAtLine(BMessage* message);
			void				_ReplaceAll(BMessage* message);
			void				_UpdateAnnotations();
			void				_UpdateLanguageServers(bool resend = false);
			void				_ApplyLanguageServerSettings();
			void				_LanguageServerMessage(BMessage* message);
			void				_LogLanguageServer(const std::string& message);
			void				_AskLanguageServer(uint32 what);
			void				_ShowDefinition(const BMessage* message);
			void				_JumpToSymbol(
									const HiLo::SymbolReference& reference);
			void				_ShowCompletions(const BMessage* message);
			void				_InsertCompletion(const BMessage* message);

			bool				_CanStartAction(BString& reason) const;
			bool				_CheckIdle();
			void				_StartBuild(HiLo::BuildAction action,
									bool runAfterBuild,
									bool debugAfterBuild = false);
			bool				_StartSchemeBuild(
									const HiLo::Scheme& scheme,
									HiLo::SchemeAction schemeAction,
									HiLo::BuildAction buildAction,
									Action action);
			bool				_StartNextBuildStep(
									HiLo::BuildAction buildAction,
									std::string& error);
			void				_StartRun();
			bool				_CheckLaunchable(
									const HiLo::Target& target);
			void				_Stop();
			void				_UpdateStopButton();
			void				_BuildOutput(const char* line);
			bool				_BuildFinished(int32& exitCode);
			void				_RunFinished(int32 exitCode);

			std::string			_TestConfigurationName() const;
			void				_SetTestsProject();
			void				_StartTests(BMessage* message);
			void				_StartNextTest();
			void				_StartTestRun();
			void				_TestsFinished(BMessage* message);

			bool				_DocumentText(const std::string& path,
									std::string& text) const;
			bool				_ApplyChangeToOpenDocument(
									DocumentView* document,
									const std::string& path,
									const HiLo::ChangeProposal&
										proposal,
									std::string& error);
			bool				_ApplyChangeOnDisk(const std::string& path,
									const HiLo::ChangeProposal&
										proposal,
									std::string& error);
			void				_ChatActionFinished(Action action,
									int32 exitCode);
			void				_ChatTestsFinished(BMessage* message);
			void				_ChatTestsDone();
			void				_ShowSettingsWindow();
			void				_EditorSettingsChanged(BMessage* message);
			void				_ApplyEditorPreferences();
			void				_KeyBindingsChanged(BMessage* message);
			void				_ApplyKeyBindings(BMenu* menuBar = NULL);
			bool				_InvokeFunctionKey(BMessage* message);
	static	filter_result		_FunctionKeyFilter(BMessage* message,
									BHandler** target,
									BMessageFilter* filter);
			void				_ToggleBreakpointAtCaret();
			void				_ChatSettingsChanged(BMessage* message);
			void				_AnnounceChatSettings();
			void				_ChatSettingsApplied();
			void				_RemoveChatKey(BMessage* message);
			void				_SendChatKeyStatus();

			Settings*			fSettings;

			ToolBarView*		fToolBar;
			NavigatorView*		fNavigator;
			EditorAreaView*		fEditor;
			InspectorView*		fInspector;
			DebugAreaView*		fDebugArea;
			BSplitView*			fMainSplit;
			BSplitView*			fCenterSplit;

			BMenuItem*			fCloseProjectItem;
			BMenu*				fRecentMenu;
			BMenuItem*			fSaveItem;
			BMenuItem*			fSaveAllItem;
			BMenuItem*			fCloseFileItem;
			BMenuItem*			fNextTabItem;
			BMenuItem*			fPreviousTabItem;
			BMenu*				fWindowMenu;
			int32				fWindowMenuFixedItems;
				// The items before the list of project windows.
			std::vector<std::pair<BMessenger, BString> > fWindowList;
				// Every project window and its title, in the order they were
				// opened, as the application last sent them.
			BMenu*				fFindMenu;
			BMenuItem*			fFindInProjectItem;
			BMenu*				fNavigatorsMenu;
			BMenuItem*			fToggleNavigatorItem;
			BMenuItem*			fToggleInspectorItem;
			BMenuItem*			fToggleDebugAreaItem;
			BMenuItem*			fEditorOnlyItem;
			BMenuItem*			fEditorAndPreviewItem;
			BMenuItem*			fPreviewOnlyItem;
			BMenuItem*			fShowChangesItem;
			BMenuItem*			fRunItem;
			BMenuItem*			fStopItem;
			BMenuItem*			fBuildItem;
			BMenuItem*			fCleanItem;
			BMenuItem*			fDebugItem;
			BMenuItem*			fTestItem;
			BMenuItem*			fDeleteAllBreakpointsItem;
			BMenuItem*			fDebugContinueItem;
			BMenuItem*			fDebugPauseItem;
			BMenuItem*			fDebugStepOverItem;
			BMenuItem*			fDebugStepIntoItem;
			BMenuItem*			fDebugStepOutItem;
			BMenuItem*			fDebugStopItem;
			BMenuItem*			fToggleBreakpointItem;
			BMenuItem*			fCompleteItem;
			BMenuItem*			fJumpToDefinitionItem;
			HiLo::KeyMap		fKeyMap;
			std::map<std::string, BMenuItem*> fCommandItems;
				// The menu items of the bindable commands, by id.
			BMenu*				fSchemeMenu;

			BMenuItem*			fNewFileItem;
			BMenuItem*			fAddFilesItem;
			BMenuItem*			fNewGroupItem;
			BMenuItem*			fNewUnitTestTargetItem;
			BMenuItem*			fRemoveFromProjectItem;
			BMenuItem*			fDeleteGroupItem;
			BMenuItem*			fProjectSettingsItem;

			BFilePanel*			fOpenPanel;
			BFilePanel*			fAddFilesPanel;
			BFilePanel*			fImportPanel;
			BRefFilter*			fImportFilter;
				// Shows directories and build files; the panel does not
				// own it.
			BFilePanel*			fComparePanel;
			BPath				fCompareLeft;
				// The left file File > Compare Files was given.
			BPath				fPatchFile;
				// The patch File > Apply Patch was given.
			BMessenger			fNewProjectWindow;
			BMessenger			fSettingsWindow;
			BMessenger			fSchemeEditorWindow;

			HiLo::Project		fProject;
			BString				fProjectFilePath;
			BString				fInspectorPath;
									// Absolute; the file the Inspector
									// shows.
			bool				fHasProject;
			std::vector<HiLo::SchemeEntry> fSchemes;
				// AvailableSchemes() of fProject, refreshed when the
				// project is opened, closed or saved.
			BString				fActiveScheme;

			BuildRunner*		fBuildRunner;
			Action				fAction;
			HiLo::Scheme		fActionScheme;
				// A copy of the scheme the build, run or debug session
				// acts on.
			bool				fRunAfterBuild;
			bool				fDebugAfterBuild;
			bool				fStopRequested;
			BMessageRunner*		fStopTimer;
			std::vector<HiLo::BuildStep> fBuildSteps;
				// The steps of the build still to run after the current
				// one: the scheme's target after its dependencies.
			std::vector<TestRequest> fTestQueue;
				// The targets still to test after the current one.
			HiLo::Scheme		fTestScheme;
				// The transient scheme of the target being tested.
			std::string			fTestName;
			bool				fTestsRunning;
				// The Tests navigator runs fTestScheme's product.

			BreakpointStore		fBreakpoints;
			std::vector<std::string> fWatches;
				// The open project's watch expressions, in order.
			LanguageServers*	fLanguageServers;

			BuildRunner*		fDebugRunner;
			HiLo::DebugSession fDebugSession;
			bool				fDebugging;
			bool				fDebugStoppedOnce;
			bool				fDebugExecFailed;
			BString				fDebugTargetName;
			BMessageRunner*		fDebugStopTimer;
			BString				fBuildDirectory;
			int32				fErrorCount;
			int32				fWarningCount;

			bool				fChatActionPending;
				// The build, clean or test run in progress was started by
				// the Chat navigator, which is told how it ended.
			Action				fChatAction;
			int32				fChatTestRuns;
			int32				fChatTestExitCode;
				// The first that was not 0, a failed build's among them.
			int32				fChatTestsPassed;
			int32				fChatTestsFailed;
			int32				fChatTestsErrors;
			bool				fChatTestsSummarized;
				// Every run of the chat's test targets had a summary.
			BString				fChatKey;
			BString				fChatKeySource;
			bool				fChatKeyLoaded;
				// fChatKey and fChatKeySource hold the last key found;
				// never logged.
			HiLo::FileStamp fProjectStamp;
				// The project file as it was when HiLo read or wrote it
				// last; a change on disk reloads the project.
			std::map<std::string, std::pair<BString, BString> >
								fChatEndpointKeys;
				// The key and its source of each endpoint found so far, by
				// endpoint id, as fChatKey is kept; never logged.
			BMessageRunner*		fQuickReferenceTimer;
				// Pending while the caret has just moved; the Quick
				// Reference follows it once it rests.
};


#endif	// MAIN_WINDOW_H
