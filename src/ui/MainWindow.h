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

#include "BuildPlanner.h"
#include "Project.h"


struct entry_ref;
class BFilePanel;
class BMenu;
class BMenuBar;
class BMenuItem;
class BMessageRunner;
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
				kRunAction
			};

	static	BRect				_InitialFrame(const Settings* settings);

			BMenuBar*			_BuildMenuBar();
			void				_Log(const char* line);
			void				_HandleRef(const entry_ref& ref);
			status_t			_OpenRef(const entry_ref& ref);
			status_t			_SaveDocument(DocumentView* document);
			bool				_SaveAllModified();
			void				_CloseCurrentFile();
			void				_DocumentSelected();
			void				_ShowOpenPanel();
			void				_TogglePane(BSplitView* splitView,
									int32 index);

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
			void				_ShowAddFilesPanel();
			void				_AddFiles(BMessage* message);
			void				_RemoveSelectedFile();
			void				_DeleteSelectedGroup();
			void				_ToggleTargetMembership(BMessage* message);
			void				_NavigatorSelectionChanged();
			void				_ShowInspectorFile(const char* path);
			void				_ShowProjectEditor();
			void				_ApplyBuildSetting(BMessage* message);
			void				_CloseProject();
			void				_SetSchemes();
			void				_SelectScheme(const char* name);
			void				_InvokeNavigatorItem(int32 index);
			void				_SelectIssue(int32 index);
			void				_UpdateAnnotations();

			void				_StartBuild(HaikuCode::BuildAction action,
									bool runAfterBuild);
			void				_StartRun();
			void				_Stop();
			void				_BuildOutput(const char* line);
			void				_BuildFinished(int32 exitCode);
			void				_RunFinished(int32 exitCode);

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
			BMenu*				fNavigatorsMenu;
			BMenuItem*			fToggleNavigatorItem;
			BMenuItem*			fToggleInspectorItem;
			BMenuItem*			fToggleDebugAreaItem;
			BMenuItem*			fRunItem;
			BMenuItem*			fStopItem;
			BMenuItem*			fBuildItem;
			BMenuItem*			fCleanItem;
			BMenu*				fSchemeMenu;

			BMenuItem*			fNewFileItem;
			BMenuItem*			fAddFilesItem;
			BMenuItem*			fNewGroupItem;
			BMenuItem*			fRemoveFromProjectItem;
			BMenuItem*			fDeleteGroupItem;
			BMenuItem*			fProjectSettingsItem;

			BFilePanel*			fOpenPanel;
			BFilePanel*			fAddFilesPanel;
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
			bool				fStopRequested;
			BMessageRunner*		fStopTimer;
			BString				fBuildDirectory;
			int32				fErrorCount;
			int32				fWarningCount;
};


#endif	// MAIN_WINDOW_H
