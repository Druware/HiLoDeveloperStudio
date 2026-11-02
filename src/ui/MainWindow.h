/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <String.h>
#include <Window.h>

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

			BFilePanel*			fOpenPanel;

			HaikuCode::Project	fProject;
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
