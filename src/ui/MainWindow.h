/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include <string>
#include <vector>

#include "BreakpointStore.h"
#include "BuildPlanner.h"
#include "DebugSession.h"
#include "MarkdownLayout.h"
#include "Project.h"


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


class MainWindow : public BWindow {
public:
								MainWindow(Settings* settings);
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				MenusBeginning();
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

	static	BRect				_InitialFrame(const Settings* settings);

			BMenuBar*			_BuildMenuBar();
			void				_Log(const char* line);
			void				_HandleRef(const entry_ref& ref);
			status_t			_OpenRef(const entry_ref& ref);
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
			void				_SetMarkdownLayout(MarkdownLayout layout);
			void				_ShowHelp();

			void				_OpenProject(const char* path);
			void				_ShowNewProjectWindow();
			bool				_SaveProject();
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
			void				_SelectScheme(const char* name);
			void				_InvokeNavigatorItem(int32 index);
			void				_SelectIssue(int32 index);
			void				_OpenFileAtLine(BMessage* message);
			void				_ReplaceAll(BMessage* message);
			void				_UpdateAnnotations();

			bool				_CheckIdle();
			void				_StartBuild(HaikuCode::BuildAction action,
									bool runAfterBuild,
									bool debugAfterBuild = false);
			bool				_StartSchemeBuild(
									const HaikuCode::Scheme& scheme,
									HaikuCode::BuildAction buildAction,
									Action action);
			void				_StartRun();
			void				_Stop();
			void				_BuildOutput(const char* line);
			void				_BuildFinished(int32 exitCode);
			void				_RunFinished(int32 exitCode);

			std::string			_TestConfigurationName() const;
			void				_SetTestsProject();
			void				_StartTests(BMessage* message);
			void				_StartNextTest();
			void				_StartTestRun();
			void				_TestsFinished(BMessage* message);

			Settings*			fSettings;

			ToolBarView*		fToolBar;
			NavigatorView*		fNavigator;
			EditorAreaView*		fEditor;
			InspectorView*		fInspector;
			DebugAreaView*		fDebugArea;
			BSplitView*			fMainSplit;
			BSplitView*			fCenterSplit;

			BMenuItem*			fCloseProjectItem;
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
			BMenuItem*			fMarkdownEditorOnlyItem;
			BMenuItem*			fMarkdownEditorAndPreviewItem;
			BMenuItem*			fMarkdownPreviewOnlyItem;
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

			HaikuCode::Project	fProject;
			BString				fProjectFilePath;
			BString				fInspectorPath;
									// Absolute; the file the Inspector
									// shows.
			bool				fHasProject;
			BString				fActiveScheme;

			BuildRunner*		fBuildRunner;
			Action				fAction;
			BString				fActionScheme;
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
};


#endif	// MAIN_WINDOW_H
