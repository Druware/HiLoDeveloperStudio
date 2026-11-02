/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "MainWindow.h"

#include <Application.h>
#include <Catalog.h>
#include <Entry.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Path.h>
#include <Screen.h>
#include <SplitView.h>
#include <new>
#include <string.h>

#include "BuildRunner.h"
#include "DebugAreaView.h"
#include "Diagnostic.h"
#include "DocumentView.h"
#include "EditorAreaView.h"
#include "InspectorView.h"
#include "IssueItem.h"
#include "IssuesNavigatorView.h"
#include "Messages.h"
#include "NavigatorView.h"
#include "ProjectFile.h"
#include "ProjectItem.h"
#include "ProjectNavigatorView.h"
#include "Settings.h"
#include "ToolBarView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


enum {
	kNavigatorPane = 0,
	kCenterPane,
	kInspectorPane
};

enum {
	kEditorPane = 0,
	kDebugAreaPane
};

static const char* const kProjectExtension = ".hcproj";


static BMenuItem*
AddMenuItem(BMenu* menu, const char* label, BMessage* message,
	char shortcut = 0, uint32 modifiers = 0)
{
	BMenuItem* item = new (std::nothrow) BMenuItem(label, message, shortcut,
		modifiers);
	menu->AddItem(item);
	return item;
}


static BMenuItem*
AddMenuItem(BMenu* menu, const char* label, uint32 what, char shortcut = 0,
	uint32 modifiers = 0)
{
	return AddMenuItem(menu, label, new (std::nothrow) BMessage(what),
		shortcut, modifiers);
}


static void
AddDisabledItem(BMenu* menu, const char* label, char shortcut = 0)
{
	BMenuItem* item = new (std::nothrow) BMenuItem(label, NULL, shortcut);
	item->SetEnabled(false);
	menu->AddItem(item);
}


static void
AddDisabledSubmenu(BMenu* menu, BMenu* submenu)
{
	BMenuItem* item = new (std::nothrow) BMenuItem(submenu);
	item->SetEnabled(false);
	menu->AddItem(item);
}


static bool
HasProjectExtension(const char* path)
{
	size_t length = strlen(path);
	size_t extensionLength = strlen(kProjectExtension);
	return length > extensionLength
		&& strcmp(path + length - extensionLength, kProjectExtension) == 0;
}


static BString
NumberText(int32 number)
{
	BString text;
	text << number;
	return text;
}


MainWindow::MainWindow(Settings* settings)
	:
	BWindow(_InitialFrame(settings), B_TRANSLATE_SYSTEM_NAME("HaikuCode"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS
			| B_QUIT_ON_WINDOW_CLOSE),
	fSettings(settings),
	fOpenPanel(NULL),
	fHasProject(false),
	fAction(kNoAction),
	fRunAfterBuild(false),
	fStopRequested(false),
	fStopTimer(NULL),
	fErrorCount(0),
	fWarningCount(0)
{
	BMenuBar* menuBar = _BuildMenuBar();

	fToolBar = new (std::nothrow) ToolBarView();
	fNavigator = new (std::nothrow) NavigatorView();
	fEditor = new (std::nothrow) EditorAreaView();
	fInspector = new (std::nothrow) InspectorView();
	fDebugArea = new (std::nothrow) DebugAreaView();

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar)
		.Add(fToolBar)
		.AddSplit(B_HORIZONTAL, 0)
			.GetSplitView(&fMainSplit)
			.Add(fNavigator, 1.0f)
			.AddSplit(B_VERTICAL, 0, 3.0f)
				.GetSplitView(&fCenterSplit)
				.Add(fEditor, 3.0f)
				.Add(fDebugArea, 1.0f)
				.SetCollapsible(kEditorPane, false)
				.SetCollapsible(kDebugAreaPane, true)
			.End()
			.Add(fInspector, 1.0f)
			.SetCollapsible(kNavigatorPane, true)
			.SetCollapsible(kCenterPane, false)
			.SetCollapsible(kInspectorPane, true)
		.End();

	fMainSplit->SetItemCollapsed(kNavigatorPane,
		!fSettings->NavigatorVisible());
	fMainSplit->SetItemCollapsed(kInspectorPane,
		!fSettings->InspectorVisible());
	fCenterSplit->SetItemCollapsed(kDebugAreaPane,
		!fSettings->DebugAreaVisible());

	fBuildRunner = new (std::nothrow) BuildRunner(BMessenger(this));
}


MainWindow::~MainWindow()
{
	delete fStopTimer;
	delete fBuildRunner;
	delete fOpenPanel;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgOpenProject:
			_ShowOpenPanel();
			break;

		case kMsgOpenRef:
		{
			entry_ref ref;
			for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++)
				_HandleRef(ref);
			break;
		}

		case kMsgCloseProject:
			_CloseProject();
			break;

		case kMsgSave:
			_SaveDocument(fEditor->CurrentDocument());
			break;

		case kMsgSaveAll:
			_SaveAllModified();
			break;

		case kMsgCloseFile:
			_CloseCurrentFile();
			break;

		case kMsgNextTab:
			fEditor->SelectAdjacentDocument(1);
			break;

		case kMsgPreviousTab:
			fEditor->SelectAdjacentDocument(-1);
			break;

		case kMsgDocumentSelected:
			_DocumentSelected();
			break;

		case kMsgDocumentModified:
			fEditor->UpdateTabLabels();
			break;

		case kMsgJumpToSymbol:
		{
			// Normally sent straight to the document by its jump bar.
			DocumentView* document = fEditor->CurrentDocument();
			if (document != NULL)
				PostMessage(message, document);
			break;
		}

		case kMsgBuild:
			_StartBuild(HaikuCode::BuildAction::Build, false);
			break;

		case kMsgRun:
			_StartBuild(HaikuCode::BuildAction::Build, true);
			break;

		case kMsgClean:
			_StartBuild(HaikuCode::BuildAction::Clean, false);
			break;

		case kMsgStop:
			_Stop();
			break;

		case kMsgStopTimeout:
			delete fStopTimer;
			fStopTimer = NULL;
			if (fAction != kNoAction && fStopRequested) {
				fBuildRunner->KillHard();
				_Log(B_TRANSLATE("Process ignored SIGTERM; killed."));
			}
			break;

		case B_SIMPLE_DATA:
		{
			if (!message->HasRef("refs")) {
				BWindow::MessageReceived(message);
				break;
			}
			entry_ref ref;
			for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++)
				_HandleRef(ref);
			break;
		}

		case kMsgBuildOutput:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK)
				_BuildOutput(line);
			break;
		}

		case kMsgBuildFinished:
			_BuildFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgRunFinished:
			_RunFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgSelectScheme:
		{
			const char* name;
			if (message->FindString("name", &name) == B_OK && fHasProject
				&& fProject.FindScheme(name) != NULL) {
				_SelectScheme(name);
			}
			break;
		}

		case kMsgNavigatorItemInvoked:
		{
			int32 index;
			if (message->FindInt32("index", &index) == B_OK)
				_InvokeNavigatorItem(index);
			break;
		}

		case kMsgIssueSelected:
		{
			int32 index;
			if (message->FindInt32("index", &index) == B_OK)
				_SelectIssue(index);
			break;
		}

		case kMsgShowFindBar:
			fEditor->ShowFindBar(NULL);
			break;

		case kMsgHideFindBar:
			fEditor->HideFindBar();
			break;

		case kMsgFindNext:
			fEditor->FindNext();
			break;

		case kMsgFindPrevious:
			fEditor->FindPrevious();
			break;

		case kMsgFindTextChanged:
			fEditor->FindTextChanged();
			break;

		case kMsgUseSelectionForFind:
			fEditor->UseSelectionForFind();
			break;

		case kMsgToggleNavigator:
			_TogglePane(fMainSplit, kNavigatorPane);
			break;

		case kMsgToggleInspector:
			_TogglePane(fMainSplit, kInspectorPane);
			break;

		case kMsgToggleDebugArea:
			_TogglePane(fCenterSplit, kDebugAreaPane);
			break;

		case kMsgShowNavigator:
		{
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				break;
			fMainSplit->SetItemCollapsed(kNavigatorPane, false);
			fNavigator->ShowNavigator(index);
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
MainWindow::MenusBeginning()
{
	BWindow::MenusBeginning();

	fCloseProjectItem->SetEnabled(fHasProject);

	fEditor->UpdateTabLabels();
	DocumentView* document = fEditor->CurrentDocument();
	fSaveItem->SetEnabled(document != NULL && document->IsModified());
	fSaveAllItem->SetEnabled(fEditor->AnyModified());

	const bool hasFile = document != NULL;
	fCloseFileItem->SetEnabled(hasFile);
	fNextTabItem->SetEnabled(hasFile);
	fPreviousTabItem->SetEnabled(hasFile);
	for (int32 i = 0; i < fFindMenu->CountItems(); i++)
		fFindMenu->ItemAt(i)->SetEnabled(hasFile);

	const bool idle = fAction == kNoAction;
	fRunItem->SetEnabled(fHasProject && idle);
	fBuildItem->SetEnabled(fHasProject && idle);
	fCleanItem->SetEnabled(fHasProject && idle);
	fStopItem->SetEnabled(!idle);

	const int32 visibleNavigator = fNavigator->VisibleNavigator();
	for (int32 i = 0; i < fNavigatorsMenu->CountItems(); i++)
		fNavigatorsMenu->ItemAt(i)->SetMarked(i == visibleNavigator);

	fToggleNavigatorItem->SetLabel(
		fMainSplit->IsItemCollapsed(kNavigatorPane)
			? B_TRANSLATE("Show Navigator") : B_TRANSLATE("Hide Navigator"));
	fToggleInspectorItem->SetLabel(
		fMainSplit->IsItemCollapsed(kInspectorPane)
			? B_TRANSLATE("Show Inspector") : B_TRANSLATE("Hide Inspector"));
	fToggleDebugAreaItem->SetLabel(
		fCenterSplit->IsItemCollapsed(kDebugAreaPane)
			? B_TRANSLATE("Show Debug Area")
			: B_TRANSLATE("Hide Debug Area"));
}


bool
MainWindow::QuitRequested()
{
	// Unsaved edits are saved, like Xcode does; if that fails the window
	// stays open so that the console shows why.
	if (!_SaveAllModified())
		return false;

	// The runner's destructor waits for the stopped process.
	if (fAction != kNoAction)
		_Stop();

	// The application saves the settings once all windows have quit.
	fSettings->SetWindowFrame(Frame());
	fSettings->SetNavigatorVisible(
		!fMainSplit->IsItemCollapsed(kNavigatorPane));
	fSettings->SetInspectorVisible(
		!fMainSplit->IsItemCollapsed(kInspectorPane));
	fSettings->SetDebugAreaVisible(
		!fCenterSplit->IsItemCollapsed(kDebugAreaPane));
	return true;
}


/*static*/ BRect
MainWindow::_InitialFrame(const Settings* settings)
{
	BRect frame = settings->WindowFrame();
	BScreen screen;
	if (!frame.IsValid() || !screen.Frame().Contains(frame))
		frame = Settings::DefaultWindowFrame();
	return frame;
}


BMenuBar*
MainWindow::_BuildMenuBar()
{
	BMenuBar* menuBar = new (std::nothrow) BMenuBar("menuBar");

	BMenu* menu = new (std::nothrow) BMenu(B_TRANSLATE("File"));
	AddMenuItem(menu, B_TRANSLATE("New Project" B_UTF8_ELLIPSIS),
		kMsgNewProject)->SetEnabled(false);
	AddMenuItem(menu, B_TRANSLATE("Open" B_UTF8_ELLIPSIS), kMsgOpenProject,
		'O');
	AddDisabledSubmenu(menu,
		new (std::nothrow) BMenu(B_TRANSLATE("Open Recent")));
	fCloseProjectItem = AddMenuItem(menu, B_TRANSLATE("Close Project"),
		kMsgCloseProject);
	menu->AddSeparatorItem();
	fCloseFileItem = AddMenuItem(menu, B_TRANSLATE("Close File"),
		kMsgCloseFile, 'W');
	fSaveItem = AddMenuItem(menu, B_TRANSLATE("Save"), kMsgSave, 'S');
	fSaveAllItem = AddMenuItem(menu, B_TRANSLATE("Save All"), kMsgSaveAll,
		'S', B_SHIFT_KEY);
	menu->AddSeparatorItem();
	AddMenuItem(menu, B_TRANSLATE("Quit"), B_QUIT_REQUESTED, 'Q')
		->SetTarget(be_app);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Edit"));
	AddMenuItem(menu, B_TRANSLATE("Undo"), B_UNDO, 'Z');
	AddMenuItem(menu, B_TRANSLATE("Redo"), B_REDO, 'Z', B_SHIFT_KEY);
	menu->AddSeparatorItem();
	AddMenuItem(menu, B_TRANSLATE("Cut"), B_CUT, 'X');
	AddMenuItem(menu, B_TRANSLATE("Copy"), B_COPY, 'C');
	AddMenuItem(menu, B_TRANSLATE("Paste"), B_PASTE, 'V');
	AddMenuItem(menu, B_TRANSLATE("Select All"), B_SELECT_ALL, 'A');
	// A NULL handler targets the window's preferred handler, which is the
	// focus view.
	menu->SetTargetForItems(BMessenger(NULL, this));
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("View"));
	fNavigatorsMenu = new (std::nothrow) BMenu(B_TRANSLATE("Navigators"));
	const char* navigatorLabels[kNavigatorCount] = {
		B_TRANSLATE("Project"),
		B_TRANSLATE("Find"),
		B_TRANSLATE("Issues")
	};
	for (int32 i = 0; i < kNavigatorCount; i++) {
		BMessage* message = new (std::nothrow) BMessage(kMsgShowNavigator);
		message->AddInt32("index", i);
		AddMenuItem(fNavigatorsMenu, navigatorLabels[i], message,
			(char)('1' + i));
	}
	menu->AddItem(fNavigatorsMenu);
	menu->AddSeparatorItem();
	fToggleNavigatorItem = AddMenuItem(menu, B_TRANSLATE("Hide Navigator"),
		kMsgToggleNavigator, '0');
	fToggleInspectorItem = AddMenuItem(menu, B_TRANSLATE("Hide Inspector"),
		kMsgToggleInspector, '0', B_OPTION_KEY);
	fToggleDebugAreaItem = AddMenuItem(menu, B_TRANSLATE("Hide Debug Area"),
		kMsgToggleDebugArea, 'Y', B_SHIFT_KEY);
	menuBar->AddItem(menu);

	fFindMenu = new (std::nothrow) BMenu(B_TRANSLATE("Find"));
	AddMenuItem(fFindMenu, B_TRANSLATE("Find" B_UTF8_ELLIPSIS),
		kMsgShowFindBar, 'F');
	AddMenuItem(fFindMenu, B_TRANSLATE("Find Next"), kMsgFindNext, 'G');
	AddMenuItem(fFindMenu, B_TRANSLATE("Find Previous"), kMsgFindPrevious,
		'G', B_SHIFT_KEY);
	AddMenuItem(fFindMenu, B_TRANSLATE("Use Selection for Find"),
		kMsgUseSelectionForFind, 'E');
	fFindMenu->AddSeparatorItem();
	AddMenuItem(fFindMenu, B_TRANSLATE("Hide Find Bar"), kMsgHideFindBar);
	menuBar->AddItem(fFindMenu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Navigate"));
	AddDisabledItem(menu, B_TRANSLATE("Jump to Definition"));
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Product"));
	fRunItem = AddMenuItem(menu, B_TRANSLATE("Run"), kMsgRun, 'R');
	fStopItem = AddMenuItem(menu, B_TRANSLATE("Stop"), kMsgStop, '.');
	menu->AddSeparatorItem();
	fBuildItem = AddMenuItem(menu, B_TRANSLATE("Build"), kMsgBuild, 'B');
	fCleanItem = AddMenuItem(menu, B_TRANSLATE("Clean"), kMsgClean, 'K',
		B_SHIFT_KEY);
	menu->AddSeparatorItem();
	fSchemeMenu = new (std::nothrow) BMenu(B_TRANSLATE("Scheme"));
	fSchemeMenu->SetRadioMode(true);
	AddDisabledSubmenu(menu, fSchemeMenu);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Window"));
	BMessage* minimize = new (std::nothrow) BMessage(B_MINIMIZE);
	minimize->AddBool("minimize", true);
	AddMenuItem(menu, B_TRANSLATE("Minimize"), minimize, 'M');
	AddMenuItem(menu, B_TRANSLATE("Zoom"), B_ZOOM);
	menu->AddSeparatorItem();
	fNextTabItem = AddMenuItem(menu, B_TRANSLATE("Next Tab"), kMsgNextTab,
		']', B_SHIFT_KEY);
	fPreviousTabItem = AddMenuItem(menu, B_TRANSLATE("Previous Tab"),
		kMsgPreviousTab, '[', B_SHIFT_KEY);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Help"));
	AddDisabledItem(menu, B_TRANSLATE("HaikuCode Help"));
	AddMenuItem(menu, B_TRANSLATE("About HaikuCode"), B_ABOUT_REQUESTED)
		->SetTarget(be_app);
	menuBar->AddItem(menu);

	return menuBar;
}


void
MainWindow::_Log(const char* line)
{
	fDebugArea->AppendLine(line);
}


void
MainWindow::_HandleRef(const entry_ref& ref)
{
	BPath path(&ref);
	if (path.InitCheck() == B_OK && HasProjectExtension(path.Path()))
		_OpenProject(path.Path());
	else
		_OpenRef(ref);
}


status_t
MainWindow::_OpenRef(const entry_ref& ref)
{
	status_t status = fEditor->OpenFile(ref);
	if (status == B_OK) {
		fInspector->SetFile(ref);
		_UpdateAnnotations();
		return B_OK;
	}

	BPath path(&ref);
	BString line(B_TRANSLATE("Could not open \"%path%\": %error%"));
	line.ReplaceFirst("%path%",
		path.InitCheck() == B_OK ? path.Path() : ref.name);
	line.ReplaceFirst("%error%", strerror(status));
	_Log(line.String());
	return status;
}


status_t
MainWindow::_SaveDocument(DocumentView* document)
{
	if (document == NULL)
		return B_NO_INIT;

	status_t status = document->Save();
	fEditor->UpdateTabLabels();
	if (status == B_OK)
		return B_OK;

	BString line(B_TRANSLATE("Could not save \"%path%\": %error%"));
	const char* path = document->CurrentPath();
	line.ReplaceFirst("%path%", path != NULL ? path : "");
	line.ReplaceFirst("%error%", strerror(status));
	_Log(line.String());
	return status;
}


// Saves every modified document; returns false if any of them failed, after
// trying all of them.
bool
MainWindow::_SaveAllModified()
{
	bool saved = true;
	for (int32 i = 0; i < fEditor->CountDocuments(); i++) {
		DocumentView* document = fEditor->DocumentAt(i);
		if (document->IsModified() && _SaveDocument(document) != B_OK)
			saved = false;
	}
	return saved;
}


// Unsaved edits are saved first; the tab stays open if that fails.
void
MainWindow::_CloseCurrentFile()
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document == NULL)
		return;
	if (document->IsModified() && _SaveDocument(document) != B_OK)
		return;

	fEditor->CloseDocument(document);
	if (fEditor->CurrentDocument() == NULL)
		fInspector->Clear();
}


// The Inspector and the annotations follow the current document.
void
MainWindow::_DocumentSelected()
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document != NULL)
		fInspector->SetFile(document->Ref());
	else
		fInspector->Clear();
}


void
MainWindow::_ShowOpenPanel()
{
	if (fOpenPanel == NULL) {
		BMessenger target(this);
		BMessage message(kMsgOpenRef);
		fOpenPanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL, &target,
			NULL, B_FILE_NODE, true, &message);
		if (fOpenPanel == NULL) {
			_Log(B_TRANSLATE("Could not create the open panel."));
			return;
		}
	}
	fOpenPanel->Show();
}


void
MainWindow::_TogglePane(BSplitView* splitView, int32 index)
{
	splitView->SetItemCollapsed(index, !splitView->IsItemCollapsed(index));
}


void
MainWindow::_OpenProject(const char* path)
{
	HaikuCode::Project project;
	std::string error;
	if (!HaikuCode::ProjectFile::Load(path, project, error)) {
		BString line(B_TRANSLATE("Could not open project \"%path%\": "
			"%error%"));
		line.ReplaceFirst("%path%", path);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(B_TRANSLATE("Ready"));
		return;
	}

	if (fHasProject)
		_CloseProject();

	fProject = project;
	fHasProject = true;

	BString title(B_TRANSLATE("%name% \xE2\x80\x93 HaikuCode"));
	title.ReplaceFirst("%name%", fProject.name.c_str());
	SetTitle(title.String());

	fNavigator->ProjectNavigator()->SetProject(fProject);
	_SetSchemes();
	fSettings->SetLastProject(path);
	fToolBar->SetActivity(B_TRANSLATE("Ready"));
}


void
MainWindow::_CloseProject()
{
	if (!fHasProject)
		return;

	if (fAction != kNoAction)
		_Stop();

	fProject = HaikuCode::Project();
	fHasProject = false;
	fActiveScheme = "";

	fNavigator->ProjectNavigator()->Clear();
	fNavigator->IssuesNavigator()->Clear();
	fEditor->ClearAnnotations();
	// Documents whose edits cannot be saved stay open.
	for (int32 i = fEditor->CountDocuments() - 1; i >= 0; i--) {
		DocumentView* document = fEditor->DocumentAt(i);
		if (!document->IsModified() || _SaveDocument(document) == B_OK)
			fEditor->CloseDocument(document);
	}
	if (fEditor->CurrentDocument() == NULL)
		fInspector->Clear();
	fErrorCount = 0;
	fWarningCount = 0;
	_SetSchemes();
	SetTitle(B_TRANSLATE_SYSTEM_NAME("HaikuCode"));
}


// Fills the toolbar pop-up and the Product > Scheme menu from the project
// and selects the remembered scheme, or the first one.
void
MainWindow::_SetSchemes()
{
	std::vector<std::string> names;
	for (const HaikuCode::Scheme& scheme : fProject.schemes)
		names.push_back(scheme.name);
	fToolBar->SetSchemes(names);

	for (int32 i = fSchemeMenu->CountItems() - 1; i >= 0; i--)
		delete fSchemeMenu->RemoveItem(i);
	for (const std::string& name : names) {
		BMessage* message = new (std::nothrow) BMessage(kMsgSelectScheme);
		if (message != NULL)
			message->AddString("name", name.c_str());
		fSchemeMenu->AddItem(new (std::nothrow) BMenuItem(name.c_str(),
			message));
	}
	fSchemeMenu->SetTargetForItems(this);
	fSchemeMenu->Superitem()->SetEnabled(!names.empty());

	fActiveScheme = "";
	if (fProject.FindScheme(fSettings->LastScheme()) != NULL)
		_SelectScheme(fSettings->LastScheme());
	else if (!names.empty())
		_SelectScheme(names.front().c_str());
}


void
MainWindow::_SelectScheme(const char* name)
{
	// Copied first: name may point into the settings being replaced below.
	fActiveScheme = name;
	fToolBar->SetActiveScheme(fActiveScheme.String());
	BMenuItem* item = fSchemeMenu->FindItem(fActiveScheme.String());
	if (item != NULL)
		item->SetMarked(true);
	fSettings->SetLastScheme(fActiveScheme.String());
}


void
MainWindow::_InvokeNavigatorItem(int32 index)
{
	ProjectNavigatorView* navigator = fNavigator->ProjectNavigator();
	ProjectItem* item = navigator->ItemAt(index);
	if (item == NULL)
		return;

	if (item->IsGroup()) {
		navigator->ToggleExpanded(item);
		return;
	}

	BPath path(fProject.directory.c_str(), item->RelativePath());
	entry_ref ref;
	status_t status = path.InitCheck();
	if (status == B_OK)
		status = get_ref_for_path(path.Path(), &ref);
	if (status == B_OK) {
		_OpenRef(ref);
		return;
	}

	BString line(B_TRANSLATE("Could not open \"%path%\": %error%"));
	line.ReplaceFirst("%path%", item->RelativePath());
	line.ReplaceFirst("%error%", strerror(status));
	_Log(line.String());
}


void
MainWindow::_SelectIssue(int32 index)
{
	if (index < 0)
		return;

	IssueItem* item = fNavigator->IssuesNavigator()->IssueAt(index);
	if (item == NULL)
		return;

	const char* currentPath = fEditor->CurrentPath();
	if (currentPath == NULL || strcmp(currentPath, item->Path()) != 0) {
		entry_ref ref;
		status_t status = get_ref_for_path(item->Path(), &ref);
		if (status != B_OK) {
			BString line(B_TRANSLATE("Could not open \"%path%\": %error%"));
			line.ReplaceFirst("%path%", item->Path());
			line.ReplaceFirst("%error%", strerror(status));
			_Log(line.String());
			return;
		}
		if (_OpenRef(ref) != B_OK)
			return;
	}

	fEditor->GoToLine(item->Line());
}


// Shows the issues of each open document as inline annotations.
void
MainWindow::_UpdateAnnotations()
{
	IssuesNavigatorView* issues = fNavigator->IssuesNavigator();
	for (int32 d = 0; d < fEditor->CountDocuments(); d++) {
		DocumentView* document = fEditor->DocumentAt(d);
		const char* path = document->CurrentPath();
		if (path == NULL)
			continue;

		std::vector<SourceTextView::Annotation> annotations;
		for (int32 i = 0; i < issues->CountIssues(); i++) {
			IssueItem* issue = issues->IssueAt(i);
			if (issue == NULL || issue->Line() < 1
				|| strcmp(issue->Path(), path) != 0) {
				continue;
			}

			SourceTextView::Annotation annotation;
			annotation.line = issue->Line() - 1;
			annotation.severity = issue->Severity();
			annotation.message = issue->Message();
			annotations.push_back(annotation);
		}
		document->SetAnnotations(annotations);
	}
}


void
MainWindow::_StartBuild(HaikuCode::BuildAction action, bool runAfterBuild)
{
	if (!fHasProject) {
		_Log(B_TRANSLATE("No project is open."));
		return;
	}
	if (fAction != kNoAction) {
		_Log(B_TRANSLATE("Another action is still running."));
		return;
	}

	const HaikuCode::Scheme* scheme
		= fProject.FindScheme(fActiveScheme.String());
	if (scheme == NULL) {
		_Log(B_TRANSLATE("No scheme is selected."));
		return;
	}

	const bool build = action == HaikuCode::BuildAction::Build;
	const char* failedActivity = build
		? B_TRANSLATE("Build Failed") : B_TRANSLATE("Clean Failed");
	const char* failedLine = build
		? B_TRANSLATE("Build failed: %error%")
		: B_TRANSLATE("Clean failed: %error%");

	if (build && !_SaveAllModified()) {
		fToolBar->SetActivity(failedActivity);
		return;
	}

	HaikuCode::BuildPlanner planner;
	std::string error;
	status_t status = B_NO_MEMORY;
	if (fBuildRunner == NULL)
		error = strerror(status);
	else if (planner.Prepare(fProject, *scheme, error))
		status = B_OK;
	else
		status = B_ERROR;

	const HaikuCode::Target* target = fProject.FindTarget(scheme->targetName);
	const HaikuCode::Configuration* configuration
		= fProject.FindConfiguration(scheme->configurationName);
	if (status == B_OK) {
		// Prepare() has checked that both exist.
		fBuildDirectory = HaikuCode::BuildPlanner::BuildDirectory(fProject,
			*target, *configuration).c_str();

		if (build) {
			fNavigator->IssuesNavigator()->Clear();
			fEditor->ClearAnnotations();
			fErrorCount = 0;
			fWarningCount = 0;
		}

		status = fBuildRunner->Start(planner.MakeCommand(fProject, *scheme,
			action), kMsgBuildFinished, error);
	}

	if (status != B_OK) {
		BString line(failedLine);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(failedActivity);
		return;
	}

	fAction = build ? kBuildAction : kCleanAction;
	fActionScheme = scheme->name.c_str();
	fRunAfterBuild = runAfterBuild;
	fStopRequested = false;

	BString activity;
	if (build) {
		BString line(B_TRANSLATE("Building %target% (%configuration%)"
			B_UTF8_ELLIPSIS));
		line.ReplaceFirst("%target%", target->name.c_str());
		line.ReplaceFirst("%configuration%", configuration->name.c_str());
		_Log(line.String());

		activity = B_TRANSLATE("Building %target%: %configuration%");
		activity.ReplaceFirst("%configuration%", configuration->name.c_str());
	} else
		activity = B_TRANSLATE("Cleaning %target%");
	activity.ReplaceFirst("%target%", target->name.c_str());
	fToolBar->SetActivity(activity.String());
}


// Runs the product of the scheme that was just built.
void
MainWindow::_StartRun()
{
	const HaikuCode::Scheme* scheme
		= fProject.FindScheme(fActionScheme.String());
	if (scheme == NULL)
		return;

	HaikuCode::BuildPlanner planner;
	HaikuCode::Command command = planner.RunCommand(fProject, *scheme);
	BString productPath = command.arguments.empty()
		? "" : command.arguments.front().c_str();

	std::string error;
	status_t status = fBuildRunner->Start(command, kMsgRunFinished, error);
	if (status != B_OK) {
		BString line(B_TRANSLATE("Could not run \"%path%\": %error%"));
		line.ReplaceFirst("%path%", productPath);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(B_TRANSLATE("Ready"));
		return;
	}

	fAction = kRunAction;
	fStopRequested = false;

	BString line(B_TRANSLATE("Running %path%" B_UTF8_ELLIPSIS));
	line.ReplaceFirst("%path%", productPath);
	_Log(line.String());

	BString activity(B_TRANSLATE("Running %target%"));
	activity.ReplaceFirst("%target%", scheme->targetName.c_str());
	fToolBar->SetActivity(activity.String());
}


void
MainWindow::_Stop()
{
	if (fAction == kNoAction)
		return;

	fStopRequested = true;
	fRunAfterBuild = false;
	fBuildRunner->Stop();

	// Escalates to SIGKILL if the process is still there after a grace
	// period.
	delete fStopTimer;
	BMessage timeout(kMsgStopTimeout);
	fStopTimer = new (std::nothrow) BMessageRunner(BMessenger(this),
		&timeout, 3000000, 1);
}


void
MainWindow::_BuildOutput(const char* line)
{
	_Log(line);
	if (fAction != kBuildAction || fStopRequested)
		return;

	HaikuCode::DiagnosticParser parser;
	HaikuCode::Diagnostic diagnostic;
	if (!parser.ParseLine(line, diagnostic))
		return;

	// make runs in the build directory, so relative paths start there.
	BString file = diagnostic.file.c_str();
	if (!file.StartsWith("/")) {
		BPath path(fBuildDirectory.String(), file.String());
		if (path.InitCheck() == B_OK)
			file = path.Path();
	}

	if (diagnostic.severity == HaikuCode::Severity::Error)
		fErrorCount++;
	else if (diagnostic.severity == HaikuCode::Severity::Warning)
		fWarningCount++;

	fNavigator->IssuesNavigator()->AddIssue(new (std::nothrow) IssueItem(
		file.String(), diagnostic.line, diagnostic.column,
		diagnostic.severity, diagnostic.message.c_str()));
}


void
MainWindow::_BuildFinished(int32 exitCode)
{
	delete fStopTimer;
	fStopTimer = NULL;
	const Action action = fAction;
	fAction = kNoAction;
	if (action == kBuildAction)
		_UpdateAnnotations();

	if (fStopRequested) {
		_Log(B_TRANSLATE("Stopped."));
		fToolBar->SetActivity(B_TRANSLATE("Stopped"));
		return;
	}

	if (action == kCleanAction) {
		if (exitCode == 0) {
			_Log(B_TRANSLATE("Clean finished."));
			fToolBar->SetActivity(B_TRANSLATE("Ready"));
		} else {
			BString line(B_TRANSLATE("Clean failed with exit code %code%."));
			line.ReplaceFirst("%code%", NumberText(exitCode).String());
			_Log(line.String());
			fToolBar->SetActivity(B_TRANSLATE("Clean Failed"));
		}
		return;
	}

	if (exitCode == 0) {
		_Log(B_TRANSLATE("Build succeeded."));
		fToolBar->SetActivity(B_TRANSLATE("Build Succeeded"));
		if (fRunAfterBuild)
			_StartRun();
		return;
	}

	BString line(B_TRANSLATE("Build failed (%errors% errors, %warnings% "
		"warnings)."));
	line.ReplaceFirst("%errors%", NumberText(fErrorCount).String());
	line.ReplaceFirst("%warnings%", NumberText(fWarningCount).String());
	_Log(line.String());

	BString activity(B_TRANSLATE("Build Failed (%errors% errors)"));
	activity.ReplaceFirst("%errors%", NumberText(fErrorCount).String());
	fToolBar->SetActivity(activity.String());

	fMainSplit->SetItemCollapsed(kNavigatorPane, false);
	fNavigator->ShowNavigator(kIssuesNavigator);
}


void
MainWindow::_RunFinished(int32 exitCode)
{
	delete fStopTimer;
	fStopTimer = NULL;
	fAction = kNoAction;

	if (fStopRequested) {
		_Log(B_TRANSLATE("Stopped."));
		fToolBar->SetActivity(B_TRANSLATE("Stopped"));
		return;
	}

	const HaikuCode::Scheme* scheme
		= fProject.FindScheme(fActionScheme.String());
	const HaikuCode::Target* target = scheme != NULL
		? fProject.FindTarget(scheme->targetName) : NULL;

	BString line(B_TRANSLATE("%product% exited with code %code%."));
	line.ReplaceFirst("%product%",
		target != NULL ? target->ProductName().c_str() : "");
	line.ReplaceFirst("%code%", NumberText(exitCode).String());
	_Log(line.String());
	fToolBar->SetActivity(B_TRANSLATE("Ready"));
}
