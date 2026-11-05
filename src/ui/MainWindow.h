/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Messenger.h>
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
#include "MarkdownLayout.h"
#include "Project.h"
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
class InspectorView;
class NavigatorView;
class Settings;
class ToolBarView;


class MainWindow : public BWindow, private ChatHost {
public:
								MainWindow(Settings* settings);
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
	virtual	std::vector<HaikuCode::SearchMatch> SearchProject(
									const std::string& query,
									bool matchCase);
	virtual	std::vector<HaikuCode::Diagnostic> BuildIssues();
	virtual	BString				ConsoleText();
	virtual	bool				StartChatBuild(const std::string& action,
									std::string& error);
	virtual	bool				StartChatTests(std::string& error);
	virtual	void				StopChatAction();
	virtual	bool				ApplyChange(
									const HaikuCode::ChangeProposal&
										proposal,
									std::string& error);
	virtual	bool				ChatApiKey(const std::string& endpointId,
									BString& key, BString& source);
	virtual	BString				ChatModel();
	virtual	std::string			ChatEndpointId();
	virtual	bool				FindChatEndpoint(const std::string& id,
									HaikuCode::ChatEndpoint& endpoint);
	virtual	HaikuCode::ChatMode	ChatMode();
	virtual	void				SetChatMode(HaikuCode::ChatMode mode);
	virtual	BString				ChatRequestDirectory();
	virtual	void				Log(const char* line);

	static	BRect				_InitialFrame(const Settings* settings);

			BMenuBar*			_BuildMenuBar();
			void				_Log(const char* line);
			void				_HandleRef(const entry_ref& ref);
			status_t			_OpenRef(const entry_ref& ref,
									bool readOnly = false);
			status_t			_SaveDocument(DocumentView* document);
			bool				_SaveAllModified();
			void				_CloseCurrentFile();
			void				_CloseTab(int32 index);
			void				_DocumentSelected();
			void				_ShowOpenPanel();
			void				_ShowImportPanel();
			void				_ImportBuildFile(const entry_ref& ref);
			void				_ShowAlert(const char* text);
			void				_TogglePane(BSplitView* splitView,
									int32 index);
			void				_UpdatePaneButtons();
			void				_SetPaneLayout(MarkdownLayout layout);
			void				_ShowHelp();

			void				_OpenProject(const char* path);
			void				_AddRecentPath(const char* path);
			void				_UpdateRecentMenu();
			void				_ShowNewProjectWindow();
			bool				_SaveProject();
			status_t			_ReadProjectStamp(
									HaikuCode::FileStamp& stamp) const;
			void				_CheckProjectFile();
			bool				_ConfirmProjectOverwrite();
			void				_ReloadProject();
			void				_RefreshProjectTree();
			const HaikuCode::Group* _FindGroup(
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
			void				_ShowBreakpoints();
			void				_RefreshBreakpoints();
			void				_SelectBreakpoint(int32 index);
			void				_ConsoleInput(const char* text);

			void				_StartDebugging();
			void				_SendDebugCommand(const std::string& command);
			void				_DebugOutput(const char* line);
			void				_HandleDebugEvent(
									const HaikuCode::DebugEvent& event);
			void				_DebugFinished(int32 exitCode);
			void				_StopDebugging();
			void				_SelectDebugFrame(int32 index);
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
			bool				_ActiveScheme(HaikuCode::Scheme& scheme,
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

			bool				_CanStartAction(BString& reason) const;
			bool				_CheckIdle();
			void				_StartBuild(HaikuCode::BuildAction action,
									bool runAfterBuild,
									bool debugAfterBuild = false);
			bool				_StartSchemeBuild(
									const HaikuCode::Scheme& scheme,
									HaikuCode::SchemeAction schemeAction,
									HaikuCode::BuildAction buildAction,
									Action action);
			void				_StartRun();
			bool				_CheckLaunchable(
									const HaikuCode::Target& target);
			void				_Stop();
			void				_UpdateStopButton();
			void				_BuildOutput(const char* line);
			void				_BuildFinished(int32 exitCode);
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
									const HaikuCode::ChangeProposal&
										proposal,
									std::string& error);
			bool				_ApplyChangeOnDisk(const std::string& path,
									const HaikuCode::ChangeProposal&
										proposal,
									std::string& error);
			void				_ChatActionFinished(Action action,
									int32 exitCode);
			void				_ChatTestsFinished(BMessage* message);
			void				_ChatTestsDone();
			void				_ShowChatSettingsWindow();
			void				_ChatSettingsChanged(BMessage* message);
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
			BMessenger			fNewProjectWindow;
			BMessenger			fChatSettingsWindow;
			BMessenger			fSchemeEditorWindow;

			HaikuCode::Project	fProject;
			BString				fProjectFilePath;
			BString				fInspectorPath;
									// Absolute; the file the Inspector
									// shows.
			bool				fHasProject;
			std::vector<HaikuCode::SchemeEntry> fSchemes;
				// AvailableSchemes() of fProject, refreshed when the
				// project is opened, closed or saved.
			BString				fActiveScheme;

			BuildRunner*		fBuildRunner;
			Action				fAction;
			HaikuCode::Scheme	fActionScheme;
				// A copy of the scheme the build, run or debug session
				// acts on.
			bool				fRunAfterBuild;
			bool				fDebugAfterBuild;
			bool				fStopRequested;
			BMessageRunner*		fStopTimer;
			std::vector<TestRequest> fTestQueue;
				// The targets still to test after the current one.
			HaikuCode::Scheme	fTestScheme;
				// The transient scheme of the target being tested.
			std::string			fTestName;
			bool				fTestsRunning;
				// The Tests navigator runs fTestScheme's product.

			BreakpointStore		fBreakpoints;

			BuildRunner*		fDebugRunner;
			HaikuCode::DebugSession fDebugSession;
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
			HaikuCode::FileStamp fProjectStamp;
				// The project file as it was when HaikuCode read or wrote it
				// last; a change on disk reloads the project.
			std::map<std::string, std::pair<BString, BString> >
								fChatEndpointKeys;
				// The key and its source of each endpoint found so far, by
				// endpoint id, as fChatKey is kept; never logged.
};


#endif	// MAIN_WINDOW_H
