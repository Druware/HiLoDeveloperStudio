/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "MainWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Catalog.h>
#include <Clipboard.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <Invoker.h>
#include <Layout.h>
#include <LayoutBuilder.h>
#include <LayoutItem.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <MimeType.h>
#include <PopUpMenu.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Path.h>
#include <Roster.h>
#include <Screen.h>
#include <SplitView.h>
#include <new>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "ApiKeyStore.h"
#include "AtomicFile.h"
#include "BreakpointItem.h"
#include "BreakpointsNavigatorView.h"
#include "BuildRunner.h"
#include "CompareCommands.h"
#include "CompareEditorView.h"
#include "DebugAreaView.h"
#include "DebugNavigatorView.h"
#include "Diagnostic.h"
#include "DocumentView.h"
#include "EditorPlugin.h"
#include "EditorAreaView.h"
#include "FindNavigatorView.h"
#include "HelpPaths.h"
#include "InspectorView.h"
#include "IssueItem.h"
#include "IssuesNavigatorView.h"
#include "LanguageServers.h"
#include "Messages.h"
#include "NamePromptWindow.h"
#include "NavigatorView.h"
#include "NewProjectWindow.h"
#include "PaneSplitView.h"
#include "PluralText.h"
#include "ProjectEdit.h"
#include "ProjectEditorView.h"
#include "ProjectFile.h"
#include "ProjectImport.h"
#include "ProjectItem.h"
#include "ProjectNavigatorView.h"
#include "ProjectSearch.h"
#include "ProjectTemplates.h"
#include "RecentPaths.h"
#include "SchemeEdit.h"
#include "SchemeEditorWindow.h"
#include "SchemeMenu.h"
#include "KeyBindingsView.h"
#include "Settings.h"
#include "SettingsWindow.h"
#include "SourceControlNavigatorView.h"
#include "SourceTextView.h"
#include "SymbolsNavigatorView.h"
#include "SyntaxTheme.h"
#include "TestsNavigatorView.h"
#include "TextDiff.h"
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

// The largest file the chat reads.
static const off_t kMaxChatFileBytes = 16 * 1024 * 1024;

// The bytes the Debug inspector's memory pane shows.
static const int32 kDebugMemoryBytes = 256;


static BMenuItem*
AddMenuItem(BMenu* menu, const char* label, BMessage* message,
	char shortcut = 0, uint32 modifiers = 0)
{
	BMenuItem* item = new (std::nothrow) BMenuItem(label, message, shortcut,
		modifiers);
	menu->AddItem(item);
	return item;
}


// The field of a menu item's message that names its command
// (HiLo::KeyCommands()), whose shortcut the key bindings give.
static const char* const kCommandField = "hilo:command";


static BMenuItem*
AddCommandItem(BMenu* menu, const char* command, const char* label,
	BMessage* message)
{
	if (message != NULL)
		message->AddString(kCommandField, command);
	return AddMenuItem(menu, label, message);
}


static BMenuItem*
AddCommandItem(BMenu* menu, const char* command, const char* label,
	uint32 what)
{
	return AddCommandItem(menu, command, label,
		new (std::nothrow) BMessage(what));
}


// The items of the menu and its submenus that have a command.
static void
CollectCommandItems(BMenu* menu, std::map<std::string, BMenuItem*>& items)
{
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		if (item->Submenu() != NULL) {
			CollectCommandItems(item->Submenu(), items);
			continue;
		}
		const char* command;
		if (item->Message() != NULL
			&& item->Message()->FindString(kCommandField, &command) == B_OK)
			items[command] = item;
	}
}


// The commands for the Key Bindings settings, grouped by menu ("View >
// Navigators" for a submenu), in the menus' order.
static void
CollectCommandLabels(BMenu* menu, const BString& group,
	std::vector<KeyCommandLabel>& labels)
{
	if (menu == NULL)
		return;
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		if (item->Submenu() != NULL) {
			BString subgroup(group);
			if (!subgroup.IsEmpty())
				subgroup << " > ";
			subgroup << item->Label();
			CollectCommandLabels(item->Submenu(), subgroup, labels);
			continue;
		}
		const char* command;
		if (item->Message() == NULL
			|| item->Message()->FindString(kCommandField, &command) != B_OK)
			continue;
		KeyCommandLabel label;
		label.id = command;
		label.group = group;
		label.label = item->Label();
		labels.push_back(label);
	}
}


static void
AddDisabledSubmenu(BMenu* menu, BMenu* submenu)
{
	BMenuItem* item = new (std::nothrow) BMenuItem(submenu);
	item->SetEnabled(false);
	menu->AddItem(item);
}


// The whole file, for the chat.
static status_t
ReadFileText(const char* path, std::string& text)
{
	text.clear();
	BFile file(path, B_READ_ONLY);
	status_t status = file.InitCheck();
	off_t size = 0;
	if (status == B_OK)
		status = file.GetSize(&size);
	if (status == B_OK && size > kMaxChatFileBytes)
		status = B_FILE_TOO_LARGE;
	if (status != B_OK || size == 0)
		return status;

	text.resize(size);
	ssize_t bytesRead = file.Read(&text[0], size);
	if (bytesRead < 0)
		status = bytesRead;
	else if (bytesRead != size)
		status = B_IO_ERROR;
	if (status != B_OK)
		text.clear();
	return status;
}


// Gives an opened project file the project file type when it has no type or
// the generic one that the registrar gave it before the type was installed,
// so that Tracker shows its icon; any other type is left alone.
static void
SetProjectFileType(const char* path)
{
	if (!BMimeType(HiLo::kProjectFileMimeType).IsInstalled())
		return;

	BNode node(path);
	BNodeInfo info(&node);
	if (info.InitCheck() != B_OK)
		return;

	char type[B_MIME_TYPE_LENGTH];
	if (info.GetType(type) != B_OK)
		type[0] = '\0';
	if (!HiLo::ProjectFile::ShouldSetType(type))
		return;

	status_t status = info.SetType(HiLo::kProjectFileMimeType);
	if (status != B_OK) {
		fprintf(stderr, "HiLo: could not set the type of %s: %s\n",
			path, strerror(status));
	}
}


// The file's own type, or the type the registrar guesses from its name and
// contents when it has none or only the generic one.
static BString
FileType(const char* path)
{
	BNode node(path);
	BNodeInfo info(&node);
	char type[B_MIME_TYPE_LENGTH];
	if (info.InitCheck() == B_OK && info.GetType(type) == B_OK
		&& type[0] != '\0'
		&& strcasecmp(type, B_FILE_MIME_TYPE) != 0) {
		return type;
	}

	BMimeType guess;
	if (BMimeType::GuessMimeType(path, &guess) == B_OK)
		return guess.Type();
	return "";
}


// The import panel shows directories, so that the user can browse, and the
// files that the importer understands.
class BuildFileFilter : public BRefFilter {
public:
	virtual	bool				Filter(const entry_ref* ref, BNode* node,
									struct stat_beos* stat,
									const char* mimeType);
};


bool
BuildFileFilter::Filter(const entry_ref* ref, BNode* node,
	struct stat_beos* /*stat*/, const char* /*mimeType*/)
{
	if (node->IsDirectory())
		return true;
	if (node->IsSymLink() && BEntry(ref, true).IsDirectory())
		return true;
	return HiLo::ImportKindForFileName(ref->name)
		!= HiLo::ImportKind::Unknown;
}


// The tool bar's activity text while nothing runs.
static const char*
ReadyText()
{
	return B_TRANSLATE_COMMENT("Ready", "Activity status: nothing is running");
}


static BString
NumberText(int32 number)
{
	BString text;
	text << number;
	return text;
}


// BSplitView::IsItemCollapsed() answers from the last layout pass, so right
// after SetItemCollapsed() it still reports the old state; the layout item
// is shown or hidden at once.
static bool
IsPaneVisible(BSplitView* splitView, int32 index)
{
	BLayoutItem* item = splitView->GetLayout()->ItemAt(index);
	return item != NULL && item->IsVisible();
}


// Not B_QUIT_ON_WINDOW_CLOSE: the application quits when the last project
// window closes (kMsgWindowClosed).
MainWindow::MainWindow(Settings* settings, int32 windowIndex)
	:
	BWindow(_InitialFrame(settings, windowIndex),
		B_TRANSLATE_SYSTEM_NAME("HiLo"), B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fSettings(settings),
	fOpenPanel(NULL),
	fAddFilesPanel(NULL),
	fImportPanel(NULL),
	fImportFilter(NULL),
	fComparePanel(NULL),
	fHasProject(false),
	fAction(kNoAction),
	fRunAfterBuild(false),
	fDebugAfterBuild(false),
	fStopRequested(false),
	fStopTimer(NULL),
	fTestsRunning(false),
	fLanguageServers(NULL),
	fDebugRunner(NULL),
	fDebugging(false),
	fDebugStoppedOnce(false),
	fDebugExecFailed(false),
	fDebugStopTimer(NULL),
	fErrorCount(0),
	fWarningCount(0),
	fChatActionPending(false),
	fChatAction(kNoAction),
	fChatTestRuns(0),
	fChatTestExitCode(0),
	fChatTestsPassed(0),
	fChatTestsFailed(0),
	fChatTestsErrors(0),
	fChatTestsSummarized(true),
	fChatKeyLoaded(false),
	fQuickReferenceTimer(NULL)
{
	// For the whole application; every window sets the same ones.
	SyntaxTheme::SetEditorPreferences(fSettings->EditorPreferences());

	BMenuBar* menuBar = _BuildMenuBar();
	// Function keys are no menu shortcuts.
	AddCommonFilter(new (std::nothrow) BMessageFilter(B_KEY_DOWN,
		&MainWindow::_FunctionKeyFilter));

	fToolBar = new (std::nothrow) ToolBarView();
	fNavigator = new (std::nothrow) NavigatorView();
	fEditor = new (std::nothrow) EditorAreaView();
	fEditor->SetMarkdownPaneLayout(fSettings->MarkdownPaneLayout());
	fEditor->SetJsonPaneLayout(fSettings->JsonPaneLayout());
	fInspector = new (std::nothrow) InspectorView();
	fDebugArea = new (std::nothrow) DebugAreaView();

	// Pane split views, so that a drag of a splitter updates the tool bar's
	// pane toggles.
	fMainSplit = new (std::nothrow) PaneSplitView(B_HORIZONTAL, 0);
	fCenterSplit = new (std::nothrow) PaneSplitView(B_VERTICAL, 0);

	BLayoutBuilder::Split<>(fCenterSplit)
		.Add(fEditor, 3.0f)
		.Add(fDebugArea, 1.0f)
		.SetCollapsible(kEditorPane, false)
		.SetCollapsible(kDebugAreaPane, true);

	// The center split is added as a view: BLayoutBuilder::Split declares
	// AddSplit(BSplitView*, float) but does not define it.
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar)
		.Add(fToolBar)
		.AddSplit(fMainSplit)
			.Add(fNavigator, 1.0f)
			.Add(fCenterSplit, 3.0f)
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
	_UpdatePaneButtons();

	// Project-wide find searches the editor's text of open documents, so
	// that unsaved edits are found.
	fNavigator->FindNavigator()->SetTextProvider(
		[this](const std::string& path, std::string& text) {
			return _DocumentText(path, text);
		});
	fNavigator->ChatNavigator()->SetHost(this);

	fBuildRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	fDebugRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	fLanguageServers = new LanguageServers(BMessenger(this), "");
	fLanguageServers->SetCommands(HiLo::ParseLanguageServerCommands(
		fSettings->LanguageServers().String()));

	if (fBreakpoints.Load(fSettings->Breakpoints()) != B_OK)
		_Log(B_TRANSLATE("Could not read the saved breakpoints."));
	_ShowBreakpoints();
}


MainWindow::~MainWindow()
{
	// Shuts the servers down while their messages can still reach the
	// window.
	delete fLanguageServers;
	delete fStopTimer;
	delete fDebugStopTimer;
	delete fQuickReferenceTimer;
	delete fBuildRunner;
	delete fDebugRunner;
	delete fOpenPanel;
	delete fAddFilesPanel;
	delete fImportPanel;
	delete fImportFilter;
	delete fComparePanel;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgOpenProject:
			_ShowOpenPanel();
			break;

		case kMsgNewProject:
			_ShowNewProjectWindow();
			break;

		case kMsgImportBuildFile:
			_ShowImportPanel();
			break;

		case kMsgImportRefs:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK)
				_ImportBuildFile(ref);
			break;
		}

		case kMsgCompareFiles:
			_ShowComparePanel(kMsgCompareLeftRefs);
			break;

		case kMsgCompareLeftRefs:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK
				&& fCompareLeft.SetTo(&ref) == B_OK)
				_ShowComparePanel(kMsgCompareRightRefs);
			break;
		}

		case kMsgCompareRightRefs:
		{
			entry_ref ref;
			BPath right;
			if (message->FindRef("refs", &ref) == B_OK
				&& right.SetTo(&ref) == B_OK
				&& fCompareLeft.InitCheck() == B_OK)
				_CompareFiles(fCompareLeft, right);
			break;
		}

		case kMsgCompareWithHead:
		{
			const char* root;
			const char* path;
			if (message->FindString("root", &root) == B_OK
				&& message->FindString("path", &path) == B_OK)
				_CompareWithHead(root, path);
			break;
		}

		case kMsgApplyPatch:
			_ShowComparePanel(kMsgApplyPatchRefs);
			break;

		case kMsgApplyPatchRefs:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK
				&& fPatchFile.SetTo(&ref) == B_OK)
				_ShowComparePanel(kMsgApplyPatchTargetRefs);
			break;
		}

		case kMsgApplyPatchTargetRefs:
		{
			entry_ref ref;
			BPath target;
			if (message->FindRef("refs", &ref) == B_OK
				&& target.SetTo(&ref) == B_OK
				&& fPatchFile.InitCheck() == B_OK)
				_ApplyPatch(fPatchFile, target);
			break;
		}

		case kMsgNavigatorSelectionChanged:
			_NavigatorSelectionChanged();
			break;

		case kMsgNewFile:
			_PromptName(kMsgNewFileNamed, B_TRANSLATE("New File"));
			break;

		case kMsgNewGroup:
			_PromptName(kMsgNewGroupNamed, B_TRANSLATE("New Group"));
			break;

		case kMsgNewUnitTestTarget:
			_PromptName(kMsgNewUnitTestTargetNamed,
				B_TRANSLATE("New Unit Test Target"));
			break;

		case kMsgNewUnitTestTargetNamed:
		{
			const char* name;
			if (message->FindString("name", &name) == B_OK)
				_CreateUnitTestTarget(name);
			break;
		}

		case kMsgNewFileNamed:
		case kMsgNewGroupNamed:
		{
			const char* name;
			if (message->FindString("name", &name) != B_OK)
				break;
			std::vector<std::string> group;
			const char* component;
			for (int32 i = 0;
					message->FindString("group", i, &component) == B_OK;
					i++) {
				group.push_back(component);
			}
			if (message->what == kMsgNewFileNamed)
				_CreateFile(name, group);
			else
				_CreateGroup(name, group);
			break;
		}

		case kMsgAddFiles:
			_ShowAddFilesPanel();
			break;

		case kMsgAddFilesChosen:
			_AddFiles(message);
			break;

		case kMsgOpenAsText:
		{
			const char* path;
			if (fHasProject && message->FindString("path", &path) == B_OK)
				_OpenProjectFile(path, true);
			break;
		}

		case kMsgRemoveFromProject:
			_RemoveSelectedFile();
			break;

		case kMsgDeleteGroup:
			_DeleteSelectedGroup();
			break;

		case kMsgToggleTargetMembership:
			_ToggleTargetMembership(message);
			break;

		case kMsgShowProjectEditor:
			_ShowProjectEditor();
			break;

		case kMsgBuildSettingChanged:
			_ApplyBuildSetting(message);
			break;

		case kMsgOpenRef:
		{
			// The application chose this window for the files.
			const bool routed = message->GetBool("routed", false);
			if (routed)
				Activate();
			entry_ref ref;
			for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++)
				_HandleRef(ref, routed);
			break;
		}

		case kMsgCloseProject:
			_CloseProject();
			break;

		case kMsgSave:
			if (fEditor->CurrentPluginView() != NULL)
				_SavePluginView(fEditor->CurrentPluginView());
			else
				_SaveDocument(fEditor->CurrentDocument());
			break;

		case kMsgSaveAll:
			_SaveAllModified();
			break;

		case kMsgCloseFile:
			_CloseCurrentFile();
			break;

		case kMsgCloseTab:
		{
			int32 index;
			if (message->FindInt32("index", &index) == B_OK)
				_CloseTab(index);
			break;
		}

		case kMsgNextTab:
			fEditor->SelectAdjacentDocument(1);
			break;

		case kMsgPreviousTab:
			fEditor->SelectAdjacentDocument(-1);
			break;

		case kMsgDocumentSelected:
			_DocumentSelected();
			break;

		case kMsgDocumentCaretMoved:
			_ScheduleQuickReference();
			break;

		case kMsgUpdateQuickReference:
			delete fQuickReferenceTimer;
			fQuickReferenceTimer = NULL;
			_UpdateQuickReference();
			break;

		case kMsgQuickReferenceShown:
			_UpdateQuickReference();
			break;

		case kMsgDocumentModified:
			fEditor->UpdateTabLabels();
			break;

		case kMsgDocumentLoaded:
		case kMsgDocumentEdited:
		case kMsgDocumentSaved:
		case kMsgDocumentClosed:
		case kMsgLanguageServerState:
		case kMsgLanguageServerDiagnostics:
		case kMsgLanguageServerTokens:
			_LanguageServerMessage(message);
			break;

		case kMsgJumpToDefinition:
			_AskLanguageServer(kMsgLanguageServerDefinition);
			break;

		case kMsgComplete:
			_AskLanguageServer(kMsgLanguageServerCompletion);
			break;

		case kMsgLanguageServerHover:
		{
			// Only for the name the caret is still on.
			DocumentView* document = fEditor->CurrentDocument();
			int32 start;
			int32 end;
			if (document == NULL || document->CurrentPath() == NULL
				|| strcmp(document->CurrentPath(),
					message->GetString("path", "")) != 0) {
				break;
			}
			document->TextView()->GetSelection(&start, &end);
			if (start == message->GetInt32("offset", -1)) {
				fInspector->SetServerReference(
					message->GetString("markdown", ""));
			}
			break;
		}

		case kMsgLanguageServerDefinition:
			_ShowDefinition(message);
			break;

		case kMsgLanguageServerCompletion:
			_ShowCompletions(message);
			break;

		case kMsgInsertCompletion:
			_InsertCompletion(message);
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
			_StartBuild(HiLo::BuildAction::Build, false);
			break;

		case kMsgRun:
			_StartBuild(HiLo::BuildAction::Build, true);
			break;

		case kMsgClean:
			_StartBuild(HiLo::BuildAction::Clean, false);
			break;

		case kMsgStop:
			if (fDebugging)
				_StopDebugging();
			else
				_Stop();
			break;

		case kMsgDebug:
			_StartBuild(HiLo::BuildAction::Build, false, true);
			break;

		case kMsgTest:
			_StartTests(message);
			break;

		case kMsgTestsFinished:
			_ChatTestsFinished(message);
			_TestsFinished(message);
			// The chat hears of its test run once the queue is over.
			_ChatTestsDone();
			break;

		case kMsgDebugOutput:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK)
				_DebugOutput(line);
			break;
		}

		case kMsgDebugFinished:
			_DebugFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgDebugContinue:
			if (fDebugging
				&& fDebugSession.State() == HiLo::DebugState::Stopped)
				_SendDebugCommand(HiLo::DebugSession::ContinueCommand());
			break;

		case kMsgDebugPause:
		{
			// gdb does not read commands while the target runs; SIGINT to
			// the inferior alone (not gdb's group) stops it.
			if (!fDebugging
				|| fDebugSession.State() != HiLo::DebugState::Running)
				break;
			const pid_t inferior = fDebugSession.InferiorPid();
			if (inferior == 0)
				_Log(B_TRANSLATE("Cannot pause: the program has not started "
					"yet."));
			else
				fDebugRunner->InterruptChild(inferior);
			break;
		}

		case kMsgDebugStepOver:
		case kMsgDebugStepInto:
		case kMsgDebugStepOut:
		{
			if (!fDebugging
				|| fDebugSession.State() != HiLo::DebugState::Stopped)
				break;
			if (message->what == kMsgDebugStepOver)
				_SendDebugCommand(HiLo::DebugSession::StepOverCommand());
			else if (message->what == kMsgDebugStepInto)
				_SendDebugCommand(HiLo::DebugSession::StepIntoCommand());
			else
				_SendDebugCommand(HiLo::DebugSession::StepOutCommand());
			break;
		}

		case kMsgDebugStop:
			_StopDebugging();
			break;

		case kMsgDebugStopTimeout:
			delete fDebugStopTimer;
			fDebugStopTimer = NULL;
			if (fDebugging) {
				fDebugRunner->KillHard();
				_Log(B_TRANSLATE("gdb did not exit; killed."));
			}
			break;

		case kMsgDebugFrameSelected:
			_SelectDebugFrame(message->GetInt32("index", -1));
			break;

		case kMsgDebugThreadSelected:
			_SelectDebugThread(message->GetInt32("index", -1));
			break;

		case kMsgDebugReadMemory:
			_ReadDebugMemory();
			break;

		case kMsgDebugShowMore:
		{
			const char* object;
			if (!fDebugging
				|| fDebugSession.State() != HiLo::DebugState::Stopped
				|| message->FindString("object", &object) != B_OK)
				break;
			for (const std::string& command
					: fDebugSession.ShowMoreChildren(object))
				_SendDebugCommand(command);
			break;
		}

		case kMsgAddWatch:
			_AddWatch(message->GetString("expression", NULL));
			break;

		case kMsgRemoveWatch:
			_RemoveWatch(message->GetInt32("index", -1));
			break;

		case kMsgDebugExpandVariable:
		{
			const char* object;
			if (!fDebugging
				|| fDebugSession.State() != HiLo::DebugState::Stopped
				|| message->FindString("object", &object) != B_OK)
				break;
			for (const std::string& command : fDebugSession.ExpandVariable(
					object, message->GetBool("expanded", true)))
				_SendDebugCommand(command);
			break;
		}

		case kMsgToggleBreakpoint:
		case kMsgDeleteBreakpoint:
		{
			const char* path;
			int32 line;
			if (message->FindString("path", &path) != B_OK
				|| message->FindInt32("line", &line) != B_OK) {
				break;
			}
			if (message->what == kMsgToggleBreakpoint)
				_ToggleBreakpoint(path, line);
			else
				_DeleteBreakpoint(path, line);
			break;
		}

		case kMsgDeleteAllBreakpoints:
			_DeleteAllBreakpoints();
			break;

		case kMsgBreakpointsMoved:
		{
			const char* path;
			if (message->FindString("path", &path) != B_OK)
				break;
			// The shift moves the conditions; the lines then make sure the
			// store has exactly the editor's.
			int32 firstLine;
			int32 delta;
			if (message->FindInt32("first_line", &firstLine) == B_OK
				&& message->FindInt32("delta", &delta) == B_OK) {
				fBreakpoints.MoveLines(path, firstLine, delta);
			}
			std::set<int32> lines;
			int32 line;
			for (int32 i = 0; message->FindInt32("line", i, &line) == B_OK;
					i++) {
				lines.insert(line);
			}
			fBreakpoints.SetLines(path, lines);
			_RefreshBreakpoints();
			break;
		}

		case kMsgToggleBreakpointAtCaret:
			_ToggleBreakpointAtCaret();
			break;

		case kMsgEditBreakpointCondition:
			_EditBreakpointCondition(message->GetString("path", ""),
				message->GetInt32("line", 0),
				message->GetBool("add", false));
			break;

		case kMsgSetBreakpointCondition:
			_SetBreakpointCondition(message->GetString("path", ""),
				message->GetInt32("line", 0), message->GetString("name", ""),
				message->GetBool("add", false));
			break;

		case kMsgBreakpointSelected:
			_SelectBreakpoint(message->GetInt32("index", -1));
			break;

		case kMsgConsoleInput:
		{
			const char* text;
			if (message->FindString("text", &text) == B_OK)
				_ConsoleInput(text);
			break;
		}

		case kMsgStopTimeout:
			delete fStopTimer;
			fStopTimer = NULL;
			if (fAction != kNoAction && fStopRequested) {
				if (fAction == kTestAction && fTestsRunning)
					fNavigator->TestsNavigator()->KillHard();
				else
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
		{
			int32 exitCode = message->GetInt32("exit_code", -1);
			const Action action = fAction;
			if (!_BuildFinished(exitCode))
				_ChatActionFinished(action, exitCode);
			break;
		}

		case kMsgRunFinished:
			_RunFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgSelectScheme:
		{
			const char* name;
			HiLo::Scheme scheme;
			if (message->FindString("name", &name) == B_OK && fHasProject
				&& HiLo::FindAvailableScheme(fProject, name, scheme)) {
				_SelectScheme(name);
			}
			break;
		}

		case kMsgEditScheme:
			_ShowSchemeEditor(false);
			break;

		case kMsgNewScheme:
			_ShowSchemeEditor(true);
			break;

		case kMsgSaveScheme:
			_SaveScheme(message);
			break;

		case kMsgDeleteScheme:
			_AskDeleteScheme();
			break;

		case kMsgDeleteSchemeConfirmed:
			_DeleteScheme(message);
			break;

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

		case kMsgOpenFileAtLine:
			_OpenFileAtLine(message);
			break;

		case kMsgLogLine:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK)
				_Log(line);
			break;
		}

		case kMsgSourceControlRefreshed:
		{
			// After a commit the Changes view and the change bars empty.
			DocumentView* document = fEditor->CurrentDocument();
			if (document != NULL)
				document->RefreshChanges();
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

		case kMsgFindInProject:
		{
			fMainSplit->SetItemCollapsed(kNavigatorPane, false);
			_UpdatePaneButtons();
			fNavigator->ShowNavigator(kFindNavigator);
			BString selection;
			fNavigator->FindNavigator()->FocusField(
				fEditor->SingleLineSelection(selection)
					? selection.String() : NULL);
			break;
		}

		case kMsgReplaceAll:
			_ReplaceAll(message);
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

		case kMsgPanesChanged:
			_UpdatePaneButtons();
			break;

		case kMsgToggleMarkdownPreview:
		{
			// Shift+Cmd+P switches between Editor Only and Editor and
			// Preview; from Preview Only it brings the editor back.
			DocumentView* document = fEditor->CurrentDocument();
			if (document == NULL || !document->HasPreview())
				break;
			_SetPaneLayout(document->PaneLayout() == kEditorAndPreview
				? kEditorOnly : kEditorAndPreview);
			break;
		}

		case kMsgSetMarkdownLayout:
		{
			int32 layout;
			if (message->FindInt32("layout", &layout) == B_OK
				&& (layout == kEditorOnly || layout == kEditorAndPreview
					|| layout == kPreviewOnly)) {
				_SetPaneLayout((MarkdownLayout)layout);
			}
			break;
		}

		case kMsgToggleChanges:
		{
			DocumentView* document = fEditor->CurrentDocument();
			if (document != NULL)
				document->SetChangesVisible(!document->IsShowingChanges());
			break;
		}

		case kMsgShowHelp:
			_ShowHelp();
			break;

		case kMsgShowNavigator:
		{
			int32 index;
			if (message->FindInt32("index", &index) != B_OK)
				break;
			fMainSplit->SetItemCollapsed(kNavigatorPane, false);
			_UpdatePaneButtons();
			fNavigator->ShowNavigator(index);
			if (index == kSourceControlNavigator)
				fNavigator->SourceControlNavigator()->Refresh();
			else if (index == kChatNavigator)
				fNavigator->ChatNavigator()->FocusInput();
			break;
		}

		case kMsgCheckProjectFile:
			_CheckProjectFile();
			break;

		case kMsgShowSettings:
			_ShowSettingsWindow();
			break;

		case kMsgEditorSettingsChanged:
			_EditorSettingsChanged(message);
			break;

		case kMsgEditorSettingsApplied:
			_ApplyEditorPreferences();
			break;

		case kMsgKeyBindingsChanged:
			_KeyBindingsChanged(message);
			break;

		case kMsgKeyBindingsApplied:
			_ApplyKeyBindings();
			break;

		case kMsgLanguageServerSettingsChanged:
		{
			const char* commands = message->GetString("commands", "");
			if (fSettings->LanguageServers() == commands)
				break;
			fSettings->SetLanguageServers(commands);
			_ApplyLanguageServerSettings();
			BMessage applied(kMsgLanguageServerSettingsApplied);
			applied.AddMessenger("window", BMessenger(this));
			be_app_messenger.SendMessage(&applied);
			break;
		}

		case kMsgLanguageServerSettingsApplied:
			_ApplyLanguageServerSettings();
			break;

		case kMsgChatSettingsChanged:
			_ChatSettingsChanged(message);
			_AnnounceChatSettings();
			break;

		case kMsgChatRemoveKey:
			_RemoveChatKey(message);
			_AnnounceChatSettings();
			break;

		case kMsgChatSettingsApplied:
			_ChatSettingsApplied();
			break;

		case kMsgWindowListChanged:
			_SetWindowList(message);
			break;

		case kMsgActivateWindow:
			if (IsMinimized())
				Minimize(false);
			Activate();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


// Checked from the message loop, as the editor area checks its documents:
// an alert shown during the activation would take it away again.
void
MainWindow::WindowActivated(bool active)
{
	BWindow::WindowActivated(active);
	if (active) {
		// The application sends files from elsewhere to the most recently
		// active window.
		BMessage activated(kMsgWindowActivated);
		activated.AddMessenger("window", BMessenger(this));
		be_app_messenger.SendMessage(&activated);
	}
	if (active && fHasProject)
		PostMessage(kMsgCheckProjectFile);
}


void
MainWindow::MenusBeginning()
{
	BWindow::MenusBeginning();

	// Drops the entries whose file is gone since the last update.
	_UpdateRecentMenu();
	_UpdateWindowMenu();
	fCloseProjectItem->SetEnabled(fHasProject);
	ProjectItem* selected = fNavigator->ProjectNavigator()->SelectedItem();
	fNewFileItem->SetEnabled(fHasProject);
	fAddFilesItem->SetEnabled(fHasProject);
	fNewGroupItem->SetEnabled(fHasProject);
	fNewUnitTestTargetItem->SetEnabled(fHasProject);
	fRemoveFromProjectItem->SetEnabled(fHasProject && selected != NULL
		&& !selected->IsGroup());
	fDeleteGroupItem->SetEnabled(fHasProject && selected != NULL
		&& selected->IsGroup() && !selected->IsRoot());

	fEditor->UpdateTabLabels();
	DocumentView* document = fEditor->CurrentDocument();
	EditorPluginView* pluginView = fEditor->CurrentPluginView();
	fSaveItem->SetEnabled((document != NULL && document->IsModified())
		|| (pluginView != NULL && pluginView->IsDirty()));
	fSaveAllItem->SetEnabled(fEditor->AnyModified());

	const bool hasFile = document != NULL || pluginView != NULL;
	fCloseFileItem->SetEnabled(hasFile || fEditor->IsProjectEditorSelected());
	fNextTabItem->SetEnabled(fEditor->HasTabs());
	fPreviousTabItem->SetEnabled(fEditor->HasTabs());
	fProjectSettingsItem->SetEnabled(fHasProject);
	for (int32 i = 0; i < fFindMenu->CountItems(); i++) {
		BMenuItem* item = fFindMenu->ItemAt(i);
		if (item != fFindInProjectItem)
			item->SetEnabled(hasFile);
	}
	fFindInProjectItem->SetEnabled(fHasProject);

	const bool idle = fAction == kNoAction && !fDebugging;
	fRunItem->SetEnabled(fHasProject && idle);
	fDebugItem->SetEnabled(fHasProject && idle);
	bool hasUnitTestTarget = false;
	for (const HiLo::Target& target : fProject.targets) {
		hasUnitTestTarget = hasUnitTestTarget
			|| target.type == HiLo::TargetType::UnitTest;
	}
	fTestItem->SetEnabled(fHasProject && idle && hasUnitTestTarget);
	fBuildItem->SetEnabled(fHasProject && idle);
	fCleanItem->SetEnabled(fHasProject && idle);
	fStopItem->SetEnabled(!idle);
	fDeleteAllBreakpointsItem->SetEnabled(!fBreakpoints.All().empty());

	const bool stopped = fDebugging
		&& fDebugSession.State() == HiLo::DebugState::Stopped;
	const bool running = fDebugging
		&& fDebugSession.State() == HiLo::DebugState::Running;
	fDebugContinueItem->SetEnabled(stopped);
	fDebugPauseItem->SetEnabled(running);
	fDebugStepOverItem->SetEnabled(stopped);
	fDebugStepIntoItem->SetEnabled(stopped);
	fDebugStepOutItem->SetEnabled(stopped);
	fDebugStopItem->SetEnabled(fDebugging);
	fToggleBreakpointItem->SetEnabled(document != NULL
		&& document->CurrentPath() != NULL && !document->IsReadOnly());
	fCompleteItem->SetEnabled(document != NULL
		&& document->CurrentPath() != NULL && !document->IsReadOnly());
	fJumpToDefinitionItem->SetEnabled(document != NULL
		&& document->CurrentPath() != NULL);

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

	// Without a document with a preview the mark shows what new Markdown
	// tabs get.
	const bool hasPreview = document != NULL && document->HasPreview();
	const MarkdownLayout layout = hasPreview
		? document->PaneLayout() : fSettings->MarkdownPaneLayout();
	fEditorOnlyItem->SetEnabled(hasPreview);
	fEditorOnlyItem->SetMarked(layout == kEditorOnly);
	fEditorAndPreviewItem->SetEnabled(hasPreview);
	fEditorAndPreviewItem->SetMarked(layout == kEditorAndPreview);
	fPreviewOnlyItem->SetEnabled(hasPreview);
	fPreviewOnlyItem->SetMarked(layout == kPreviewOnly);

	const bool showingChanges = document != NULL
		&& document->IsShowingChanges();
	fShowChangesItem->SetLabel(showingChanges
		? B_TRANSLATE("Hide Changes") : B_TRANSLATE("Show Changes"));
	fShowChangesItem->SetEnabled(document != NULL
		&& (showingChanges || document->HasChanges()));
}


bool
MainWindow::QuitRequested()
{
	// Unsaved edits are saved, like Xcode does; if that fails the window
	// stays open so that the console shows why.
	if (!_SaveAllModified())
		return false;

	// The runners' destructors wait for the stopped processes.
	if (fAction != kNoAction)
		_Stop();
	if (fDebugging)
		_SendDebugCommand(HiLo::DebugSession::ExitCommand());

	// The application saves the settings once all windows have quit.
	fSettings->SetWindowFrame(Frame());
	fSettings->SetNavigatorVisible(
		!fMainSplit->IsItemCollapsed(kNavigatorPane));
	fSettings->SetInspectorVisible(
		!fMainSplit->IsItemCollapsed(kInspectorPane));
	fSettings->SetDebugAreaVisible(
		!fCenterSplit->IsItemCollapsed(kDebugAreaPane));
	if (fHasProject) {
		fSettings->SetCollapsedGroups(fProjectFilePath.String(),
			fNavigator->ProjectNavigator()->CollapsedGroups());
	}

	// The helper windows of this one would outlive it now that the
	// application stays while other windows are open.
	_CloseSchemeEditor();
	if (fNewProjectWindow.IsValid())
		fNewProjectWindow.SendMessage(B_QUIT_REQUESTED);
	if (fSettingsWindow.IsValid())
		fSettingsWindow.SendMessage(B_QUIT_REQUESTED);

	BMessage closed(kMsgWindowClosed);
	closed.AddMessenger("window", BMessenger(this));
	closed.AddString("path", fHasProject ? fProjectFilePath.String() : "");
	be_app_messenger.SendMessage(&closed);
	return true;
}


// Each window open already offsets the frame, while it fits on the screen.
/*static*/ BRect
MainWindow::_InitialFrame(const Settings* settings, int32 windowIndex)
{
	BRect frame = settings->WindowFrame();
	BScreen screen;
	if (!frame.IsValid() || !screen.Frame().Contains(frame))
		frame = Settings::DefaultWindowFrame();

	const float offset = 24.0f * (windowIndex % 10);
	const BRect cascaded = frame.OffsetByCopy(offset, offset);
	if (screen.Frame().Contains(cascaded))
		frame = cascaded;
	return frame;
}


BMenuBar*
MainWindow::_BuildMenuBar()
{
	BMenuBar* menuBar = new (std::nothrow) BMenuBar("menuBar");

	// The shortcuts come from the key bindings (_ApplyKeyBindings()).
	BMenu* menu = new (std::nothrow) BMenu(B_TRANSLATE("File"));
	AddCommandItem(menu, "file.newProject",
		B_TRANSLATE("New Project" B_UTF8_ELLIPSIS), kMsgNewProject);
	AddCommandItem(menu, "file.open", B_TRANSLATE("Open" B_UTF8_ELLIPSIS),
		kMsgOpenProject);
	AddCommandItem(menu, "file.importBuildFile",
		B_TRANSLATE("Import Makefile or Jamfile" B_UTF8_ELLIPSIS),
		kMsgImportBuildFile);
	AddCommandItem(menu, "file.compareFiles",
		B_TRANSLATE("Compare Files" B_UTF8_ELLIPSIS), kMsgCompareFiles);
	AddCommandItem(menu, "file.applyPatch",
		B_TRANSLATE("Apply Patch" B_UTF8_ELLIPSIS), kMsgApplyPatch);
	fRecentMenu = new (std::nothrow) BMenu(B_TRANSLATE("Open Recent"));
	AddDisabledSubmenu(menu, fRecentMenu);
	_UpdateRecentMenu();
	fCloseProjectItem = AddCommandItem(menu, "file.closeProject",
		B_TRANSLATE("Close Project"), kMsgCloseProject);
	menu->AddSeparatorItem();
	fNewFileItem = AddCommandItem(menu, "file.newFile",
		B_TRANSLATE("New File" B_UTF8_ELLIPSIS), kMsgNewFile);
	fAddFilesItem = AddCommandItem(menu, "file.addFiles",
		B_TRANSLATE("Add Files to Project" B_UTF8_ELLIPSIS), kMsgAddFiles);
	fNewGroupItem = AddCommandItem(menu, "file.newGroup",
		B_TRANSLATE("New Group" B_UTF8_ELLIPSIS), kMsgNewGroup);
	fNewUnitTestTargetItem = AddCommandItem(menu, "file.newUnitTestTarget",
		B_TRANSLATE("New Unit Test Target" B_UTF8_ELLIPSIS),
		kMsgNewUnitTestTarget);
	fRemoveFromProjectItem = AddCommandItem(menu, "file.removeFromProject",
		B_TRANSLATE("Remove from Project"), kMsgRemoveFromProject);
	fDeleteGroupItem = AddCommandItem(menu, "file.deleteGroup",
		B_TRANSLATE("Delete Group"), kMsgDeleteGroup);
	menu->AddSeparatorItem();
	fCloseFileItem = AddCommandItem(menu, "file.closeFile",
		B_TRANSLATE("Close File"), kMsgCloseFile);
	// As the close box does: the window's project closes, and the last
	// window to close quits HiLo.
	AddCommandItem(menu, "file.closeWindow", B_TRANSLATE("Close Window"),
		B_QUIT_REQUESTED);
	fSaveItem = AddCommandItem(menu, "file.save", B_TRANSLATE("Save"),
		kMsgSave);
	fSaveAllItem = AddCommandItem(menu, "file.saveAll",
		B_TRANSLATE("Save All"), kMsgSaveAll);
	menu->AddSeparatorItem();
	AddCommandItem(menu, "file.quit", B_TRANSLATE("Quit"), B_QUIT_REQUESTED)
		->SetTarget(be_app);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Edit"));
	AddCommandItem(menu, "edit.undo", B_TRANSLATE("Undo"), B_UNDO);
	AddCommandItem(menu, "edit.redo", B_TRANSLATE("Redo"), B_REDO);
	menu->AddSeparatorItem();
	AddCommandItem(menu, "edit.cut", B_TRANSLATE("Cut"), B_CUT);
	AddCommandItem(menu, "edit.copy", B_TRANSLATE("Copy"), B_COPY);
	AddCommandItem(menu, "edit.paste", B_TRANSLATE("Paste"), B_PASTE);
	AddCommandItem(menu, "edit.selectAll", B_TRANSLATE("Select All"),
		B_SELECT_ALL);
	// A NULL handler targets the window's preferred handler, which is the
	// focus view.
	menu->SetTargetForItems(BMessenger(NULL, this));
	menu->AddSeparatorItem();
	// For the window, which asks the document's language server.
	fCompleteItem = AddCommandItem(menu, "edit.complete",
		B_TRANSLATE("Complete"), kMsgComplete);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("View"));
	fNavigatorsMenu = new (std::nothrow) BMenu(B_TRANSLATE("Navigators"));
	const char* navigatorLabels[kNavigatorCount] = {
		B_TRANSLATE_COMMENT("Project", "View > Navigators item"),
		B_TRANSLATE("Source Control"),
		B_TRANSLATE_COMMENT("Symbols", "View > Navigators item"),
		B_TRANSLATE_COMMENT("Find", "View > Navigators item: find in project"),
		B_TRANSLATE_COMMENT("Issues", "View > Navigators item"),
		B_TRANSLATE_COMMENT("Tests", "View > Navigators item"),
		B_TRANSLATE_COMMENT("Debug",
			"View > Navigators item: the call stack while debugging"),
		B_TRANSLATE("Breakpoints"),
		B_TRANSLATE_COMMENT("Chat", "View > Navigators item")
	};
	static const char* const kNavigatorCommands[kNavigatorCount] = {
		"view.projectNavigator", "view.sourceControlNavigator",
		"view.symbolsNavigator", "view.findNavigator",
		"view.issuesNavigator", "view.testsNavigator",
		"view.debugNavigator", "view.breakpointsNavigator",
		"view.chatNavigator"
	};
	for (int32 i = 0; i < kNavigatorCount; i++) {
		BMessage* message = new (std::nothrow) BMessage(kMsgShowNavigator);
		message->AddInt32("index", i);
		AddCommandItem(fNavigatorsMenu, kNavigatorCommands[i],
			navigatorLabels[i], message);
	}
	menu->AddItem(fNavigatorsMenu);
	menu->AddSeparatorItem();
	fToggleNavigatorItem = AddCommandItem(menu, "view.toggleNavigator",
		B_TRANSLATE("Hide Navigator"), kMsgToggleNavigator);
	fToggleInspectorItem = AddCommandItem(menu, "view.toggleInspector",
		B_TRANSLATE("Hide Inspector"), kMsgToggleInspector);
	fToggleDebugAreaItem = AddCommandItem(menu, "view.toggleDebugArea",
		B_TRANSLATE("Hide Debug Area"), kMsgToggleDebugArea);
	menu->AddSeparatorItem();
	BMessage* editorOnly = new (std::nothrow) BMessage(kMsgSetMarkdownLayout);
	editorOnly->AddInt32("layout", kEditorOnly);
	fEditorOnlyItem = AddCommandItem(menu, "view.editorOnly",
		B_TRANSLATE("Editor Only"), editorOnly);
	// Its shortcut toggles, so chosen while marked it gives Editor Only.
	fEditorAndPreviewItem = AddCommandItem(menu, "view.editorAndPreview",
		B_TRANSLATE("Editor and Preview"), kMsgToggleMarkdownPreview);
	BMessage* previewOnly = new (std::nothrow) BMessage(kMsgSetMarkdownLayout);
	previewOnly->AddInt32("layout", kPreviewOnly);
	fPreviewOnlyItem = AddCommandItem(menu, "view.previewOnly",
		B_TRANSLATE("Preview Only"), previewOnly);
	menu->AddSeparatorItem();
	fShowChangesItem = AddCommandItem(menu, "view.showChanges",
		B_TRANSLATE("Show Changes"), kMsgToggleChanges);
	menu->AddSeparatorItem();
	fProjectSettingsItem = AddCommandItem(menu, "view.projectSettings",
		B_TRANSLATE("Project Settings"), kMsgShowProjectEditor);
	AddCommandItem(menu, "view.settings",
		B_TRANSLATE("Settings" B_UTF8_ELLIPSIS), kMsgShowSettings);
	menuBar->AddItem(menu);

	fFindMenu = new (std::nothrow) BMenu(
		B_TRANSLATE_COMMENT("Find", "Menu title"));
	AddCommandItem(fFindMenu, "find.find",
		B_TRANSLATE("Find" B_UTF8_ELLIPSIS), kMsgShowFindBar);
	fFindInProjectItem = AddCommandItem(fFindMenu, "find.findInProject",
		B_TRANSLATE("Find in Project" B_UTF8_ELLIPSIS), kMsgFindInProject);
	AddCommandItem(fFindMenu, "find.findNext", B_TRANSLATE("Find Next"),
		kMsgFindNext);
	AddCommandItem(fFindMenu, "find.findPrevious",
		B_TRANSLATE("Find Previous"), kMsgFindPrevious);
	AddCommandItem(fFindMenu, "find.useSelection",
		B_TRANSLATE("Use Selection for Find"), kMsgUseSelectionForFind);
	fFindMenu->AddSeparatorItem();
	AddCommandItem(fFindMenu, "find.hideFindBar",
		B_TRANSLATE("Hide Find Bar"), kMsgHideFindBar);
	menuBar->AddItem(fFindMenu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Navigate"));
	fJumpToDefinitionItem = AddCommandItem(menu, "navigate.jumpToDefinition",
		B_TRANSLATE("Jump to Definition"), kMsgJumpToDefinition);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Product"));
	fRunItem = AddCommandItem(menu, "product.run",
		B_TRANSLATE_COMMENT("Run", "Product menu item: run the program"),
		kMsgRun);
	fDebugItem = AddCommandItem(menu, "product.debug",
		B_TRANSLATE_COMMENT("Debug",
			"Product menu item: run the program in the debugger"),
		kMsgDebug);
	fTestItem = AddCommandItem(menu, "product.test",
		B_TRANSLATE_COMMENT("Test", "Product menu item: run the unit tests"),
		kMsgTest);
	fStopItem = AddCommandItem(menu, "product.stop",
		B_TRANSLATE_COMMENT("Stop",
			"Product menu item: stop the program, build or tests"),
		kMsgStop);
	menu->AddSeparatorItem();
	fBuildItem = AddCommandItem(menu, "product.build",
		B_TRANSLATE_COMMENT("Build", "Product menu item: build the product"),
		kMsgBuild);
	fCleanItem = AddCommandItem(menu, "product.clean", B_TRANSLATE("Clean"),
		kMsgClean);
	menu->AddSeparatorItem();
	fDeleteAllBreakpointsItem = AddCommandItem(menu,
		"product.deleteAllBreakpoints", B_TRANSLATE("Delete All Breakpoints"),
		kMsgDeleteAllBreakpoints);
	menu->AddSeparatorItem();
	// Marked by hand (SchemeMenu.h), so that its commands take no mark.
	fSchemeMenu = new (std::nothrow) BMenu(B_TRANSLATE("Scheme"));
	AddDisabledSubmenu(menu, fSchemeMenu);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(
		B_TRANSLATE_COMMENT("Debug", "Menu title"));
	fDebugContinueItem = AddCommandItem(menu, "debug.continue",
		B_TRANSLATE("Continue"), kMsgDebugContinue);
	fDebugPauseItem = AddCommandItem(menu, "debug.pause",
		B_TRANSLATE("Pause"), kMsgDebugPause);
	fDebugStepOverItem = AddCommandItem(menu, "debug.stepOver",
		B_TRANSLATE("Step Over"), kMsgDebugStepOver);
	fDebugStepIntoItem = AddCommandItem(menu, "debug.stepInto",
		B_TRANSLATE("Step Into"), kMsgDebugStepInto);
	fDebugStepOutItem = AddCommandItem(menu, "debug.stepOut",
		B_TRANSLATE("Step Out"), kMsgDebugStepOut);
	menu->AddSeparatorItem();
	fToggleBreakpointItem = AddCommandItem(menu, "debug.toggleBreakpoint",
		B_TRANSLATE("Toggle Breakpoint"), kMsgToggleBreakpointAtCaret);
	AddCommandItem(menu, "debug.addWatch",
		B_TRANSLATE("Add Selection to Watches"), kMsgAddWatch);
	menu->AddSeparatorItem();
	fDebugStopItem = AddCommandItem(menu, "debug.stopDebugging",
		B_TRANSLATE("Stop Debugging"), kMsgDebugStop);
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Window"));
	fWindowMenu = menu;
	BMessage* minimize = new (std::nothrow) BMessage(B_MINIMIZE);
	minimize->AddBool("minimize", true);
	AddCommandItem(menu, "window.minimize", B_TRANSLATE("Minimize"),
		minimize);
	AddCommandItem(menu, "window.zoom", B_TRANSLATE("Zoom"), B_ZOOM);
	menu->AddSeparatorItem();
	fNextTabItem = AddCommandItem(menu, "window.nextTab",
		B_TRANSLATE("Next Tab"), kMsgNextTab);
	fPreviousTabItem = AddCommandItem(menu, "window.previousTab",
		B_TRANSLATE("Previous Tab"), kMsgPreviousTab);
	// The project windows follow (_UpdateWindowMenu()).
	fWindowMenuFixedItems = menu->CountItems();
	menuBar->AddItem(menu);

	menu = new (std::nothrow) BMenu(B_TRANSLATE("Help"));
	AddCommandItem(menu, "help.help", B_TRANSLATE("HiLo Help"),
		kMsgShowHelp);
	AddCommandItem(menu, "help.about", B_TRANSLATE("About HiLo"),
		B_ABOUT_REQUESTED)->SetTarget(be_app);
	menuBar->AddItem(menu);

	_ApplyKeyBindings(menuBar);
	return menuBar;
}


void
MainWindow::_Log(const char* line)
{
	fDebugArea->AppendLine(line);
}


// File > Open, File > Open Recent, the command line, Tracker, a drop on
// the window, New Project, Import and the reopened projects all come
// here; a file opened from here is remembered in File > Open Recent, and
// _OpenProject() remembers the projects. A project file is opened only
// when the application chose this window for it (routed); otherwise the
// application is asked to (_RequestProject()).
void
MainWindow::_HandleRef(const entry_ref& ref, bool routed)
{
	BPath path(&ref);
	if (path.InitCheck() == B_OK && BEntry(&ref).IsDirectory())
		_OpenDirectory(path);
	else if (path.InitCheck() == B_OK
		&& HiLo::IsProjectFileName(path.Path())) {
		if (routed)
			_OpenProject(path.Path());
		else
			_RequestProject(ref);
	} else if (_OpenRef(ref) == B_OK && path.InitCheck() == B_OK)
		_AddRecentPath(path.Path());
}


// A folder is a project: the project file in it, else a new
// <folder>.hiloproj that lists the folder's files (ProjectFromDirectory()).
void
MainWindow::_OpenDirectory(const BPath& directory)
{
	std::string projectPath;
	BDirectory listed(directory.Path());
	BEntry entry;
	char name[B_FILE_NAME_LENGTH];
	while (listed.GetNextEntry(&entry) == B_OK) {
		if (entry.GetName(name) == B_OK && HiLo::IsProjectFileName(name)) {
			projectPath = std::string(directory.Path()) + "/" + name;
			break;
		}
	}

	std::string error;
	if (projectPath.empty()) {
		projectPath = std::string(directory.Path()) + "/" + directory.Leaf()
			+ "." + HiLo::kProjectFileExtension;
		HiLo::Project project;
		if (!HiLo::ProjectFromDirectory(directory.Path(), directory.Leaf(),
				project, error)
			|| !HiLo::ProjectFile::Save(project, projectPath, error)) {
			projectPath.clear();
		}
	}

	entry_ref projectRef;
	if (!projectPath.empty()) {
		status_t status = get_ref_for_path(projectPath.c_str(), &projectRef);
		if (status != B_OK)
			error = strerror(status);
		else {
			_RequestProject(projectRef);
			return;
		}
	}

	BString line(B_TRANSLATE("Could not open project \"%path%\": "
		"%error%"));
	line.ReplaceFirst("%path%", directory.Path());
	line.ReplaceFirst("%error%", error.c_str());
	_Log(line.String());
}


status_t
MainWindow::_OpenRef(const entry_ref& ref, bool readOnly)
{
	status_t status = fEditor->OpenFile(ref, readOnly);
	if (status == B_OK) {
		BPath path(&ref);
		DocumentView* document = fEditor->CurrentDocument();
		if (path.InitCheck() == B_OK) {
			_ShowInspectorFile(path.Path());
			if (document != NULL)
				document->SetBreakpointLines(
					fBreakpoints.LinesFor(path.Path()));
		}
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
	// Such as the user guide: there is nothing to save.
	if (document->IsReadOnly())
		return B_OK;

	status_t status = document->Save();
	fEditor->UpdateTabLabels();
	if (status == B_OK) {
		fNavigator->SymbolsNavigator()->Refresh();
		fNavigator->SourceControlNavigator()->Refresh();
		// Picks up a runner built outside HiLo.
		_SetTestsProject();
		// The document may be the project file itself.
		_CheckProjectFile();
		return B_OK;
	}

	// The user answered Cancel to the changed-on-disk alert.
	if (status == B_CANCELED)
		return status;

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
	for (int32 i = 0; i < fEditor->CountPluginViews(); i++) {
		EditorPluginView* view = fEditor->PluginViewAt(i);
		if (view->IsDirty() && _SavePluginView(view) != B_OK)
			saved = false;
	}
	return saved;
}


// As _SaveDocument() does for a document. The plugin has nothing to save
// unless it is dirty.
status_t
MainWindow::_SavePluginView(EditorPluginView* view)
{
	if (view == NULL || !view->IsDirty())
		return B_OK;

	const status_t status = view->Save();
	fEditor->UpdateTabLabels();
	if (status == B_OK) {
		fNavigator->SourceControlNavigator()->Refresh();
		// Such as the right file of a comparison, open in a document.
		_CheckDiskChanges();
		return B_OK;
	}
	if (status == B_CANCELED)
		return status;

	BString line(B_TRANSLATE("Could not save \"%path%\": %error%"));
	const char* path = view->Path();
	line.ReplaceFirst("%path%", path != NULL ? path : view->Label().String());
	line.ReplaceFirst("%error%", strerror(status));
	_Log(line.String());
	return status;
}


// Unsaved edits are saved first; the tab stays open if that fails.
void
MainWindow::_CloseCurrentFile()
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document == NULL) {
		EditorPluginView* view = fEditor->CurrentPluginView();
		if (view != NULL) {
			if (view->IsDirty() && _SavePluginView(view) != B_OK)
				return;
			fEditor->ClosePluginView(view);
		} else if (fEditor->IsProjectEditorSelected())
			fEditor->CloseProjectEditor();
		return;
	}
	if (document->IsModified() && _SaveDocument(document) != B_OK)
		return;

	fEditor->CloseDocument(document);
	if (fEditor->CurrentDocument() == NULL) {
		fInspectorPath = "";
		fInspector->Clear();
	}
}


// The close box of a tab: that tab becomes the current one and closes as
// with File > Close File.
void
MainWindow::_CloseTab(int32 index)
{
	if (index < 0 || !fEditor->SelectTab(index))
		return;

	_CloseCurrentFile();
}


// The Inspector and the annotations follow the current document; its
// changes are read again, since HEAD may have moved meanwhile.
void
MainWindow::_DocumentSelected()
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document != NULL && document->CurrentPath() != NULL)
		_ShowInspectorFile(document->CurrentPath());
	else {
		fInspectorPath = "";
		fInspector->Clear();
	}
	if (document != NULL)
		document->RefreshChanges();
	_ScheduleQuickReference();
}


bool
MainWindow::_IsQuickReferenceVisible() const
{
	return fInspector->IsQuickReferenceShown()
		&& IsPaneVisible(fMainSplit, kInspectorPane);
}


// One update once the caret has rested for 300 ms; nothing while the Quick
// Reference is hidden, as showing it updates it.
void
MainWindow::_ScheduleQuickReference()
{
	if (fQuickReferenceTimer != NULL || !_IsQuickReferenceVisible())
		return;

	BMessage update(kMsgUpdateQuickReference);
	fQuickReferenceTimer = new (std::nothrow) BMessageRunner(
		BMessenger(this), &update, 300000, 1);
}


// The name at the current document's caret, the project's symbols as the
// Symbols navigator scanned them and the project's Markdown and text
// files.
void
MainWindow::_UpdateQuickReference()
{
	if (!_IsQuickReferenceVisible())
		return;

	HiLo::SymbolReference reference;
	DocumentView* document = fEditor->CurrentDocument();
	if (document != NULL && document->TextView() != NULL) {
		BTextView* textView = document->TextView();
		int32 start;
		int32 end;
		textView->GetSelection(&start, &end);
		reference = HiLo::ReferenceAt(
			std::string(textView->Text(), textView->TextLength()),
			(size_t)start);
	}

	std::vector<std::string> documents;
	if (fHasProject) {
		for (const std::string& path : HiLo::AllFiles(fProject)) {
			const size_t dot = path.rfind('.');
			const std::string extension = dot == std::string::npos
				? std::string() : path.substr(dot + 1);
			if (extension == "md" || extension == "markdown"
				|| extension == "txt") {
				documents.push_back(path);
			}
		}
	}

	fInspector->SetQuickReference(reference,
		fNavigator->SymbolsNavigator()->Symbols(),
		fHasProject ? fProject.directory : std::string(), documents);
	if (!reference.name.empty())
		_AskLanguageServer(kMsgLanguageServerHover);
}


void
MainWindow::_ShowOpenPanel()
{
	if (fOpenPanel == NULL) {
		BMessenger target(this);
		BMessage message(kMsgOpenRef);
		fOpenPanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL, &target,
			NULL, B_FILE_NODE | B_DIRECTORY_NODE, true, &message);
		if (fOpenPanel == NULL) {
			_Log(B_TRANSLATE("Could not create the open panel."));
			return;
		}
	}
	fOpenPanel->Show();
}


void
MainWindow::_ShowImportPanel()
{
	if (fImportPanel == NULL) {
		if (fImportFilter == NULL)
			fImportFilter = new (std::nothrow) BuildFileFilter();
		BMessenger target(this);
		BMessage message(kMsgImportRefs);
		fImportPanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL, &target,
			NULL, B_FILE_NODE, false, &message, fImportFilter);
		if (fImportPanel == NULL) {
			_Log(B_TRANSLATE("Could not create the file panel."));
			return;
		}
		BWindow* window = fImportPanel->Window();
		if (window != NULL && window->Lock()) {
			window->SetTitle(B_TRANSLATE("Import Makefile or Jamfile"));
			window->Unlock();
		}
	}
	fImportPanel->Show();
}


// Writes <directory>/<project name>.hiloproj next to the build file, unless
// that exists, and opens it as File > Open does. The importer's warnings go
// to the console.
void
MainWindow::_ImportBuildFile(const entry_ref& ref)
{
	BPath path(&ref);
	BPath directory;
	status_t status = path.InitCheck();
	if (status == B_OK)
		status = path.GetParent(&directory);

	std::string text;
	if (status == B_OK) {
		BFile file(&ref, B_READ_ONLY);
		status = file.InitCheck();
		off_t size = 0;
		if (status == B_OK)
			status = file.GetSize(&size);
		if (status == B_OK && size > 0) {
			text.resize(size);
			ssize_t bytesRead = file.Read(&text[0], size);
			if (bytesRead < 0)
				status = bytesRead;
			else if (bytesRead != size)
				status = B_IO_ERROR;
		}
	}

	std::string error;
	std::vector<std::string> warnings;
	HiLo::Project project;
	bool imported = false;
	if (status != B_OK)
		error = strerror(status);
	else {
		const std::string directoryPath = directory.Path();
		HiLo::ImportFileExists fileExists
			= [&directoryPath](const std::string& relativePath) {
				const std::string candidate = relativePath[0] == '/'
					? relativePath : directoryPath + "/" + relativePath;
				return BEntry(candidate.c_str()).Exists();
			};
		HiLo::ImportReadFile readFile
			= [&directoryPath](const std::string& relativePath,
				std::string& fileText) {
				const std::string path = directoryPath + "/" + relativePath;
				BFile file(path.c_str(), B_READ_ONLY);
				off_t size = 0;
				if (file.InitCheck() != B_OK || file.GetSize(&size) != B_OK)
					return false;
				fileText.assign(size, '\0');
				return size == 0 || file.Read(&fileText[0], size) == size;
			};
		HiLo::ImportListDirectory listDirectory
			= [&directoryPath](const std::string& relativeDirectory) {
				const std::string path = relativeDirectory[0] == '/'
					? relativeDirectory
					: directoryPath + "/" + relativeDirectory;
				std::vector<std::string> names;
				BDirectory listed(path.c_str());
				if (listed.InitCheck() != B_OK)
					return names;
				BEntry entry;
				char name[B_FILE_NAME_LENGTH];
				while (listed.GetNextEntry(&entry) == B_OK) {
					if (entry.GetName(name) == B_OK)
						names.push_back(name);
				}
				return names;
			};
		imported = HiLo::ImportBuildFile(
			HiLo::ImportKindForFileName(ref.name), text,
			directory.Leaf(), project, warnings, error, fileExists,
			listDirectory, readFile);
	}

	std::string projectPath;
	if (imported) {
		const std::string projectFileName = project.name + "."
			+ HiLo::kProjectFileExtension;
		projectPath = std::string(directory.Path()) + "/" + projectFileName;
		if (BEntry(projectPath.c_str()).Exists()) {
			BString alert(B_TRANSLATE("%file% already exists in %directory%. "
				"Nothing was written."));
			alert.ReplaceFirst("%file%", projectFileName.c_str());
			alert.ReplaceFirst("%directory%", directory.Path());
			_ShowAlert(alert.String());
			return;
		}
		if (HiLo::ProjectFile::Save(project, projectPath, error)) {
			BString line(B_TRANSLATE("Imported %name% as %project%"));
			line.ReplaceFirst("%name%", ref.name);
			line.ReplaceFirst("%project%", projectFileName.c_str());
			_Log(line.String());
		} else
			imported = false;
	}

	for (const std::string& warning : warnings) {
		BString line(B_TRANSLATE("%name%: %warning%"));
		line.ReplaceFirst("%name%", ref.name);
		line.ReplaceFirst("%warning%", warning.c_str());
		_Log(line.String());
	}

	if (!imported) {
		BString alert(B_TRANSLATE("Could not import %name%: %error%"));
		alert.ReplaceFirst("%name%", ref.name);
		alert.ReplaceFirst("%error%", error.c_str());
		_ShowAlert(alert.String());
		return;
	}

	// The same path as File > Open, so that the last project, the
	// navigators and the window title follow.
	entry_ref projectRef;
	status = get_ref_for_path(projectPath.c_str(), &projectRef);
	if (status != B_OK) {
		BString line(B_TRANSLATE("Could not open project \"%path%\": "
			"%error%"));
		line.ReplaceFirst("%path%", projectPath.c_str());
		line.ReplaceFirst("%error%", strerror(status));
		_Log(line.String());
		return;
	}
	_HandleRef(projectRef);
}


// One panel for both steps of File > Compare Files (the left file, then
// the right one) and of File > Apply Patch (the patch, then the file).
void
MainWindow::_ShowComparePanel(uint32 what)
{
	if (fComparePanel == NULL) {
		BMessenger target(this);
		fComparePanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL, &target,
			NULL, B_FILE_NODE, false);
		if (fComparePanel == NULL) {
			_Log(B_TRANSLATE("Could not create the file panel."));
			return;
		}
	}
	BMessage message(what);
	fComparePanel->SetMessage(&message);
	const char* title = B_TRANSLATE("Compare Files: left file");
	if (what == kMsgCompareRightRefs)
		title = B_TRANSLATE("Compare Files: right file");
	else if (what == kMsgApplyPatchRefs)
		title = B_TRANSLATE("Apply Patch: patch file");
	else if (what == kMsgApplyPatchTargetRefs)
		title = B_TRANSLATE("Apply Patch: file to patch");
	BWindow* window = fComparePanel->Window();
	if (window != NULL && window->Lock()) {
		window->SetTitle(title);
		window->Unlock();
	}
	fComparePanel->Show();
}


// Opens the PatchWork comparison in a tab, as PatchWork opens a merge
// window: identical files and diff's errors are only reported. A left file
// made by WriteGitHeadFile() goes with the tab, or is removed here.
void
MainWindow::_CompareFiles(const BPath& left, const BPath& right,
	const char* headPath)
{
	// Save writes the merge to the right file, which an unsaved tab's next
	// save would overwrite.
	DocumentView* document = fEditor->DocumentForPath(right.Path());
	if (document != NULL && document->IsModified()) {
		if (headPath != NULL)
			HiLo::RemoveGitHeadFile(left.Path());
		BString line(B_TRANSLATE("Save or close \"%path%\" before "
			"comparing it."));
		line.ReplaceFirst("%path%", right.Path());
		_Log(line.String());
		return;
	}

	Comparison comparison;
	std::string error;
	const int status = CompareFiles(left.Path(), right.Path(), comparison,
		error);
	if (status == 1) {
		CompareEditorView* view = new (std::nothrow) CompareEditorView(left,
			right, comparison, headPath);
		if (view != NULL) {
			fEditor->ShowPluginView(view);
			return;
		}
		error = strerror(B_NO_MEMORY);
	}
	if (headPath != NULL)
		HiLo::RemoveGitHeadFile(left.Path());

	BString text;
	if (status == 0)
		text = B_TRANSLATE("The files are identical.");
	else {
		text = B_TRANSLATE("Could not compare the files: %error%");
		text.ReplaceFirst("%error%", error.c_str());
	}
	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Compare Files"),
		text.String(), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
		status == 0 ? B_INFO_ALERT : B_WARNING_ALERT);
	if (alert != NULL)
		alert->Go(NULL);
}


// The file's text in HEAD goes to a temporary file, the read-only left
// side; the working file is the right side, which Save writes.
void
MainWindow::_CompareWithHead(const char* root, const char* path)
{
	std::string error;
	const std::string headFile = HiLo::WriteGitHeadFile(root, path,
		ChatRequestDirectory().String(), error);
	if (headFile.empty()) {
		BString line(B_TRANSLATE("Could not read \"%path%\" from HEAD: "
			"%error%"));
		line.ReplaceFirst("%path%", path);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return;
	}
	_CompareFiles(BPath(headFile.c_str()),
		BPath((std::string(root) + "/" + path).c_str()), path);
}


// PatchWork's Apply Patch, with patch's output in the console. A file open
// with unsaved changes is refused, as patch would write under them; an
// open one is reloaded afterwards.
void
MainWindow::_ApplyPatch(const BPath& patch, const BPath& target)
{
	DocumentView* document = fEditor->DocumentForPath(target.Path());
	if (document != NULL && document->IsModified()) {
		BString line(B_TRANSLATE("Save or close \"%path%\" before "
			"patching it."));
		line.ReplaceFirst("%path%", target.Path());
		_Log(line.String());
		return;
	}

	std::string out;
	std::string err;
	const int status = HiLo::RunArguments(
		HiLo::ApplyPatchArguments(target.Path(), patch.Path()), out, err);
	BString line(B_TRANSLATE("patch %patch% into %path%:"));
	line.ReplaceFirst("%patch%", patch.Path());
	line.ReplaceFirst("%path%", target.Path());
	_Log(line.String());
	for (const std::string& text : {out, err}) {
		size_t start = 0;
		while (start < text.size()) {
			size_t end = text.find('\n', start);
			if (end == std::string::npos)
				end = text.size();
			_Log(text.substr(start, end - start).c_str());
			start = end + 1;
		}
	}
	line = status == 0 ? B_TRANSLATE("patch succeeded.")
		: B_TRANSLATE("patch failed with code %code%.");
	BString code;
	code << status;
	line.ReplaceFirst("%code%", code.String());
	_Log(line.String());

	_CheckDiskChanges();
	fNavigator->SourceControlNavigator()->Refresh();
}


// Reloads the open documents whose files changed on disk, as activating
// the window does.
void
MainWindow::_CheckDiskChanges()
{
	BMessage check(kMsgCheckDiskChanges);
	check.AddBool("all", true);
	PostMessage(&check, fEditor);
}


// Asynchronous, so that the window keeps handling messages.
void
MainWindow::_ShowAlert(const char* text)
{
	BAlert* alert = new (std::nothrow) BAlert(
		B_TRANSLATE("Import Makefile or Jamfile"), text, B_TRANSLATE("OK"),
		NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert != NULL)
		alert->Go(NULL);
}


void
MainWindow::_TogglePane(BSplitView* splitView, int32 index)
{
	splitView->SetItemCollapsed(index, !splitView->IsItemCollapsed(index));
	_UpdatePaneButtons();
}


// Called after every SetItemCollapsed(), and on kMsgPanesChanged, which the
// pane split views post when a drag of a splitter ends, as such a drag can
// collapse or expand a pane.
void
MainWindow::_UpdatePaneButtons()
{
	fToolBar->SetPanesVisible(IsPaneVisible(fMainSplit, kNavigatorPane),
		IsPaneVisible(fCenterSplit, kDebugAreaPane),
		IsPaneVisible(fMainSplit, kInspectorPane));
	// The Inspector may have just been shown.
	_ScheduleQuickReference();
}


// For the current document with a preview, and remembered for the
// documents of its kind, Markdown or JSON, opened later.
void
MainWindow::_SetPaneLayout(MarkdownLayout layout)
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document == NULL || !document->HasPreview())
		return;

	document->SetPaneLayout(layout);
	if (document->Language() == HiLo::SourceLanguage::Json) {
		fSettings->SetJsonPaneLayout(layout);
		fEditor->SetJsonPaneLayout(layout);
	} else {
		fSettings->SetMarkdownPaneLayout(layout);
		fEditor->SetMarkdownPaneLayout(layout);
	}
}


// Opens the first user guide found in a read-only tab, since the installed
// one is on the read-only package file system; when there is none, the
// console lists every path that was tried.
void
MainWindow::_ShowHelp()
{
	BPath path;
	std::string systemDocumentation;
	if (find_directory(B_SYSTEM_DOCUMENTATION_DIRECTORY, &path) == B_OK)
		systemDocumentation = path.Path();
	std::string userDocumentation;
	if (find_directory(B_USER_NONPACKAGED_DOCUMENTATION_DIRECTORY, &path)
			== B_OK)
		userDocumentation = path.Path();
	std::string executableDirectory;
	app_info info;
	BPath parent;
	if (be_app->GetAppInfo(&info) == B_OK && path.SetTo(&info.ref) == B_OK
		&& path.GetParent(&parent) == B_OK) {
		executableDirectory = parent.Path();
	}

	const std::vector<std::string> paths = HiLo::HelpSearchPaths(
		systemDocumentation, userDocumentation, executableDirectory);
	for (const std::string& candidate : paths) {
		BEntry entry(candidate.c_str(), true);
		entry_ref ref;
		if (entry.Exists() && entry.GetRef(&ref) == B_OK) {
			_OpenRef(ref, true);
			return;
		}
	}

	_Log(B_TRANSLATE("Could not find the HiLo user guide. Tried:"));
	for (const std::string& candidate : paths)
		_Log(candidate.c_str());
}


// The application chose this window for the project; the project it has
// open already stays as it is. The application is told the outcome either
// way.
void
MainWindow::_OpenProject(const char* path)
{
	if (fHasProject && fProjectFilePath == path) {
		_ReportProject();
		return;
	}

	HiLo::Project project;
	std::string error;
	if (!HiLo::ProjectFile::Load(path, project, error)) {
		BString line(B_TRANSLATE("Could not open project \"%path%\": "
			"%error%"));
		line.ReplaceFirst("%path%", path);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(ReadyText());
		_ReportProject();
		return;
	}

	if (fHasProject)
		_CloseProject();

	fProject = project;
	fHasProject = true;
	fProjectFilePath = path;
	_ReadProjectStamp(fProjectStamp);
	SetProjectFileType(path);
	fBreakpoints.SetProject(path);
	// Other windows may have changed them since this one read them.
	if (fBreakpoints.Load(fSettings->Breakpoints()) != B_OK)
		_Log(B_TRANSLATE("Could not read the saved breakpoints."));
	_ShowBreakpoints();
	fWatches = fSettings->Watches(path);
	_ShowWatches();

	BString title(B_TRANSLATE("%name% \xE2\x80\x93 HiLo"));
	title.ReplaceFirst("%name%", fProject.name.c_str());
	SetTitle(title.String());

	fNavigator->ProjectNavigator()->SetProject(fProject);
	fNavigator->ProjectNavigator()->SetCollapsedGroups(
		fSettings->CollapsedGroups(path));
	fNavigator->FindNavigator()->SetProject(fProject);
	fNavigator->SymbolsNavigator()->SetProject(fProject);
	fNavigator->SourceControlNavigator()->SetProject(fProject);
	fNavigator->ChatNavigator()->SetProject(fProject);
	fDebugArea->SetTerminalDirectory(fProject.directory.c_str());
	_SetSchemes();
	// After the schemes: the product paths follow the active one.
	_SetTestsProject();
	_AddRecentPath(path);
	fToolBar->SetActivity(ReadyText());
	_ReportProject();
}


// Asks the application to open the project file: the window that has it
// open already comes to the front, else this window opens it while it has
// no project, else a new window does.
void
MainWindow::_RequestProject(const entry_ref& ref)
{
	BMessage message(B_REFS_RECEIVED);
	status_t status = message.AddRef("refs", &ref);
	if (status == B_OK)
		status = message.AddMessenger("window", BMessenger(this));
	if (status == B_OK)
		status = be_app_messenger.SendMessage(&message);
	if (status != B_OK) {
		BPath path(&ref);
		BString line(B_TRANSLATE("Could not open project \"%path%\": "
			"%error%"));
		line.ReplaceFirst("%path%",
			path.InitCheck() == B_OK ? path.Path() : ref.name);
		line.ReplaceFirst("%error%", strerror(status));
		_Log(line.String());
	}
}


// Tells the application which project this window has, so that it sends
// that project and the files inside its directory here, and reopens the
// project at the next launch.
void
MainWindow::_ReportProject()
{
	BMessage message(kMsgWindowProjectChanged);
	message.AddMessenger("window", BMessenger(this));
	message.AddString("path", fHasProject ? fProjectFilePath.String() : "");
	message.AddString("directory",
		fHasProject ? fProject.directory.c_str() : "");
	message.AddString("title", Title());
	be_app_messenger.SendMessage(&message);
}


void
MainWindow::_SetWindowList(const BMessage* message)
{
	fWindowList.clear();
	BMessenger window;
	const char* title;
	for (int32 i = 0; message->FindMessenger("window", i, &window) == B_OK
			&& message->FindString("title", i, &title) == B_OK; i++) {
		fWindowList.push_back(std::make_pair(window, BString(title)));
	}
}


// After the fixed items, a separator and one item per project window, in
// the order they were opened, with this one marked; an item brings its
// window to the front.
void
MainWindow::_UpdateWindowMenu()
{
	for (int32 i = fWindowMenu->CountItems() - 1; i >= fWindowMenuFixedItems;
			i--) {
		delete fWindowMenu->RemoveItem(i);
	}
	if (fWindowList.empty())
		return;

	fWindowMenu->AddSeparatorItem();
	const BMessenger self(this);
	for (const auto& window : fWindowList) {
		const bool current = window.first == self;
		// This window's own title is never stale.
		BMenuItem* item = new (std::nothrow) BMenuItem(
			current ? Title() : window.second.String(),
			new (std::nothrow) BMessage(kMsgActivateWindow));
		if (item == NULL)
			continue;
		item->SetTarget(window.first);
		item->SetMarked(current);
		fWindowMenu->AddItem(item);
	}
}


// Under the settings' lock: another window may add a path meanwhile.
void
MainWindow::_AddRecentPath(const char* path)
{
	if (fSettings->Lock()) {
		fSettings->SetRecentPaths(
			HiLo::AddRecentPath(fSettings->RecentPaths(), path));
		fSettings->Unlock();
	}
	_UpdateRecentMenu();
}


// One item per remembered project or file that still exists, sending
// kMsgOpenRef as File > Open does; the others are dropped from the list.
void
MainWindow::_UpdateRecentMenu()
{
	if (!fSettings->Lock())
		return;
	const std::vector<std::string> paths = HiLo::ExistingRecentPaths(
		fSettings->RecentPaths(), [](const std::string& path) {
			return BEntry(path.c_str()).Exists();
		});
	fSettings->SetRecentPaths(paths);
	fSettings->Unlock();

	const std::vector<std::string> labels
		= HiLo::RecentPathLabels(paths);
	for (int32 i = fRecentMenu->CountItems() - 1; i >= 0; i--)
		delete fRecentMenu->RemoveItem(i);
	for (size_t i = 0; i < paths.size(); i++) {
		entry_ref ref;
		if (get_ref_for_path(paths[i].c_str(), &ref) != B_OK)
			continue;
		BMessage* message = new (std::nothrow) BMessage(kMsgOpenRef);
		if (message != NULL)
			message->AddRef("refs", &ref);
		fRecentMenu->AddItem(new (std::nothrow) BMenuItem(labels[i].c_str(),
			message));
	}
	fRecentMenu->SetTargetForItems(this);
	fRecentMenu->Superitem()->SetEnabled(fRecentMenu->CountItems() > 0);
}


void
MainWindow::_CloseProject()
{
	if (!fHasProject)
		return;

	if (fAction != kNoAction)
		_Stop();
	if (fDebugging)
		_StopDebugging();
	fTestQueue.clear();
	// The stopped action ends unheard by the cleared chat.
	fChatActionPending = false;
	fNavigator->ChatNavigator()->Clear();
	_CloseSchemeEditor();
	fSettings->SetCollapsedGroups(fProjectFilePath.String(),
		fNavigator->ProjectNavigator()->CollapsedGroups());

	fProject = HiLo::Project();
	fHasProject = false;
	fProjectFilePath = "";
	fProjectStamp = HiLo::FileStamp();
	fActiveScheme = "";
	_UpdateLanguageServers();
	fBreakpoints.SetProject("");
	if (fBreakpoints.Load(fSettings->Breakpoints()) != B_OK)
		_Log(B_TRANSLATE("Could not read the saved breakpoints."));
	fWatches.clear();
	_ShowWatches();

	fNavigator->ProjectNavigator()->Clear();
	fNavigator->IssuesNavigator()->Clear();
	fNavigator->FindNavigator()->Clear();
	fNavigator->SymbolsNavigator()->Clear();
	fNavigator->SourceControlNavigator()->Clear();
	fNavigator->TestsNavigator()->Clear();
	fEditor->ClearAnnotations();
	fEditor->CloseProjectEditor();
	// Documents whose edits cannot be saved stay open.
	for (int32 i = fEditor->CountDocuments() - 1; i >= 0; i--) {
		DocumentView* document = fEditor->DocumentAt(i);
		if (!document->IsModified() || _SaveDocument(document) == B_OK)
			fEditor->CloseDocument(document);
	}
	for (int32 i = fEditor->CountPluginViews() - 1; i >= 0; i--) {
		EditorPluginView* view = fEditor->PluginViewAt(i);
		if (!view->IsDirty() || _SavePluginView(view) == B_OK)
			fEditor->ClosePluginView(view);
	}
	if (fEditor->CurrentDocument() == NULL) {
		fInspectorPath = "";
		fInspector->Clear();
	}
	_ShowBreakpoints();
	fErrorCount = 0;
	fWarningCount = 0;
	_SetSchemes();
	SetTitle(B_TRANSLATE_SYSTEM_NAME("HiLo"));
	_ReportProject();
}


// Only one assistant at a time: a second request brings it to the front.
void
MainWindow::_ShowNewProjectWindow()
{
	if (fNewProjectWindow.LockTarget()) {
		BLooper* looper = NULL;
		fNewProjectWindow.Target(&looper);
		BWindow* window = dynamic_cast<BWindow*>(looper);
		if (window != NULL)
			window->Activate();
		looper->Unlock();
		return;
	}

	NewProjectWindow* window
		= new (std::nothrow) NewProjectWindow(BMessenger(this));
	if (window == NULL) {
		_Log(B_TRANSLATE("Could not create the New Project window."));
		return;
	}
	fNewProjectWindow = BMessenger(window);
	window->Show();
}


// A project read from a .hcproj is saved as the .hiloproj next to it, which
// is its file from then on; the .hcproj stays as it was.
bool
MainWindow::_SaveProject()
{
	if (!_ConfirmProjectOverwrite())
		return false;

	const std::string savePath
		= HiLo::ProjectFileSavePath(fProjectFilePath.String());
	const bool newFile = savePath != fProjectFilePath.String();
	if (newFile && !_ConfirmProjectFileReplace(savePath.c_str()))
		return false;

	std::string error;
	if (HiLo::ProjectFile::Save(fProject, savePath, error)) {
		if (newFile)
			_UseProjectFile(savePath.c_str());
		_ReadProjectStamp(fProjectStamp);
		// The file list or the working tree changed.
		fNavigator->FindNavigator()->SetProject(fProject);
		fNavigator->SymbolsNavigator()->SetProject(fProject);
		fNavigator->ChatNavigator()->SetProject(fProject);
		fNavigator->SourceControlNavigator()->Refresh();
		// Targets or schemes may have changed.
		_RefreshSchemes(fActiveScheme);
		_SetTestsProject();
		return true;
	}

	BString line(B_TRANSLATE("Could not save the project: %error%"));
	line.ReplaceFirst("%error%", error.c_str());
	_Log(line.String());
	return false;
}


// Before a project read from a .hcproj is first saved as the .hiloproj at
// path: when that exists already, the user chooses whether it is replaced.
// Cancel is the default and the escape button. True when the save may go
// on.
bool
MainWindow::_ConfirmProjectFileReplace(const char* path)
{
	if (!BEntry(path).Exists())
		return true;

	BString text(B_TRANSLATE("HiLo saves %old% as %new% from now on, and "
		"%new% exists already. Replace it? %old% stays as it is."));
	text.ReplaceAll("%old%", BPath(fProjectFilePath.String()).Leaf());
	text.ReplaceAll("%new%", BPath(path).Leaf());
	BAlert* alert = new (std::nothrow) BAlert(
		B_TRANSLATE("Project File Exists"), text.String(),
		B_TRANSLATE("Replace"), B_TRANSLATE("Cancel"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert != NULL) {
		alert->SetShortcut(1, B_ESCAPE);
		if (alert->Go() == 0)
			return true;
	}

	_Log(B_TRANSLATE("The project was not saved."));
	return false;
}


// Makes path, where the project was just saved in place of its .hcproj, the
// project's file: its breakpoints, the last project and the recent projects
// follow it.
void
MainWindow::_UseProjectFile(const char* path)
{
	BString line(B_TRANSLATE("Saved the project as %new%; %old% was left as "
		"it was."));
	line.ReplaceFirst("%new%", path);
	line.ReplaceFirst("%old%", fProjectFilePath.String());

	const std::vector<BreakpointStore::Breakpoint> breakpoints
		= fBreakpoints.All();
	fProjectFilePath = path;
	fBreakpoints.SetProject(path);
	for (const BreakpointStore::Breakpoint& breakpoint : breakpoints) {
		fBreakpoints.Set(breakpoint.path.String(), breakpoint.line);
		fBreakpoints.SetCondition(breakpoint.path.String(), breakpoint.line,
			breakpoint.condition.String());
	}
	_RefreshBreakpoints();

	SetProjectFileType(path);
	_ReportProject();
	_AddRecentPath(path);
	_Log(line.String());
}


// Whole seconds and the size, as the editor stamps its documents; a missing
// file gives a stamp that does not exist.
status_t
MainWindow::_ReadProjectStamp(HiLo::FileStamp& stamp) const
{
	stamp = HiLo::FileStamp();
	BNode node(fProjectFilePath.String());
	status_t status = node.InitCheck();
	if (status == B_ENTRY_NOT_FOUND)
		return B_OK;
	if (status != B_OK)
		return status;

	struct stat info;
	status = node.GetStat(&info);
	if (status != B_OK)
		return status;
	stamp.exists = true;
	stamp.modificationTime = (int64)info.st_mtime;
	stamp.size = info.st_size;
	return B_OK;
}


// The project in memory is saved after every edit, so it holds nothing the
// file lacks: a project file changed on disk, by a checkout, another
// program or a tab of its own, is reloaded without a question. A deleted
// one is reported once; the next project edit writes it again.
void
MainWindow::_CheckProjectFile()
{
	if (!fHasProject)
		return;

	HiLo::FileStamp current;
	if (_ReadProjectStamp(current) != B_OK || current == fProjectStamp)
		return;
	if (!current.exists) {
		fProjectStamp = current;
		BString line(B_TRANSLATE("The project file %path% was deleted on "
			"disk; the next change to the project writes it again."));
		line.ReplaceFirst("%path%", fProjectFilePath.String());
		_Log(line.String());
		return;
	}
	_ReloadProject();
}


// Before a save: when the file changed on disk since HiLo read or
// wrote it, the user chooses between the file, which drops the change just
// made in HiLo, and HiLo's version, which drops the other one.
// Reload is the default and the escape button. True when the save may go
// on.
bool
MainWindow::_ConfirmProjectOverwrite()
{
	HiLo::FileStamp current;
	if (_ReadProjectStamp(current) != B_OK || !current.exists
		|| !fProjectStamp.exists || current == fProjectStamp) {
		return true;
	}

	BString text(B_TRANSLATE("%name% was changed on disk since HiLo "
		"read it. Reload it and drop the change you just made, or overwrite "
		"it with HiLo's version?"));
	text.ReplaceFirst("%name%", BPath(fProjectFilePath.String()).Leaf());
	BAlert* alert = new (std::nothrow) BAlert(
		B_TRANSLATE("Project Changed on Disk"), text.String(),
		B_TRANSLATE("Overwrite"), B_TRANSLATE("Reload"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert != NULL) {
		alert->SetShortcut(1, B_ESCAPE);
		if (alert->Go() == 0)
			return true;
	}

	_ReloadProject();
	_Log(B_TRANSLATE("The project was reloaded from disk; the change was "
		"not saved."));
	return false;
}


// Takes the project file as it is on disk in place of the project in
// memory; open documents, the chat's conversation, the collapsed groups
// and the active scheme (while it exists) stay. A file that does not load
// leaves the project as it was and is not tried again until it changes.
void
MainWindow::_ReloadProject()
{
	HiLo::FileStamp stamp;
	_ReadProjectStamp(stamp);
	HiLo::Project project;
	std::string error;
	const bool loaded = HiLo::ProjectFile::Load(
		fProjectFilePath.String(), project, error);
	fProjectStamp = stamp;
	if (!loaded) {
		BString line(B_TRANSLATE("Could not reload the project \"%path%\": "
			"%error%"));
		line.ReplaceFirst("%path%", fProjectFilePath.String());
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return;
	}

	const std::vector<std::vector<std::string>> collapsed
		= fNavigator->ProjectNavigator()->CollapsedGroups();
	fProject = project;
	BString title(B_TRANSLATE("%name% \xE2\x80\x93 HiLo"));
	title.ReplaceFirst("%name%", fProject.name.c_str());
	SetTitle(title.String());
	// The name may have changed: the other windows' Window menus follow.
	_ReportProject();

	fNavigator->ProjectNavigator()->SetProject(fProject);
	fNavigator->ProjectNavigator()->SetCollapsedGroups(collapsed);
	fNavigator->FindNavigator()->SetProject(fProject);
	fNavigator->SymbolsNavigator()->SetProject(fProject);
	fNavigator->SourceControlNavigator()->Refresh();
	// The same project directory: the conversation stays.
	fNavigator->ChatNavigator()->SetProject(fProject);
	_RefreshSchemes(fActiveScheme);
	_SetTestsProject();
	ProjectEditorView* editor = fEditor->ProjectEditor();
	if (editor != NULL)
		editor->SetProject(fProject);
	if (!fInspectorPath.IsEmpty())
		_ShowInspectorFile(fInspectorPath.String());

	BString line(B_TRANSLATE("The project file %path% changed on disk and "
		"was reloaded."));
	line.ReplaceFirst("%path%", fProjectFilePath.String());
	_Log(line.String());
}


void
MainWindow::_RefreshProjectTree()
{
	fNavigator->ProjectNavigator()->SetProject(fProject);
}


const HiLo::Group*
MainWindow::_FindGroup(const std::vector<std::string>& path) const
{
	const HiLo::Group* group = &fProject.rootGroup;
	for (const std::string& name : path) {
		const HiLo::Group* child = NULL;
		for (const HiLo::Group& candidate : group->groups) {
			if (candidate.name == name) {
				child = &candidate;
				break;
			}
		}
		if (child == NULL)
			return NULL;
		group = child;
	}
	return group;
}


// The target new files join: the active scheme's, else the first one.
std::string
MainWindow::_DefaultTargetName() const
{
	HiLo::Scheme scheme;
	if (_ActiveScheme(scheme))
		return scheme.targetName;
	if (!fProject.targets.empty())
		return fProject.targets.front().name;
	return std::string();
}


// The prompt answers with the group that was selected when it opened.
void
MainWindow::_PromptName(uint32 what, const char* title)
{
	if (!fHasProject)
		return;

	BMessage message(what);
	for (const std::string& component
			: fNavigator->ProjectNavigator()->SelectedGroupPath()) {
		message.AddString("group", component.c_str());
	}

	NamePromptWindow* window = new (std::nothrow) NamePromptWindow(title,
		B_TRANSLATE("Name:"), message, BMessenger(this));
	if (window != NULL)
		window->Show();
}


// Names are paths relative to the project directory; intermediate
// directories are created, an existing file is never overwritten.
void
MainWindow::_CreateFile(const char* name,
	const std::vector<std::string>& group)
{
	if (!fHasProject)
		return;

	BString relativePath(name);
	bool valid = !relativePath.IsEmpty() && relativePath[0] != '/'
		&& relativePath.FindLast('/') != relativePath.Length() - 1;
	BString component;
	for (int32 start = 0; valid && start <= relativePath.Length();) {
		int32 end = relativePath.FindFirst('/', start);
		if (end < 0)
			end = relativePath.Length();
		relativePath.CopyInto(component, start, end - start);
		valid = component != ".." && component != "." && component != "";
		start = end + 1;
	}
	if (!valid) {
		BString line(B_TRANSLATE("\"%name%\" is not a valid file name."));
		line.ReplaceFirst("%name%", name);
		_Log(line.String());
		return;
	}

	BPath path(fProject.directory.c_str(), relativePath.String());
	BPath parent;
	status_t status = path.InitCheck();
	if (status == B_OK)
		status = path.GetParent(&parent);
	if (status == B_OK)
		status = create_directory(parent.Path(), 0755);
	if (status == B_OK) {
		BFile file(path.Path(),
			B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
		status = file.InitCheck();
	}
	if (status != B_OK) {
		BString line(B_TRANSLATE("Could not create \"%path%\": %error%"));
		line.ReplaceFirst("%path%", relativePath.String());
		line.ReplaceFirst("%error%", strerror(status));
		_Log(line.String());
		return;
	}

	std::string error;
	if (!HiLo::AddFile(fProject, relativePath.String(),
			_DefaultTargetName(), group, error)) {
		BString line(B_TRANSLATE("Could not add \"%path%\" to the project: "
			"%error%"));
		line.ReplaceFirst("%path%", relativePath.String());
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return;
	}
	if (!_SaveProject())
		return;

	_RefreshProjectTree();
	fNavigator->ProjectNavigator()->SelectFile(relativePath.String());

	entry_ref ref;
	if (get_ref_for_path(path.Path(), &ref) == B_OK)
		_OpenRef(ref);
}


void
MainWindow::_CreateGroup(const char* name,
	const std::vector<std::string>& parent)
{
	if (!fHasProject)
		return;

	std::string error;
	if (!HiLo::AddGroup(fProject, parent, name, error)) {
		BString line(B_TRANSLATE("Could not add group \"%name%\": %error%"));
		line.ReplaceFirst("%name%", name);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return;
	}
	if (!_SaveProject())
		return;

	_RefreshProjectTree();
	std::vector<std::string> path = parent;
	path.push_back(name);
	fNavigator->ProjectNavigator()->SelectGroup(path);
}


// Writes the target's sources under tests/<name>/ and lists them in the
// group Tests; _SaveProject() refreshes the Tests navigator.
void
MainWindow::_CreateUnitTestTarget(const char* name)
{
	if (!fHasProject)
		return;

	std::string error;
	if (!HiLo::CreateUnitTestTarget(fProject, name, error)) {
		BString line(B_TRANSLATE("Could not add unit-test target "
			"\"%name%\": %error%"));
		line.ReplaceFirst("%name%", name);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return;
	}
	if (!_SaveProject())
		return;

	_RefreshProjectTree();
	const std::vector<std::string> group = { "Tests" };
	fNavigator->ProjectNavigator()->SelectGroup(group);

	BString line(B_TRANSLATE("Added unit-test target %name%; install cppunit "
		"from HaikuPorts (pkgman install cppunit_devel) before building "
		"it."));
	line.ReplaceFirst("%name%", name);
	_Log(line.String());
}


void
MainWindow::_ShowAddFilesPanel()
{
	if (!fHasProject)
		return;

	if (fAddFilesPanel == NULL) {
		BMessenger target(this);
		fAddFilesPanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL, &target,
			NULL, B_FILE_NODE, true);
		if (fAddFilesPanel == NULL) {
			_Log(B_TRANSLATE("Could not create the file panel."));
			return;
		}
		BWindow* window = fAddFilesPanel->Window();
		if (window != NULL && window->Lock()) {
			window->SetTitle(B_TRANSLATE("Add Files to Project"));
			window->Unlock();
		}
	}

	BMessage message(kMsgAddFilesChosen);
	for (const std::string& component
			: fNavigator->ProjectNavigator()->SelectedGroupPath()) {
		message.AddString("group", component.c_str());
	}
	fAddFilesPanel->SetMessage(&message);
	fAddFilesPanel->SetPanelDirectory(fProject.directory.c_str());
	fAddFilesPanel->Show();
}


// Files outside the project directory are refused: project paths are
// relative.
void
MainWindow::_AddFiles(BMessage* message)
{
	if (!fHasProject)
		return;

	std::vector<std::string> group;
	const char* component;
	for (int32 i = 0; message->FindString("group", i, &component) == B_OK;
			i++) {
		group.push_back(component);
	}

	std::string lastAdded;
	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
		BPath path(&ref);
		std::string relativePath;
		if (path.InitCheck() != B_OK
			|| !HiLo::RelativeProjectPath(fProject, path.Path(),
				relativePath)) {
			BString line(B_TRANSLATE("\"%path%\" is outside the project "
				"directory."));
			line.ReplaceFirst("%path%",
				path.InitCheck() == B_OK ? path.Path() : ref.name);
			_Log(line.String());
			continue;
		}

		std::string error;
		if (!HiLo::AddFile(fProject, relativePath,
				_DefaultTargetName(), group, error)) {
			BString line(B_TRANSLATE("Could not add \"%path%\" to the "
				"project: %error%"));
			line.ReplaceFirst("%path%", relativePath.c_str());
			line.ReplaceFirst("%error%", error.c_str());
			_Log(line.String());
			continue;
		}
		lastAdded = relativePath;
	}

	if (lastAdded.empty() || !_SaveProject())
		return;

	_RefreshProjectTree();
	fNavigator->ProjectNavigator()->SelectFile(lastAdded.c_str());
}


// Only the reference goes; the file stays on disk.
void
MainWindow::_RemoveSelectedFile()
{
	ProjectItem* item = fNavigator->ProjectNavigator()->SelectedItem();
	if (!fHasProject || item == NULL || item->IsGroup())
		return;

	const std::string relativePath = item->RelativePath();
	const std::vector<std::string> group = item->GroupPath();
	if (!HiLo::RemoveFile(fProject, relativePath)) {
		BString line(B_TRANSLATE("\"%path%\" is not in the project."));
		line.ReplaceFirst("%path%", relativePath.c_str());
		_Log(line.String());
		return;
	}
	if (!_SaveProject())
		return;

	_RefreshProjectTree();
	fNavigator->ProjectNavigator()->SelectGroup(group);
}


void
MainWindow::_DeleteSelectedGroup()
{
	ProjectItem* item = fNavigator->ProjectNavigator()->SelectedItem();
	if (!fHasProject || item == NULL || !item->IsGroup() || item->IsRoot())
		return;

	const std::vector<std::string> path = item->GroupPath();
	const HiLo::Group* group = _FindGroup(path);
	if (group != NULL && (!group->files.empty() || !group->groups.empty())) {
		_Log(B_TRANSLATE("Group is not empty."));
		return;
	}

	std::string error;
	if (!HiLo::RemoveGroup(fProject, path, error)) {
		BString line(B_TRANSLATE("Could not delete the group: %error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return;
	}
	if (!_SaveProject())
		return;

	_RefreshProjectTree();
	std::vector<std::string> parent = path;
	parent.pop_back();
	fNavigator->ProjectNavigator()->SelectGroup(parent);
}


void
MainWindow::_ToggleTargetMembership(BMessage* message)
{
	const char* path;
	const char* target;
	bool member;
	if (!fHasProject || message->FindString("path", &path) != B_OK
		|| message->FindString("target", &target) != B_OK
		|| message->FindBool("member", &member) != B_OK) {
		return;
	}

	std::string error;
	if (!HiLo::SetTargetMembership(fProject, path, target, member,
			error)) {
		BString line(B_TRANSLATE("Could not change the membership of "
			"\"%path%\": %error%"));
		line.ReplaceFirst("%path%", path);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
	} else
		_SaveProject();

	// Shows the model's state, also after a refused change.
	if (!fInspectorPath.IsEmpty())
		_ShowInspectorFile(BString(fInspectorPath).String());
}


// A single click on a file shows it in the Inspector; a group shows
// nothing.
void
MainWindow::_NavigatorSelectionChanged()
{
	ProjectItem* item = fNavigator->ProjectNavigator()->SelectedItem();
	if (item == NULL || item->IsGroup()) {
		fInspectorPath = "";
		fInspector->Clear();
		return;
	}

	BPath path(fProject.directory.c_str(), item->RelativePath());
	if (path.InitCheck() == B_OK)
		_ShowInspectorFile(path.Path());
}


// Shows the file, and its target membership when it is in the project.
void
MainWindow::_ShowInspectorFile(const char* path)
{
	fInspectorPath = path;

	entry_ref ref;
	if (get_ref_for_path(path, &ref) == B_OK)
		fInspector->SetFile(ref);
	else
		fInspector->Clear();

	std::string relativePath;
	if (fHasProject
		&& HiLo::RelativeProjectPath(fProject, path, relativePath))
		fInspector->SetProjectFile(&fProject, relativePath.c_str());
	else
		fInspector->SetProjectFile(NULL, NULL);
}


void
MainWindow::_ShowProjectEditor()
{
	if (!fHasProject)
		return;

	ProjectEditorView* editor = fEditor->ProjectEditor();
	if (editor == NULL) {
		editor = new (std::nothrow) ProjectEditorView();
		if (editor == NULL) {
			_Log(B_TRANSLATE("Could not create the project editor."));
			return;
		}
	}
	fEditor->ShowProjectEditor(editor, fProject.name.c_str());
	editor->SetProject(fProject);
}


static std::vector<std::string>
SplitWords(const char* text)
{
	std::vector<std::string> words;
	std::string word;
	for (const char* c = text; ; c++) {
		if (*c == '\0' || *c == ' ' || *c == '\t' || *c == '\n') {
			if (!word.empty())
				words.push_back(word);
			word.clear();
			if (*c == '\0')
				break;
		} else
			word += *c;
	}
	return words;
}


// An empty value unsets a build setting.
static void
StoreSetting(HiLo::Settings& settings, const char* name,
	const char* value)
{
	if (value[0] == '\0')
		settings.erase(name);
	else
		settings[name] = value;
}


// Applies one committed field of the project editor to the model and
// saves the project file.
void
MainWindow::_ApplyBuildSetting(BMessage* message)
{
	const char* targetName;
	const char* scope;
	const char* setting;
	const char* value;
	if (!fHasProject || message->FindString("target", &targetName) != B_OK
		|| message->FindString("scope", &scope) != B_OK
		|| message->FindString("setting", &setting) != B_OK
		|| message->FindString("value", &value) != B_OK) {
		return;
	}

	HiLo::Target* target = NULL;
	for (HiLo::Target& candidate : fProject.targets) {
		if (candidate.name == targetName)
			target = &candidate;
	}

	BString error;
	const BString scopeText(scope);
	if (scopeText.StartsWith("base:")) {
		HiLo::Configuration* configuration = NULL;
		for (HiLo::Configuration& candidate : fProject.configurations) {
			if (candidate.name == scope + strlen("base:"))
				configuration = &candidate;
		}
		if (configuration == NULL)
			error = B_TRANSLATE("unknown configuration");
		else
			StoreSetting(configuration->settings, setting, value);
	} else if (target == NULL) {
		error = B_TRANSLATE("unknown target");
	} else if (scopeText.StartsWith("configuration:")) {
		const std::string configuration = scope + strlen("configuration:");
		HiLo::Settings& settings
			= target->configurationSettings[configuration];
		StoreSetting(settings, setting, value);
		// No empty selector blocks in the project file.
		if (settings.empty())
			target->configurationSettings.erase(configuration);
	} else if (scopeText == "target") {
		if (strcmp(setting, "type") == 0) {
			if (!HiLo::TargetTypeFromName(value, target->type))
				error = B_TRANSLATE("unknown target type");
		} else if (strcmp(setting, "signature") == 0)
			target->signature = value;
		else if (strcmp(setting, "libraries") == 0)
			target->libraries = SplitWords(value);
		else if (strcmp(setting, "includes") == 0)
			target->includePaths = SplitWords(value);
		else if (strcmp(setting, "dependencies") == 0) {
			std::string dependencyError;
			if (!HiLo::SetDependencies(fProject, targetName,
					SplitWords(value), dependencyError)) {
				error = dependencyError.c_str();
			}
		}
		else
			StoreSetting(target->settings, setting, value);
	} else
		error = B_TRANSLATE("unknown scope");

	if (!error.IsEmpty()) {
		BString line(B_TRANSLATE("Could not change %setting%: %error%"));
		line.ReplaceFirst("%setting%", setting);
		line.ReplaceFirst("%error%", error.String());
		_Log(line.String());
	} else
		_SaveProject();

	ProjectEditorView* editor = fEditor->ProjectEditor();
	if (editor != NULL)
		editor->SetProject(fProject);
}


// Breakpoint toggles reach a running debugger at once.
void
MainWindow::_ToggleBreakpoint(const char* path, int32 line)
{
	if (line < 1)
		return;

	const bool on = fBreakpoints.Toggle(path, line);
	_RefreshBreakpoints();
	if (!fDebugging)
		return;

	if (on) {
		_SendDebugCommand(
			HiLo::DebugSession::BreakInsertCommand(path, line));
		return;
	}
	_DeleteBreakpoint(path, line);
}


// gdb may report the file as given or by its leaf name.
static bool
SameFile(const std::string& reported, const char* path)
{
	if (reported == path)
		return true;
	const char* leaf = strrchr(path, '/');
	return leaf != NULL && reported == leaf + 1;
}


void
MainWindow::_DeleteBreakpoint(const char* path, int32 line)
{
	fBreakpoints.Remove(path, line);
	_RefreshBreakpoints();
	if (!fDebugging)
		return;

	for (const HiLo::Breakpoint& breakpoint
			: fDebugSession.Breakpoints()) {
		if (breakpoint.line == line && SameFile(breakpoint.file, path)) {
			_SendDebugCommand(HiLo::DebugSession::BreakDeleteCommand(
				breakpoint.number));
		}
	}
}


void
MainWindow::_DeleteAllBreakpoints()
{
	if (fDebugging) {
		for (const HiLo::Breakpoint& breakpoint
				: fDebugSession.Breakpoints()) {
			_SendDebugCommand(HiLo::DebugSession::BreakDeleteCommand(
				breakpoint.number));
		}
	}
	fBreakpoints.Clear();
	_RefreshBreakpoints();
}


// Without an expression, the current editor's selection is added, when it
// is on one line; either way the Watches tab is shown.
void
MainWindow::_AddWatch(const char* expression)
{
	BString text(expression != NULL ? expression : "");
	if (expression == NULL) {
		DocumentView* document = fEditor->CurrentDocument();
		if (document != NULL) {
			int32 start;
			int32 end;
			document->TextView()->GetSelection(&start, &end);
			text.SetTo(document->TextView()->Text() + start, end - start);
			if (text.FindFirst('\n') >= 0)
				text = "";
		}
	}
	text.Trim();

	fCenterSplit->SetItemCollapsed(kDebugAreaPane, false);
	_UpdatePaneButtons();
	fDebugArea->ShowWatches();
	if (text.IsEmpty())
		return;
	for (const std::string& watch : fWatches) {
		if (watch == text.String())
			return;
	}
	fWatches.push_back(text.String());
	_ApplyWatches();
}


void
MainWindow::_RemoveWatch(int32 index)
{
	if (index < 0 || index >= (int32)fWatches.size())
		return;
	fWatches.erase(fWatches.begin() + index);
	_ApplyWatches();
}


// Stores the expressions and gives them to a running session; the rows
// come back with the Watches event when gdb has to be asked.
void
MainWindow::_ApplyWatches()
{
	if (fHasProject)
		fSettings->SetWatches(fProjectFilePath.String(), fWatches);
	if (fDebugging) {
		const std::vector<std::string> commands
			= fDebugSession.SetWatches(fWatches);
		for (const std::string& command : commands)
			_SendDebugCommand(command);
		if (!commands.empty())
			return;
	}
	_ShowWatches();
}


// The session's rows while the program is stopped and they match the
// expressions, else the expressions alone.
void
MainWindow::_ShowWatches()
{
	if (fDebugging && fDebugSession.State() == HiLo::DebugState::Stopped) {
		const std::vector<HiLo::Variable>& rows = fDebugSession.Watches();
		size_t roots = 0;
		for (const HiLo::Variable& row : rows) {
			if (row.depth == 0)
				roots++;
		}
		if (roots == fWatches.size()) {
			fDebugArea->SetWatches(rows);
			return;
		}
	}

	std::vector<HiLo::Variable> rows;
	for (const std::string& expression : fWatches) {
		HiLo::Variable row;
		row.name = expression;
		rows.push_back(row);
	}
	fDebugArea->SetWatches(rows);
}


// add: the line may have no breakpoint yet; it gets one only with OK.
void
MainWindow::_EditBreakpointCondition(const char* path, int32 line, bool add)
{
	if (path[0] == '\0' || line < 1)
		return;
	const bool exists = fBreakpoints.LinesFor(path).count(line) > 0;
	if (!exists && !add)
		return;

	BMessage message(kMsgSetBreakpointCondition);
	message.AddString("path", path);
	message.AddInt32("line", line);
	message.AddBool("add", add);

	BString title(B_TRANSLATE("Condition for %location%"));
	BString location(HiLo::BreakpointDisplayPath(path,
		fProject.directory).c_str());
	location << ":" << line;
	title.ReplaceFirst("%location%", location.String());
	NamePromptWindow* window = new (std::nothrow) NamePromptWindow(
		title.String(), B_TRANSLATE("Stop only when:"), message,
		BMessenger(this), fBreakpoints.ConditionFor(path, line).String(),
		true);
	if (window != NULL)
		window->Show();
}


// A running debugger gets the new condition at once: a new breakpoint with
// it, or the condition of the breakpoint it has there.
void
MainWindow::_SetBreakpointCondition(const char* path, int32 line,
	const char* condition, bool add)
{
	if (path[0] == '\0' || line < 1)
		return;
	bool added = false;
	if (fBreakpoints.LinesFor(path).count(line) == 0) {
		if (!add)
			return;
		fBreakpoints.Set(path, line);
		added = true;
	}
	fBreakpoints.SetCondition(path, line, condition);
	_RefreshBreakpoints();
	if (!fDebugging)
		return;

	const std::string tidy = fBreakpoints.ConditionFor(path, line).String();
	if (added) {
		_SendDebugCommand(
			HiLo::DebugSession::BreakInsertCommand(path, line, tidy));
		return;
	}
	for (const HiLo::Breakpoint& breakpoint
			: fDebugSession.Breakpoints()) {
		if (breakpoint.line == line && SameFile(breakpoint.file, path)) {
			_SendDebugCommand(HiLo::DebugSession::BreakConditionCommand(
				breakpoint.number, tidy));
		}
	}
}


// Shows the open project's breakpoints in the navigator and the open
// documents.
void
MainWindow::_ShowBreakpoints()
{
	fNavigator->BreakpointsNavigator()->SetBreakpoints(fBreakpoints.All(),
		fProject.directory.c_str());
	for (int32 i = 0; i < fEditor->CountDocuments(); i++) {
		DocumentView* document = fEditor->DocumentAt(i);
		if (document->CurrentPath() != NULL) {
			document->SetBreakpointLines(
				fBreakpoints.LinesFor(document->CurrentPath()));
		}
	}
}


// Shows the store and saves it. Only this window's project is replaced in
// the stored breakpoints, which other windows may have changed since this
// one read them; stored ones that cannot be read are overwritten.
void
MainWindow::_RefreshBreakpoints()
{
	_ShowBreakpoints();

	if (!fSettings->Lock())
		return;
	BMessage archive;
	BreakpointStore merged;
	merged.SetProject(fHasProject ? fProjectFilePath.String() : "");
	status_t status = merged.Load(fSettings->Breakpoints());
	if (status == B_OK) {
		merged.Clear();
		for (const BreakpointStore::Breakpoint& breakpoint
				: fBreakpoints.All()) {
			merged.Set(breakpoint.path.String(), breakpoint.line);
			merged.SetCondition(breakpoint.path.String(), breakpoint.line,
				breakpoint.condition.String());
		}
		status = merged.Save(archive);
	} else
		status = fBreakpoints.Save(archive);
	if (status == B_OK) {
		fSettings->SetBreakpoints(archive);
		status = fSettings->Save();
	}
	fSettings->Unlock();
	if (status != B_OK) {
		BString line(B_TRANSLATE("Could not save the breakpoints: %error%"));
		line.ReplaceFirst("%error%", strerror(status));
		_Log(line.String());
	}
}


void
MainWindow::_SelectBreakpoint(int32 index)
{
	BreakpointItem* item
		= fNavigator->BreakpointsNavigator()->BreakpointAt(index);
	if (item != NULL)
		_ShowSourceLine(item->Path(), item->Line());
}


// Typed lines go to the process that is running: the debugger (which
// shares its stdin with the program) or the product started by Run.
void
MainWindow::_ConsoleInput(const char* text)
{
	BuildRunner* runner = NULL;
	if (fDebugging)
		runner = fDebugRunner;
	else if (fAction != kNoAction)
		runner = fBuildRunner;
	if (runner == NULL) {
		_Log(B_TRANSLATE("No process is running."));
		return;
	}

	BString echo("> ");
	echo << text;
	_Log(echo.String());
	if (!runner->WriteLine(text))
		_Log(B_TRANSLATE("The process does not accept input."));
}


// Starts gdb on the product that was just built, sets the open project's
// breakpoints and runs the program.
void
MainWindow::_StartDebugging()
{
	const HiLo::Scheme& scheme = fActionScheme;
	const HiLo::Target* target = fProject.FindTarget(scheme.targetName);
	const HiLo::Configuration* configuration = fProject.FindConfiguration(
		scheme.ConfigurationName(HiLo::SchemeAction::Debug));
	if (target == NULL || configuration == NULL || fDebugRunner == NULL)
		return;
	if (!_CheckLaunchable(*target))
		return;

	HiLo::BuildPlanner planner;
	HiLo::Command command = HiLo::DebugSession::LaunchCommand("gdb",
		planner.RunCommand(fProject, scheme, HiLo::SchemeAction::Debug));

	fDebugSession = HiLo::DebugSession();
	// Made at the first stop.
	fDebugSession.SetWatches(fWatches);
	fDebugExecFailed = false;
	fDebugStoppedOnce = false;

	std::string error;
	if (fDebugRunner->Start(command, kMsgDebugFinished, error, true,
			kMsgDebugOutput) != B_OK) {
		BString line(B_TRANSLATE("Could not start the debugger: %error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(ReadyText());
		return;
	}

	fDebugging = true;
	fDebugArea->SetDebugVisible(true);
	_UpdateStopButton();
	fDebugTargetName = target->name.c_str();
	for (const std::string& setup : HiLo::DebugSession::SetupCommands())
		_SendDebugCommand(setup);
	for (const BreakpointStore::Breakpoint& breakpoint : fBreakpoints.All()) {
		_SendDebugCommand(HiLo::DebugSession::BreakInsertCommand(
			breakpoint.path.String(), breakpoint.line,
			breakpoint.condition.String()));
	}
	_SendDebugCommand(HiLo::DebugSession::RunCommand());

	BString activity(B_TRANSLATE("Debugging %target%"));
	activity.ReplaceFirst("%target%", fDebugTargetName.String());
	fToolBar->SetActivity(activity.String());
	_UpdateDebugControls();
}


void
MainWindow::_SendDebugCommand(const std::string& command)
{
	if (fDebugging && !fDebugRunner->WriteLine(command.c_str()))
		_Log(B_TRANSLATE("Could not send a command to gdb."));
}


void
MainWindow::_DebugOutput(const char* line)
{
	// The process runner reports a failed exec through the output.
	if (strstr(line, "cannot execute 'gdb'") != NULL)
		fDebugExecFailed = true;

	for (const HiLo::DebugEvent& event : fDebugSession.HandleLine(line))
		_HandleDebugEvent(event);

	// gdb stays when its program exits: once the line's commands are sent,
	// it is asked to exit, and the session ends in _DebugFinished().
	if (fDebugging && fDebugStopTimer == NULL
		&& fDebugSession.State() == HiLo::DebugState::Exited) {
		_StopDebugging();
	}
}


void
MainWindow::_HandleDebugEvent(const HiLo::DebugEvent& event)
{
	typedef HiLo::DebugEvent::Kind Kind;

	switch (event.kind) {
		case Kind::StateChanged:
			// Like Xcode, variables and frames are blank while running; the
			// execution marker stays until the next stop replaces it.
			if (event.state == HiLo::DebugState::Running) {
				fToolBar->SetActivity(B_TRANSLATE("Running"));
				fDebugArea->ClearVariables();
				_ShowWatches();
				fNavigator->DebugNavigator()->Clear();
				_ClearDebugState();
			}
			_UpdateDebugControls();
			break;

		case Kind::StoppedAt:
		{
			const HiLo::StackFrame& frame = event.frame;
			BString activity;
			if (!frame.file.empty()) {
				DocumentView* document
					= _ShowSourceLine(frame.file, frame.line) == B_OK
						? fEditor->CurrentDocument() : NULL;
				_SetExecutionMarker(document != NULL
					? document->CurrentPath() : NULL, frame.line);

				const size_t slash = frame.file.rfind('/');
				activity = B_TRANSLATE("Paused at %file%:%line%");
				activity.ReplaceFirst("%file%", frame.file.c_str()
					+ (slash == std::string::npos ? 0 : slash + 1));
				activity.ReplaceFirst("%line%",
					NumberText(frame.line).String());
			} else {
				_SetExecutionMarker(NULL, 0);
				activity = B_TRANSLATE("Paused");
			}
			fToolBar->SetActivity(activity.String());

			_SendDebugCommand(HiLo::DebugSession::FramesCommand());
			_SendDebugCommand(HiLo::DebugSession::VariablesCommand());
			_RefreshDebugState();
			if (!fDebugStoppedOnce) {
				fDebugStoppedOnce = true;
				fMainSplit->SetItemCollapsed(kNavigatorPane, false);
				_UpdatePaneButtons();
				fNavigator->ShowNavigator(kDebugNavigator);
			}
			_UpdateDebugControls();
			break;
		}

		case Kind::Frames:
			fNavigator->DebugNavigator()->SetFrames(event.frames);
			break;

		case Kind::Variables:
			fDebugArea->SetVariables(event.variables);
			break;

		case Kind::Watches:
			fDebugArea->SetWatches(event.variables);
			break;

		case Kind::Threads:
			fDebugArea->SetThreads(event.threads);
			break;

		case Kind::ThreadSelected:
			// As for a frame chosen in the Debug navigator, the source is
			// shown and the execution marker stays; the frames, locals,
			// registers and memory become the thread's.
			if (!event.frame.file.empty())
				_ShowSourceLine(event.frame.file, event.frame.line);
			_SendDebugCommand(HiLo::DebugSession::FramesCommand());
			_SendDebugCommand(HiLo::DebugSession::VariablesCommand());
			_RefreshDebugState();
			break;

		case Kind::Registers:
			fDebugArea->SetRegisters(event.registers);
			break;

		case Kind::Memory:
			fDebugArea->SetMemory(event.memory);
			break;

		case Kind::Command:
			_SendDebugCommand(event.text);
			break;

		case Kind::Console:
		{
			BString text(event.text.c_str());
			while (text.EndsWith("\n"))
				text.Truncate(text.Length() - 1);
			_Log(text.String());
			break;
		}

		case Kind::TargetOutput:
			// A harmless message gdb prints when it starts the target.
			if (event.text != "setpgrp failed in child: No such process")
				_Log(event.text.c_str());
			break;

		case Kind::Error:
		{
			BString line(B_TRANSLATE("gdb: %message%"));
			line.ReplaceFirst("%message%", event.text.c_str());
			_Log(line.String());
			break;
		}

		case Kind::Exited:
		{
			BString line(B_TRANSLATE("Program exited with code %code%."));
			line.ReplaceFirst("%code%", NumberText(event.exitCode).String());
			_Log(line.String());
			_SetExecutionMarker(NULL, 0);
			fDebugArea->ClearVariables();
			_ShowWatches();
			fNavigator->DebugNavigator()->Clear();
			_ClearDebugState();
			_UpdateDebugControls();
			break;
		}

		case Kind::BreakpointSet:
		case Kind::BreakpointDeleted:
			break;
	}
}


void
MainWindow::_DebugFinished(int32 exitCode)
{
	if (fDebugExecFailed || exitCode == 127)
		_Log(B_TRANSLATE("gdb not found. Install it with: pkgman install gdb"));

	delete fDebugStopTimer;
	fDebugStopTimer = NULL;
	fDebugging = false;
	fDebugArea->SetDebugVisible(false);
	_UpdateStopButton();
	fDebugSession = HiLo::DebugSession();
	_SetExecutionMarker(NULL, 0);
	fDebugArea->ClearVariables();
	_ShowWatches();
	fNavigator->DebugNavigator()->Clear();
	_ClearDebugState();
	_UpdateDebugControls();
	fToolBar->SetActivity(ReadyText());
}


// Asks gdb to exit and kills it if it has not after a grace period.
void
MainWindow::_StopDebugging()
{
	if (!fDebugging)
		return;

	// A running target first has to stop: gdb only reads the exit command
	// then. SIGINT goes to the inferior alone, since gdb shares its group.
	if (fDebugSession.State() == HiLo::DebugState::Running) {
		const pid_t inferior = fDebugSession.InferiorPid();
		if (inferior != 0)
			fDebugRunner->InterruptChild(inferior);
	}
	_SendDebugCommand(HiLo::DebugSession::ExitCommand());
	delete fDebugStopTimer;
	BMessage timeout(kMsgDebugStopTimeout);
	fDebugStopTimer = new (std::nothrow) BMessageRunner(BMessenger(this),
		&timeout, 2000000, 1);
}


// Shows the frame's source without moving the execution marker.
void
MainWindow::_SelectDebugFrame(int32 index)
{
	const HiLo::StackFrame* frame
		= fNavigator->DebugNavigator()->FrameAt(index);
	if (frame == NULL || !fDebugging)
		return;

	fDebugSession.SelectFrame(frame->level);
	_SendDebugCommand(
		HiLo::DebugSession::SelectFrameCommand(frame->level));
	_SendDebugCommand(HiLo::DebugSession::VariablesCommand());
	// The registers are the selected frame's.
	for (const std::string& command : fDebugSession.RegisterCommands())
		_SendDebugCommand(command);
	if (!frame->file.empty())
		_ShowSourceLine(frame->file, frame->line);
}


// A thread chosen in the debug area's Threads tab; the current one is
// chosen when the list is filled, and is ignored.
void
MainWindow::_SelectDebugThread(int32 index)
{
	const HiLo::DebugThread* thread = fDebugArea->ThreadAt(index);
	if (thread == NULL || !fDebugging
		|| fDebugSession.State() != HiLo::DebugState::Stopped
		|| thread->id == fDebugSession.CurrentThreadId()) {
		return;
	}

	_SendDebugCommand(HiLo::DebugSession::SelectThreadCommand(thread->id));
}


// The memory at the Memory tab's address, while the program is paused and
// the address is not empty.
void
MainWindow::_ReadDebugMemory()
{
	const BString expression = fDebugArea->MemoryExpression();
	if (!fDebugging || fDebugSession.State() != HiLo::DebugState::Stopped
		|| expression.IsEmpty()) {
		return;
	}

	_SendDebugCommand(fDebugSession.ReadMemoryCommand(expression.String(),
		kDebugMemoryBytes));
}


// At a stop or after another thread was selected: the threads, the
// selected frame's registers and the memory at the Memory tab's address.
void
MainWindow::_RefreshDebugState()
{
	fDebugArea->SetPaused(true);
	_SendDebugCommand(HiLo::DebugSession::ThreadsCommand());
	for (const std::string& command : fDebugSession.RegisterCommands())
		_SendDebugCommand(command);
	_ReadDebugMemory();
}


// While the program runs and after it ended, as the Variables pane is.
void
MainWindow::_ClearDebugState()
{
	fDebugArea->ClearThreadsAndRegisters();
	fDebugArea->SetPaused(false);
}


// Opens the file (relative paths are taken from the project directory)
// and selects the 1-based line.
status_t
MainWindow::_ShowSourceLine(const std::string& file, int32 line)
{
	BPath path;
	if (!file.empty() && file[0] == '/')
		path.SetTo(file.c_str());
	else
		path.SetTo(fProject.directory.c_str(), file.c_str());

	entry_ref ref;
	status_t status = path.InitCheck();
	if (status == B_OK)
		status = get_ref_for_path(path.Path(), &ref);
	if (status != B_OK) {
		BString text(B_TRANSLATE("Could not open \"%path%\": %error%"));
		text.ReplaceFirst("%path%", file.c_str());
		text.ReplaceFirst("%error%", strerror(status));
		_Log(text.String());
		return status;
	}

	status = _OpenRef(ref);
	if (status == B_OK)
		fEditor->GoToLine(line);
	return status;
}


// Marks the line in the document of that path and clears every other one.
void
MainWindow::_SetExecutionMarker(const char* path, int32 line)
{
	for (int32 i = 0; i < fEditor->CountDocuments(); i++) {
		DocumentView* document = fEditor->DocumentAt(i);
		const char* documentPath = document->CurrentPath();
		const bool here = path != NULL && documentPath != NULL
			&& strcmp(path, documentPath) == 0;
		document->SetExecutionLine(here ? line : 0);
	}
}


void
MainWindow::_UpdateDebugControls()
{
	const HiLo::DebugState state = fDebugSession.State();
	fDebugArea->SetDebugControlsEnabled(
		fDebugging && state == HiLo::DebugState::Stopped,
		fDebugging && state == HiLo::DebugState::Running);
}


// After a project was opened or closed: the remembered scheme, stored or
// default, or the first one.
void
MainWindow::_SetSchemes()
{
	_RefreshSchemes(fSettings->LastScheme());
}


// Fills the tool bar pop-up and the Product > Scheme menu with the
// project's available schemes and selects activeName, or the first scheme
// when it is gone.
void
MainWindow::_RefreshSchemes(BString activeName)
{
	fSchemes.clear();
	if (fHasProject)
		fSchemes = HiLo::AvailableSchemes(fProject);

	std::vector<std::string> names;
	for (const HiLo::SchemeEntry& entry : fSchemes)
		names.push_back(entry.scheme.name);
	fToolBar->SetSchemes(names);
	FillSchemeMenu(fSchemeMenu, names);
	fSchemeMenu->SetTargetForItems(this);
	fSchemeMenu->Superitem()->SetEnabled(fHasProject);

	fActiveScheme = "";
	HiLo::Scheme scheme;
	if (HiLo::FindAvailableScheme(fProject, activeName.String(),
			scheme)) {
		_SelectScheme(activeName.String());
	} else if (!names.empty())
		_SelectScheme(names.front().c_str());
}


void
MainWindow::_SelectScheme(const char* name)
{
	// Copied first: name may point into the settings being replaced below.
	fActiveScheme = name;
	HiLo::Scheme scheme;
	bool stored = false;
	_ActiveScheme(scheme, &stored);
	fToolBar->SetActiveScheme(fActiveScheme.String(), stored);
	MarkActiveScheme(fSchemeMenu, fActiveScheme.String(), stored);
	fSettings->SetLastScheme(fActiveScheme.String());
	// Opening, reloading or saving the project comes here too.
	_UpdateLanguageServers();
}


// The active scheme, from the schemes the selector lists.
bool
MainWindow::_ActiveScheme(HiLo::Scheme& scheme, bool* stored) const
{
	if (fActiveScheme.IsEmpty())
		return false;

	for (const HiLo::SchemeEntry& entry : fSchemes) {
		if (entry.scheme.name == fActiveScheme.String()) {
			scheme = entry.scheme;
			if (stored != NULL)
				*stored = entry.stored;
			return true;
		}
	}
	return false;
}


// Edit Scheme... on the active scheme, or New Scheme... on a new scheme for
// its target. Only one editor at a time: a second request brings it to the
// front.
void
MainWindow::_ShowSchemeEditor(bool newScheme)
{
	if (fSchemeEditorWindow.LockTarget()) {
		BLooper* looper = NULL;
		fSchemeEditorWindow.Target(&looper);
		BWindow* window = dynamic_cast<BWindow*>(looper);
		if (window != NULL)
			window->Activate();
		looper->Unlock();
		return;
	}

	HiLo::Scheme scheme;
	bool stored = false;
	if (!fHasProject || !_ActiveScheme(scheme, &stored)) {
		_Log(B_TRANSLATE("No scheme is selected."));
		return;
	}

	std::string originalName = scheme.name;
	if (newScheme) {
		scheme = HiLo::DefaultScheme(fProject, scheme.targetName);
		originalName.clear();
		stored = false;
	}

	SchemeEditorWindow* window = new (std::nothrow) SchemeEditorWindow(
		BMessenger(this), Frame(), fProject, scheme, originalName.c_str(),
		stored);
	if (window == NULL) {
		_Log(B_TRANSLATE("Could not create the scheme editor."));
		return;
	}
	fSchemeEditorWindow = BMessenger(window);
	window->Show();
}


void
MainWindow::_CloseSchemeEditor()
{
	if (fSchemeEditorWindow.IsValid())
		fSchemeEditorWindow.SendMessage(B_QUIT_REQUESTED);
	fSchemeEditorWindow = BMessenger();
}


static void
ShowSchemeAlert(const BString& text)
{
	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Scheme"),
		text.String(), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
		B_WARNING_ALERT);
	if (alert != NULL)
		alert->Go(NULL);
}


// The scheme editor's OK: the scheme is stored in the project file and
// becomes the active one, under its new name after a rename.
void
MainWindow::_SaveScheme(BMessage* message)
{
	if (!fHasProject)
		return;

	HiLo::Scheme scheme;
	SchemeEditorWindow::FindScheme(*message, scheme);
	const char* originalName = message->GetString("original", "");

	const HiLo::Project before = fProject;
	const BString beforeActive = fActiveScheme;
	std::string error;
	std::string savedName;
	if (!HiLo::SaveScheme(fProject, originalName, scheme, error,
			&savedName)) {
		BString text(B_TRANSLATE("The scheme cannot be saved: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		ShowSchemeAlert(text);
		return;
	}

	// _SaveProject() refreshes the selector with the saved scheme active.
	fActiveScheme = savedName.c_str();
	if (!_SaveProject()) {
		fProject = before;
		_RefreshSchemes(beforeActive);
		ShowSchemeAlert(B_TRANSLATE("The scheme could not be saved to the "
			"project file; the Console says why."));
		return;
	}

	BString line(B_TRANSLATE("Saved the scheme %name%."));
	line.ReplaceFirst("%name%", savedName.c_str());
	_Log(line.String());
}


// Delete Scheme asks first; a default scheme cannot be deleted.
void
MainWindow::_AskDeleteScheme()
{
	HiLo::Scheme scheme;
	bool stored = false;
	if (!fHasProject || !_ActiveScheme(scheme, &stored) || !stored)
		return;

	BString text(B_TRANSLATE("Delete the scheme \"%name%\" from the "
		"project?"));
	text.ReplaceFirst("%name%", scheme.name.c_str());
	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Delete Scheme"),
		text.String(), B_TRANSLATE("Cancel"), B_TRANSLATE("Delete"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL)
		return;
	alert->SetShortcut(0, B_ESCAPE);

	BMessage* reply = new (std::nothrow) BMessage(kMsgDeleteSchemeConfirmed);
	if (reply != NULL)
		reply->AddString("name", scheme.name.c_str());
	alert->Go(new (std::nothrow) BInvoker(reply, this));
}


// After the alert: the scheme's target falls back to its default scheme,
// which becomes the active one; the first scheme when the target has none.
void
MainWindow::_DeleteScheme(BMessage* message)
{
	const char* name = message->GetString("name", NULL);
	if (message->GetInt32("which", 0) != 1 || name == NULL || !fHasProject)
		return;

	const HiLo::Scheme* deleted = fProject.FindScheme(name);
	if (deleted == NULL)
		return;
	const std::string targetName = deleted->targetName;
	const std::string deletedName = name;
	// An editor left open on the deleted scheme would store it again on OK.
	_CloseSchemeEditor();

	const HiLo::Project before = fProject;
	const BString beforeActive = fActiveScheme;
	std::string error;
	if (!HiLo::RemoveScheme(fProject, deletedName, error)) {
		BString text(B_TRANSLATE("The scheme cannot be deleted: %error%"));
		text.ReplaceFirst("%error%", error.c_str());
		ShowSchemeAlert(text);
		return;
	}

	fActiveScheme = "";
	for (const HiLo::SchemeEntry& entry
			: HiLo::AvailableSchemes(fProject)) {
		if (entry.scheme.targetName == targetName) {
			fActiveScheme = entry.scheme.name.c_str();
			break;
		}
	}
	if (!_SaveProject()) {
		fProject = before;
		_RefreshSchemes(beforeActive);
		ShowSchemeAlert(B_TRANSLATE("The scheme could not be deleted from "
			"the project file; the Console says why."));
		return;
	}

	BString line(B_TRANSLATE("Deleted the scheme %name%."));
	line.ReplaceFirst("%name%", deletedName.c_str());
	_Log(line.String());
}


void
MainWindow::_InvokeNavigatorItem(int32 index)
{
	ProjectNavigatorView* navigator = fNavigator->ProjectNavigator();
	ProjectItem* item = navigator->ItemAt(index);
	if (item == NULL)
		return;

	if (item->IsRoot()) {
		_ShowProjectEditor();
		return;
	}
	if (item->IsGroup()) {
		navigator->ToggleExpanded(item);
		return;
	}

	_OpenProjectFile(item->RelativePath(), false);
}


// Text opens in the editor, and so does any file asText; other files, such
// as images or an application's documents, open in their preferred
// application.
void
MainWindow::_OpenProjectFile(const char* relativePath, bool asText)
{
	BPath path(fProject.directory.c_str(), relativePath);
	entry_ref ref;
	status_t status = path.InitCheck();
	if (status == B_OK)
		status = get_ref_for_path(path.Path(), &ref);
	if (status == B_OK && (asText
			|| HiLo::OpensInEditor(FileType(path.Path()).String()))) {
		_OpenRef(ref);
		return;
	}

	// Such as an image or an application's document: its preferred
	// application opens it, as a double-click in Tracker does.
	if (status == B_OK) {
		status = be_roster->Launch(&ref);
		if (status == B_OK || status == B_ALREADY_RUNNING)
			return;
	}

	BString line(B_TRANSLATE("Could not open \"%path%\": %error%"));
	line.ReplaceFirst("%path%", relativePath);
	line.ReplaceFirst("%error%", strerror(status));
	_Log(line.String());
}


void
MainWindow::_SelectIssue(int32 index)
{
	if (index < 0)
		return;

	IssueItem* item = fNavigator->IssuesNavigator()->IssueAt(index);
	// An error of make's own may have no file to open.
	if (item == NULL || item->Path()[0] == '\0')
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


// Opens the absolute "path" and selects "length" bytes from "column" on
// the 1-based "line", or the whole line when there is no column.
void
MainWindow::_OpenFileAtLine(BMessage* message)
{
	const char* path;
	int32 line;
	if (message->FindString("path", &path) != B_OK
		|| message->FindInt32("line", &line) != B_OK) {
		return;
	}

	entry_ref ref;
	status_t status = get_ref_for_path(path, &ref);
	if (status != B_OK) {
		BString text(B_TRANSLATE("Could not open \"%path%\": %error%"));
		text.ReplaceFirst("%path%", path);
		text.ReplaceFirst("%error%", strerror(status));
		_Log(text.String());
		return;
	}
	if (_OpenRef(ref) != B_OK)
		return;

	int32 column;
	if (message->FindInt32("column", &column) == B_OK)
		fEditor->SelectRange(line, column, message->GetInt32("length", 0));
	else
		fEditor->GoToLine(line);

	DocumentView* document = fEditor->CurrentDocument();
	if (message->GetBool("changes", false) && document != NULL)
		document->SetChangesVisible(true);
}


// Replaces in the editor, file by file, so that the edits stay unsaved
// until the user saves them; then the Find navigator searches again.
void
MainWindow::_ReplaceAll(BMessage* message)
{
	const char* query;
	const char* replacement;
	if (message->FindString("query", &query) != B_OK
		|| message->FindString("replacement", &replacement) != B_OK) {
		return;
	}
	const bool matchCase = message->GetBool("matchCase", false);
	const bool regex = message->GetBool("regex", false);

	int32 count = 0;
	int32 files = 0;
	const char* path;
	for (int32 i = 0; message->FindString("path", i, &path) == B_OK; i++) {
		entry_ref ref;
		status_t status = get_ref_for_path(path, &ref);
		if (status != B_OK) {
			BString line(B_TRANSLATE("Could not open \"%path%\": %error%"));
			line.ReplaceFirst("%path%", path);
			line.ReplaceFirst("%error%", strerror(status));
			_Log(line.String());
			continue;
		}
		// _OpenRef() logs its failures.
		if (_OpenRef(ref) != B_OK)
			continue;

		DocumentView* document = fEditor->CurrentDocument();
		if (document == NULL)
			continue;
		if (document->IsReadOnly()) {
			BString line(B_TRANSLATE(
				"\"%path%\" is open read-only and was left unchanged."));
			line.ReplaceFirst("%path%", path);
			_Log(line.String());
			continue;
		}
		const int32 replaced = document->TextView()->ReplaceAll(query,
			replacement, matchCase, regex);
		count += replaced;
		if (replaced > 0)
			files++;
	}

	const BString countText = PluralText(
		B_TRANSLATE("{0, plural, one{# occurrence} other{# occurrences}}"),
		count);
	const BString filesText = PluralText(
		B_TRANSLATE("{0, plural, one{# file} other{# files}}"), files);
	BString line(B_TRANSLATE_COMMENT("Replaced %occurrences% in %files%.",
		"Such as \"Replaced 3 occurrences in 2 files.\""));
	line.ReplaceFirst("%occurrences%", countText.String());
	line.ReplaceFirst("%files%", filesText.String());
	_Log(line.String());
	fNavigator->FindNavigator()->Search();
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


// The language servers follow the project and the active scheme's build
// configuration (for compile_commands.json); the documents open before the
// project was are sent once it is, and with resend again to servers that
// were just restarted.
void
MainWindow::_UpdateLanguageServers(bool resend)
{
	HiLo::Scheme scheme;
	const std::string configuration = fHasProject && _ActiveScheme(scheme)
		? scheme.ConfigurationName(HiLo::SchemeAction::Build)
		: std::string();
	std::string error;
	const bool changed = fLanguageServers->SetProject(
		fHasProject ? &fProject : NULL, configuration, error);
	_LogLanguageServer(error);
	if ((!changed && !resend) || !fHasProject)
		return;

	for (int32 i = 0; i < fEditor->CountDocuments(); i++) {
		std::string message;
		fLanguageServers->DocumentLoaded(fEditor->DocumentAt(i), message);
		_LogLanguageServer(message);
	}
}


// The documents' loads, edits, saves and closes go to the language servers;
// what they find becomes issues of their own and colours in the editor.
void
MainWindow::_LanguageServerMessage(BMessage* message)
{
	const char* path = message->GetString("path", "");
	DocumentView* document = path[0] != '\0'
		? fEditor->DocumentForPath(path) : NULL;
	std::string text;
	switch (message->what) {
		case kMsgDocumentLoaded:
			fLanguageServers->DocumentLoaded(document, text);
			break;

		case kMsgDocumentEdited:
			fLanguageServers->DocumentEdited(document, text);
			break;

		case kMsgDocumentSaved:
			fLanguageServers->DocumentSaved(document);
			break;

		case kMsgDocumentClosed:
			fLanguageServers->DocumentClosed(path);
			fNavigator->IssuesNavigator()->RemoveIssues(true, path);
			break;

		case kMsgLanguageServerState:
		{
			const char* server = message->GetString("server", "");
			const HiLo::LspSession::State state = (HiLo::LspSession::State)
				message->GetInt32("state", 0);
			if (state == HiLo::LspSession::State::Ready) {
				BString line(B_TRANSLATE(
					"The language server %server% is running."));
				line.ReplaceFirst("%server%", server);
				_Log(line.String());
				fLanguageServers->ServerReady(server);
			} else if (state == HiLo::LspSession::State::Failed) {
				BString line(B_TRANSLATE(
					"The language server %server% stopped: %reason%"));
				line.ReplaceFirst("%server%", server);
				line.ReplaceFirst("%reason%",
					message->GetString("reason", ""));
				_Log(line.String());
			}
			break;
		}

		case kMsgLanguageServerDiagnostics:
		{
			BString file;
			std::vector<HiLo::Diagnostic> diagnostics;
			if (!fLanguageServers->ReadDiagnostics(message, file, diagnostics))
				break;
			IssuesNavigatorView* issues = fNavigator->IssuesNavigator();
			issues->RemoveIssues(true, file.String());
			for (const HiLo::Diagnostic& diagnostic : diagnostics) {
				issues->AddIssue(new (std::nothrow) IssueItem(
					diagnostic.file.c_str(), diagnostic.line, diagnostic.column,
					diagnostic.severity, diagnostic.message.c_str(), true));
			}
			_UpdateAnnotations();
			break;
		}

		case kMsgLanguageServerTokens:
		{
			std::vector<HiLo::Token> tokens;
			if (fLanguageServers->ReadTokens(message, document, tokens))
				document->TextView()->SetSemanticTokens(tokens);
			break;
		}
	}
	_LogLanguageServer(text);
}


void
MainWindow::_LogLanguageServer(const std::string& message)
{
	if (message.empty())
		return;
	BString line(B_TRANSLATE("Language server: %message%"));
	line.ReplaceFirst("%message%", message.c_str());
	_Log(line.String());
}


// The servers chosen in the settings; a change stops the running ones and
// sends the open documents to the new ones.
void
MainWindow::_ApplyLanguageServerSettings()
{
	if (fLanguageServers->SetCommands(HiLo::ParseLanguageServerCommands(
			fSettings->LanguageServers().String()))) {
		_UpdateLanguageServers(true);
	}
}


// Asks the current document's language server about the caret (what as
// for LanguageServers::Ask()). Without a server that answers, Jump to
// Definition looks the name up in the Symbols navigator's index.
void
MainWindow::_AskLanguageServer(uint32 what)
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document == NULL || document->CurrentPath() == NULL)
		return;
	const SourceTextView* view = document->TextView();
	int32 start;
	int32 end;
	view->GetSelection(&start, &end);
	std::string message;
	const bool asked = fLanguageServers->Ask(document, start, what, message);
	_LogLanguageServer(message);
	if (asked)
		return;

	if (what == kMsgLanguageServerDefinition) {
		_JumpToSymbol(HiLo::ReferenceAt(
			std::string(view->Text(), view->TextLength()), start));
	} else if (what == kMsgLanguageServerCompletion)
		_Log(B_TRANSLATE("No language server completes this file."));
}


// The first place the server gave, its name selected; else the Symbols
// navigator's.
void
MainWindow::_ShowDefinition(const BMessage* message)
{
	const char* file;
	if (message->FindString("file", &file) != B_OK) {
		DocumentView* document
			= fEditor->DocumentForPath(message->GetString("path", ""));
		if (document == NULL)
			return;
		const SourceTextView* view = document->TextView();
		_JumpToSymbol(HiLo::ReferenceAt(
			std::string(view->Text(), view->TextLength()),
			message->GetInt32("offset", 0)));
		return;
	}

	const HiLo::LspPosition position = { message->GetInt32("line", 0),
		message->GetInt32("character", 0) };
	BMessage open(kMsgOpenFileAtLine);
	open.AddString("path", file);
	open.AddInt32("line", position.line + 1);
	_OpenFileAtLine(&open);

	DocumentView* document = fEditor->DocumentForPath(file);
	if (document == NULL)
		return;
	const SourceTextView* view = document->TextView();
	const std::string text(view->Text(), view->TextLength());
	const int32 offset = HiLo::LspOffsetFromPosition(text, position,
		(HiLo::LspPositionEncoding)message->GetInt32("encoding",
			(int32)HiLo::LspPositionEncoding::Utf16));
	int32 length = 0;
	while (offset + length < (int32)text.size()
		&& (isalnum((unsigned char)text[offset + length])
			|| text[offset + length] == '_')) {
		length++;
	}
	document->SelectRange(position.line + 1,
		offset - view->OffsetOfLine(position.line + 1), length);
}


// The project's symbol of that name, preferably in the scope written
// before it; the Console says when there is none.
void
MainWindow::_JumpToSymbol(const HiLo::SymbolReference& reference)
{
	if (reference.name.empty())
		return;
	const std::vector<HiLo::IndexedSymbol>& symbols
		= fNavigator->SymbolsNavigator()->Symbols();
	const HiLo::IndexedSymbol* found = NULL;
	for (const HiLo::IndexedSymbol& symbol : symbols) {
		if (symbol.name == reference.name && (found == NULL
				|| (symbol.scope == reference.qualifier
					&& found->scope != reference.qualifier))) {
			found = &symbol;
		}
	}
	if (found == NULL || !fHasProject) {
		BString line(B_TRANSLATE("No definition of %name% was found."));
		line.ReplaceFirst("%name%", reference.name.c_str());
		_Log(line.String());
		return;
	}

	BMessage open(kMsgOpenFileAtLine);
	open.AddString("path", (fProject.directory + "/" + found->path).c_str());
	open.AddInt32("line", found->line);
	_OpenFileAtLine(&open);
}


// The server's completions in a menu under the caret; the one chosen
// comes back as kMsgInsertCompletion.
void
MainWindow::_ShowCompletions(const BMessage* message)
{
	DocumentView* document = fEditor->CurrentDocument();
	std::vector<LanguageServers::Completion> completions;
	if (!fLanguageServers->ReadCompletions(message, document, completions))
		return;
	if (completions.empty()) {
		_Log(B_TRANSLATE("No completions."));
		return;
	}

	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("completions", false,
		false);
	if (menu == NULL)
		return;
	// shortcut: the first 50 in the server's order and no filtering while
	// the menu is open; a list that narrows as you type would replace it.
	const size_t kMaxCompletions = 50;
	for (size_t i = 0; i < completions.size() && i < kMaxCompletions; i++) {
		BMessage* insert = new (std::nothrow) BMessage(kMsgInsertCompletion);
		insert->AddString("path", document->CurrentPath());
		insert->AddInt32("start", completions[i].start);
		insert->AddInt32("end", completions[i].end);
		insert->AddString("text", completions[i].text);
		menu->AddItem(new (std::nothrow) BMenuItem(
			completions[i].label.String(), insert));
	}
	menu->SetTargetForItems(this);
	menu->SetAsyncAutoDestruct(true);

	SourceTextView* view = document->TextView();
	int32 start;
	int32 end;
	view->GetSelection(&start, &end);
	float height;
	BPoint where = view->PointAt(start, &height);
	where.y += height;
	menu->Go(view->ConvertToScreen(where), true, false, true);
}


// Replaces the range with the completion, if the document still has it.
void
MainWindow::_InsertCompletion(const BMessage* message)
{
	DocumentView* document
		= fEditor->DocumentForPath(message->GetString("path", ""));
	if (document == NULL || document->IsReadOnly())
		return;
	SourceTextView* view = document->TextView();
	const int32 start = message->GetInt32("start", -1);
	const int32 end = message->GetInt32("end", -1);
	const char* text = message->GetString("text", "");
	if (start < 0 || end < start || end > view->TextLength())
		return;

	// shortcut: not undoable, as Replace All is not; an undoable edit would
	// need BTextView's undo buffer, which only typing, cut and paste fill.
	view->Delete(start, end);
	view->Insert(start, text, strlen(text));
	view->Select(start + strlen(text), start + strlen(text));
	view->ScrollToSelection();
}


// Whether a build, run or test can start now; reason says why not.
bool
MainWindow::_CanStartAction(BString& reason) const
{
	if (!fHasProject)
		reason = B_TRANSLATE("No project is open.");
	else if (fDebugging)
		reason = B_TRANSLATE("A debug session is running.");
	else if (fAction != kNoAction)
		reason = B_TRANSLATE("Another action is still running.");
	else
		return true;
	return false;
}


// Logs why no build, run or test can start now.
bool
MainWindow::_CheckIdle()
{
	BString reason;
	if (_CanStartAction(reason))
		return true;
	_Log(reason.String());
	return false;
}


void
MainWindow::_StartBuild(HiLo::BuildAction action, bool runAfterBuild,
	bool debugAfterBuild)
{
	if (!_CheckIdle())
		return;

	HiLo::Scheme scheme;
	if (!_ActiveScheme(scheme)) {
		_Log(B_TRANSLATE("No scheme is selected."));
		return;
	}

	const Action kind = action == HiLo::BuildAction::Build
		? kBuildAction : kCleanAction;
	// Run and Debug build the configuration they run.
	HiLo::SchemeAction schemeAction = HiLo::SchemeAction::Build;
	if (debugAfterBuild)
		schemeAction = HiLo::SchemeAction::Debug;
	else if (runAfterBuild)
		schemeAction = HiLo::SchemeAction::Run;
	if (!_StartSchemeBuild(scheme, schemeAction, action, kind))
		return;

	fRunAfterBuild = runAfterBuild;
	fDebugAfterBuild = debugAfterBuild;
}


// Builds or cleans the scheme's target as the given action; false when it
// could not start, after logging why.
bool
MainWindow::_StartSchemeBuild(const HiLo::Scheme& scheme,
	HiLo::SchemeAction schemeAction, HiLo::BuildAction buildAction,
	Action action)
{
	const bool build = buildAction == HiLo::BuildAction::Build;
	const char* failedActivity = build
		? B_TRANSLATE("Build Failed") : B_TRANSLATE("Clean Failed");
	const char* failedLine = build
		? B_TRANSLATE("Build failed: %error%")
		: B_TRANSLATE("Clean failed: %error%");

	if (build && !_SaveAllModified()) {
		fToolBar->SetActivity(failedActivity);
		return false;
	}

	HiLo::BuildPlanner planner;
	std::string error;
	bool started = false;
	if (fBuildRunner == NULL)
		error = strerror(B_NO_MEMORY);
	else if (planner.Plan(fProject, scheme, schemeAction, fBuildSteps, error,
			buildAction)) {
		// Once for the whole build, so that a dependency's issues stay. The
		// language servers' issues are about the open files and stay.
		if (build) {
			fNavigator->IssuesNavigator()->RemoveIssues(false);
			_UpdateAnnotations();
			fErrorCount = 0;
			fWarningCount = 0;
		}
		started = _StartNextBuildStep(buildAction, error);
	}

	if (!started) {
		fBuildSteps.clear();
		BString line(failedLine);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(failedActivity);
		return false;
	}

	fAction = action;
	_UpdateStopButton();
	fActionScheme = scheme;
	fRunAfterBuild = false;
	fDebugAfterBuild = false;
	fStopRequested = false;
	return true;
}


// Starts the first of fBuildSteps, which Plan() has prepared, and removes
// it; false with the reason in error when it could not start.
bool
MainWindow::_StartNextBuildStep(HiLo::BuildAction buildAction,
	std::string& error)
{
	const HiLo::BuildStep step = fBuildSteps.front();
	fBuildSteps.erase(fBuildSteps.begin());

	// Plan() has checked that both exist.
	const HiLo::Target* target = fProject.FindTarget(step.scheme.targetName);
	const HiLo::Configuration* configuration = fProject.FindConfiguration(
		step.scheme.ConfigurationName(step.action));
	// Compiler output names files relative to the step's own directory.
	fBuildDirectory = HiLo::BuildPlanner::BuildDirectory(fProject, *target,
		*configuration).c_str();

	HiLo::BuildPlanner planner;
	if (fBuildRunner->Start(planner.MakeCommand(fProject, step.scheme,
			step.action, buildAction), kMsgBuildFinished, error) != B_OK) {
		return false;
	}

	BString activity;
	if (buildAction == HiLo::BuildAction::Build) {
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
	return true;
}


// Runs the product of the scheme that was just built.
void
MainWindow::_StartRun()
{
	const HiLo::Scheme& scheme = fActionScheme;
	const HiLo::Target* target = fProject.FindTarget(scheme.targetName);
	if (target == NULL || !_CheckLaunchable(*target))
		return;

	HiLo::BuildPlanner planner;
	HiLo::Command command = planner.RunCommand(fProject, scheme);
	BString productPath = command.arguments.empty()
		? "" : command.arguments.front().c_str();

	std::string error;
	status_t status = fBuildRunner->Start(command, kMsgRunFinished, error,
		true);
	if (status != B_OK) {
		BString line(B_TRANSLATE("Could not run \"%path%\": %error%"));
		line.ReplaceFirst("%path%", productPath);
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		fToolBar->SetActivity(ReadyText());
		return;
	}

	fAction = kRunAction;
	_UpdateStopButton();
	fStopRequested = false;

	BString line(B_TRANSLATE("Running %path%" B_UTF8_ELLIPSIS));
	line.ReplaceFirst("%path%", productPath);
	_Log(line.String());

	BString activity(B_TRANSLATE("Running %target%"));
	activity.ReplaceFirst("%target%", scheme.targetName.c_str());
	fToolBar->SetActivity(activity.String());
}


// Run and Debug of a library build it, then say so; the activity keeps the
// build's result.
bool
MainWindow::_CheckLaunchable(const HiLo::Target& target)
{
	if (HiLo::CanLaunch(target.type))
		return true;

	BString line(B_TRANSLATE("%target% is a library: there is nothing to "
		"run."));
	line.ReplaceFirst("%target%", target.name.c_str());
	_Log(line.String());
	return false;
}


void
MainWindow::_Stop()
{
	if (fAction == kNoAction)
		return;

	fStopRequested = true;
	fRunAfterBuild = false;
	fDebugAfterBuild = false;
	fBuildSteps.clear();
	fTestQueue.clear();
	if (fAction == kTestAction && fTestsRunning)
		fNavigator->TestsNavigator()->Stop();
	else
		fBuildRunner->Stop();

	// Escalates to SIGKILL if the process is still there after a grace
	// period.
	delete fStopTimer;
	BMessage timeout(kMsgStopTimeout);
	fStopTimer = new (std::nothrow) BMessageRunner(BMessenger(this),
		&timeout, 3000000, 1);
}


// The tool bar's Stop button is enabled while a build, run, test run or
// debug session is in progress.
void
MainWindow::_UpdateStopButton()
{
	fToolBar->SetStopEnabled(fAction != kNoAction || fDebugging);
}


void
MainWindow::_BuildOutput(const char* line)
{
	_Log(line);
	if (fAction != kBuildAction || fStopRequested)
		return;

	HiLo::DiagnosticParser parser;
	HiLo::Diagnostic diagnostic;
	if (!parser.ParseLine(line, diagnostic))
		return;

	// make runs in the build directory, so relative paths start there. An
	// error of make's own may name no file.
	BString file = diagnostic.file.c_str();
	if (!file.IsEmpty() && !file.StartsWith("/")) {
		BPath path(fBuildDirectory.String(), file.String());
		if (path.InitCheck() == B_OK)
			file = path.Path();
	}

	if (diagnostic.severity == HiLo::Severity::Error)
		fErrorCount++;
	else if (diagnostic.severity == HiLo::Severity::Warning)
		fWarningCount++;

	fNavigator->IssuesNavigator()->AddIssue(new (std::nothrow) IssueItem(
		file.String(), diagnostic.line, diagnostic.column,
		diagnostic.severity, diagnostic.message.c_str()));
}


// Returns true when the next step of the build has started; exitCode
// becomes -1 when it could not.
bool
MainWindow::_BuildFinished(int32& exitCode)
{
	delete fStopTimer;
	fStopTimer = NULL;
	const Action action = fAction;
	fAction = kNoAction;
	_UpdateStopButton();
	if (action == kBuildAction || action == kTestAction)
		_UpdateAnnotations();
	// Build products that are not ignored come and go with a build or a
	// clean.
	fNavigator->SourceControlNavigator()->Refresh();

	if (fStopRequested) {
		fBuildSteps.clear();
		fTestQueue.clear();
		_Log(B_TRANSLATE("Stopped."));
		fToolBar->SetActivity(B_TRANSLATE("Stopped"));
		return false;
	}

	if (exitCode == 0 && !fBuildSteps.empty()) {
		std::string error;
		if (_StartNextBuildStep(HiLo::BuildAction::Build, error)) {
			fAction = action;
			_UpdateStopButton();
			return true;
		}
		BString line(B_TRANSLATE("Build failed: %error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		exitCode = -1;
	}
	// A failed step ends the build.
	fBuildSteps.clear();

	if (action == kCleanAction) {
		if (exitCode == 0) {
			_Log(B_TRANSLATE("Clean finished."));
			fToolBar->SetActivity(ReadyText());
		} else {
			BString line(B_TRANSLATE("Clean failed with exit code %code%."));
			line.ReplaceFirst("%code%", NumberText(exitCode).String());
			_Log(line.String());
			fToolBar->SetActivity(B_TRANSLATE("Clean Failed"));
		}
		return false;
	}

	if (exitCode == 0) {
		_Log(B_TRANSLATE("Build succeeded."));
		fToolBar->SetActivity(B_TRANSLATE("Build Succeeded"));
		if (action == kTestAction)
			_StartTestRun();
		else if (fRunAfterBuild)
			_StartRun();
		else if (fDebugAfterBuild)
			_StartDebugging();
		return false;
	}

	// The remaining targets are not tested after a failed build.
	fTestQueue.clear();

	const BString errorsText = PluralText(
		B_TRANSLATE("{0, plural, one{# error} other{# errors}}"),
		fErrorCount);
	const BString warningsText = PluralText(
		B_TRANSLATE("{0, plural, one{# warning} other{# warnings}}"),
		fWarningCount);
	BString line(B_TRANSLATE_COMMENT("Build failed (%errors%, %warnings%).",
		"Such as \"Build failed (2 errors, 1 warning).\""));
	line.ReplaceFirst("%errors%", errorsText.String());
	line.ReplaceFirst("%warnings%", warningsText.String());
	_Log(line.String());

	fToolBar->SetActivity(PluralText(B_TRANSLATE(
		"Build Failed ({0, plural, one{# error} other{# errors}})"),
		fErrorCount).String());

	// A build of the chat leaves the user in the conversation.
	if (fChatActionPending)
		return false;
	fMainSplit->SetItemCollapsed(kNavigatorPane, false);
	_UpdatePaneButtons();
	fNavigator->ShowNavigator(kIssuesNavigator);
	return false;
}


void
MainWindow::_RunFinished(int32 exitCode)
{
	delete fStopTimer;
	fStopTimer = NULL;
	fAction = kNoAction;
	_UpdateStopButton();

	if (fStopRequested) {
		_Log(B_TRANSLATE("Stopped."));
		fToolBar->SetActivity(B_TRANSLATE("Stopped"));
		return;
	}

	const HiLo::Target* target
		= fProject.FindTarget(fActionScheme.targetName);

	BString line(B_TRANSLATE("%product% exited with code %code%."));
	line.ReplaceFirst("%product%",
		target != NULL ? target->ProductName().c_str() : "");
	line.ReplaceFirst("%code%", NumberText(exitCode).String());
	_Log(line.String());
	fToolBar->SetActivity(ReadyText());
}


// The configuration unit-test targets are built with: the active scheme's,
// else the project's first.
std::string
MainWindow::_TestConfigurationName() const
{
	HiLo::Scheme scheme;
	if (_ActiveScheme(scheme)) {
		const std::string& name
			= scheme.ConfigurationName(HiLo::SchemeAction::Test);
		if (fProject.FindConfiguration(name) != NULL)
			return name;
	}
	if (!fProject.configurations.empty())
		return fProject.configurations.front().name;
	return std::string();
}


// Tells the Tests navigator where each unit-test target's product is, then
// gives it the project, so that it lists the tests of those built.
void
MainWindow::_SetTestsProject()
{
	if (!fHasProject)
		return;

	TestsNavigatorView* tests = fNavigator->TestsNavigator();
	const HiLo::Configuration* configuration
		= fProject.FindConfiguration(_TestConfigurationName());
	if (configuration != NULL) {
		for (const HiLo::Target& target : fProject.targets) {
			if (target.type != HiLo::TargetType::UnitTest)
				continue;
			tests->SetProductPath(target.name.c_str(),
				HiLo::BuildPlanner::ProductPath(fProject, target,
					*configuration).c_str());
		}
	}
	tests->SetProject(fProject);
}


// Product > Test and the Tests navigator's Run: every unit-test target, or
// the one named in "target" (with an optional test or suite "name"), one
// after the other, each built and then run.
void
MainWindow::_StartTests(BMessage* message)
{
	if (!_CheckIdle())
		return;

	const char* targetName = message->GetString("target", NULL);
	const char* name = message->GetString("name", "");
	std::vector<TestRequest> requests;
	for (const HiLo::Target& target : fProject.targets) {
		if (target.type != HiLo::TargetType::UnitTest
			|| (targetName != NULL && target.name != targetName)) {
			continue;
		}
		TestRequest request;
		request.target = target.name;
		if (targetName != NULL)
			request.name = name;
		requests.push_back(request);
	}
	if (requests.empty()) {
		_Log(B_TRANSLATE("The project has no unit-test target."));
		return;
	}

	fTestQueue = requests;
	_StartNextTest();
}


// Builds the next queued target with a scheme of its own; a build that
// cannot start drops the queue.
void
MainWindow::_StartNextTest()
{
	if (fTestQueue.empty())
		return;

	const TestRequest request = fTestQueue.front();
	fTestQueue.erase(fTestQueue.begin());

	fTestScheme = HiLo::Scheme();
	fTestScheme.name = request.target;
	fTestScheme.targetName = request.target;
	fTestScheme.configurationName = _TestConfigurationName();
	fTestName = request.name;
	fTestsRunning = false;
	if (!_StartSchemeBuild(fTestScheme, HiLo::SchemeAction::Test,
			HiLo::BuildAction::Build, kTestAction)) {
		fTestQueue.clear();
	}
}


// After the build: the Tests navigator lists and runs the product, and
// ends with kMsgTestsFinished. The action stays kTestAction until then.
void
MainWindow::_StartTestRun()
{
	const HiLo::Target* target
		= fProject.FindTarget(fTestScheme.targetName);
	const HiLo::Configuration* configuration
		= fProject.FindConfiguration(fTestScheme.configurationName);
	if (target == NULL || configuration == NULL) {
		fTestQueue.clear();
		fToolBar->SetActivity(ReadyText());
		return;
	}

	TestsNavigatorView* tests = fNavigator->TestsNavigator();
	tests->SetProductPath(target->name.c_str(),
		HiLo::BuildPlanner::ProductPath(fProject, *target,
			*configuration).c_str());

	fAction = kTestAction;
	_UpdateStopButton();
	fTestsRunning = true;
	fStopRequested = false;

	BString activity(B_TRANSLATE("Testing %target%"));
	activity.ReplaceFirst("%target%", target->name.c_str());
	fToolBar->SetActivity(activity.String());

	// A test run of the chat leaves the user in the conversation.
	if (!fChatActionPending) {
		fMainSplit->SetItemCollapsed(kNavigatorPane, false);
		_UpdatePaneButtons();
		fNavigator->ShowNavigator(kTestsNavigator);
	}

	tests->RunTests(target->name.c_str(), fTestName.c_str());
}


void
MainWindow::_TestsFinished(BMessage* message)
{
	// Only the run this window started ends the action.
	if (fAction != kTestAction || !fTestsRunning)
		return;

	delete fStopTimer;
	fStopTimer = NULL;
	fAction = kNoAction;
	_UpdateStopButton();
	fTestsRunning = false;

	if (fStopRequested) {
		fTestQueue.clear();
		_Log(B_TRANSLATE("Stopped."));
		fToolBar->SetActivity(B_TRANSLATE("Stopped"));
		return;
	}

	const int32 passed = message->GetInt32("passed", -1);
	const int32 failed = message->GetInt32("failed", -1);
	const int32 errors = message->GetInt32("errors", -1);
	if (passed < 0 || failed < 0 || errors < 0) {
		BString line(B_TRANSLATE("Tests finished with exit code %code%."));
		line.ReplaceFirst("%code%",
			NumberText(message->GetInt32("exit_code", -1)).String());
		_Log(line.String());
		fToolBar->SetActivity(B_TRANSLATE("Tests Failed"));
	} else {
		BString line(B_TRANSLATE("Tests: %passed% passed, %failed% failed, "
			"%errors% errors"));
		line.ReplaceFirst("%passed%", NumberText(passed).String());
		line.ReplaceFirst("%failed%", NumberText(failed).String());
		line.ReplaceFirst("%errors%", NumberText(errors).String());
		_Log(line.String());

		// A name that matched no test exits with 2 after a clean summary.
		if (failed + errors == 0
			&& message->GetInt32("exit_code", -1) == 0) {
			fToolBar->SetActivity(B_TRANSLATE("Tests Passed"));
		} else if (failed + errors == 0)
			fToolBar->SetActivity(B_TRANSLATE("Tests Failed"));
		else {
			BString activity(B_TRANSLATE("Tests Failed (%count%)"));
			activity.ReplaceFirst("%count%",
				NumberText(failed + errors).String());
			fToolBar->SetActivity(activity.String());
		}
	}

	_StartNextTest();
}


// The text of the open tab of the absolute path; false when it is not open.
bool
MainWindow::_DocumentText(const std::string& path, std::string& text) const
{
	DocumentView* document = fEditor->DocumentForPath(path.c_str());
	if (document == NULL)
		return false;
	SourceTextView* textView = document->TextView();
	text.assign(textView->Text(), textView->TextLength());
	return true;
}


// #pragma mark - ChatHost


bool
MainWindow::ReadProjectFile(const std::string& relativePath,
	std::string& text, bool& exists, std::string& error)
{
	text.clear();
	exists = false;
	if (!fHasProject) {
		error = B_TRANSLATE("No project is open.");
		return false;
	}

	// The open tab's text, so that unsaved edits count. An absolute path
	// comes from the chat's read check (CheckReadPath).
	const std::string path = !relativePath.empty() && relativePath[0] == '/'
		? relativePath : fProject.directory + "/" + relativePath;
	if (_DocumentText(path, text)) {
		exists = true;
		return true;
	}

	BEntry entry(path.c_str());
	if (!entry.Exists())
		return true;
	status_t status = entry.IsDirectory() ? B_IS_A_DIRECTORY : B_OK;
	if (status == B_OK)
		status = ReadFileText(path.c_str(), text);
	if (status != B_OK) {
		error = strerror(status);
		return false;
	}
	exists = true;
	return true;
}


// As the Find navigator searches: open files with their unsaved edits.
std::vector<HiLo::SearchMatch>
MainWindow::SearchProject(const std::string& query, bool matchCase)
{
	if (!fHasProject)
		return std::vector<HiLo::SearchMatch>();

	return HiLo::SearchFiles(fProject.directory,
		HiLo::AllFiles(fProject), query, matchCase,
		[this](const std::string& path, std::string& text) {
			return _DocumentText(path, text);
		});
}


// The Issues navigator's items, with project-relative paths where they
// can be.
std::vector<HiLo::Diagnostic>
MainWindow::BuildIssues()
{
	std::vector<HiLo::Diagnostic> diagnostics;
	IssuesNavigatorView* issues = fNavigator->IssuesNavigator();
	for (int32 i = 0; i < issues->CountIssues(); i++) {
		IssueItem* issue = issues->IssueAt(i);
		if (issue == NULL || issue->IsFromLanguageServer())
			continue;

		HiLo::Diagnostic diagnostic;
		if (!HiLo::RelativeProjectPath(fProject, issue->Path(),
				diagnostic.file)) {
			diagnostic.file = issue->Path();
		}
		diagnostic.line = issue->Line();
		diagnostic.column = issue->Column();
		diagnostic.severity = issue->Severity();
		diagnostic.message = issue->Message();
		diagnostics.push_back(diagnostic);
	}
	return diagnostics;
}


BString
MainWindow::ConsoleText()
{
	return fDebugArea->ConsoleText();
}


// Product > Build or Clean with the active scheme; the chat hears how it
// ended from _ChatActionFinished().
bool
MainWindow::StartChatBuild(const std::string& action, std::string& error)
{
	BString reason;
	if (!_CanStartAction(reason)) {
		error = reason.String();
		return false;
	}
	HiLo::Scheme scheme;
	if (!_ActiveScheme(scheme)) {
		error = B_TRANSLATE("No scheme is selected.");
		return false;
	}

	_StartBuild(action == "clean" ? HiLo::BuildAction::Clean
		: HiLo::BuildAction::Build, false);
	if (fAction == kNoAction) {
		// _StartSchemeBuild() has logged why.
		error = B_TRANSLATE("The build could not start; the Console says "
			"why.");
		return false;
	}

	fChatActionPending = true;
	fChatAction = fAction;
	return true;
}


// Product > Test; the chat hears of the whole queue from _ChatTestsDone().
bool
MainWindow::StartChatTests(std::string& error)
{
	BString reason;
	if (!_CanStartAction(reason)) {
		error = reason.String();
		return false;
	}
	bool hasUnitTestTarget = false;
	for (const HiLo::Target& target : fProject.targets) {
		hasUnitTestTarget = hasUnitTestTarget
			|| target.type == HiLo::TargetType::UnitTest;
	}
	if (!hasUnitTestTarget) {
		error = B_TRANSLATE("The project has no unit-test target.");
		return false;
	}

	BMessage test(kMsgTest);
	_StartTests(&test);
	if (fAction == kNoAction) {
		error = B_TRANSLATE("The tests could not start; the Console says "
			"why.");
		return false;
	}

	fChatActionPending = true;
	fChatAction = kTestAction;
	fChatTestRuns = 0;
	fChatTestExitCode = 0;
	fChatTestsPassed = 0;
	fChatTestsFailed = 0;
	fChatTestsErrors = 0;
	fChatTestsSummarized = true;
	return true;
}


void
MainWindow::StopChatAction()
{
	if (fChatActionPending)
		_Stop();
}


// An open document is changed in its tab and stays unsaved, unless the tab
// is read-only; any other file is written to disk.
bool
MainWindow::ApplyChange(const HiLo::ChangeProposal& proposal,
	std::string& error)
{
	if (!fHasProject) {
		error = B_TRANSLATE("No project is open.");
		return false;
	}

	// A file outside the project comes with its physical absolute path.
	const std::string path = proposal.outside ? proposal.path
		: fProject.directory + "/" + proposal.path;
	DocumentView* document = fEditor->DocumentForPath(path.c_str());
	if (document != NULL && document->IsReadOnly()) {
		// As in Replace All, a read-only tab is not edited; the chat logs
		// the failure.
		BString text(B_TRANSLATE(
			"\"%path%\" is open read-only and was left unchanged."));
		text.ReplaceFirst("%path%", proposal.path.c_str());
		error = text.String();
		return false;
	}
	if (document != NULL)
		return _ApplyChangeToOpenDocument(document, path, proposal, error);
	return _ApplyChangeOnDisk(path, proposal, error);
}


// The key store is consulted once per IDE run, or again after the key was
// stored or removed: BKeyStore::GetKey() shows the key store's access
// dialog each time while HiLo has no permanent grant, and the window
// waits for the answer, so asking on every request would ask for every
// step of a turn. A load that found no key is not kept, so that a key
// stored afterwards is found; until then each request asks again.
bool
MainWindow::ChatApiKey(const std::string& endpointId, BString& key,
	BString& source)
{
	if (!endpointId.empty()) {
		auto cached = fChatEndpointKeys.find(endpointId);
		if (cached != fChatEndpointKeys.end()) {
			key = cached->second.first;
			source = cached->second.second;
			return true;
		}
		const std::vector<HiLo::ChatEndpoint> endpoints
			= fSettings->ChatEndpoints();
		const HiLo::ChatEndpoint* endpoint = HiLo::FindChatEndpoint(
			endpoints, endpointId);
		if (endpoint == NULL)
			return false;
		switch (ApiKeyStore::LoadEndpointKey(endpointId.c_str(),
				endpoint->keyVariable.c_str(), key)) {
			case ApiKeySource::KeyStore:
				source = B_TRANSLATE_COMMENT("the key store",
					"Fills %source% in \"Chat: the API key comes from "
					"%source%.\"");
				break;
			case ApiKeySource::Environment:
				source = B_TRANSLATE_COMMENT(
					"the environment variable %variable%",
					"Fills %source% in \"Chat: the API key of %endpoint% "
					"comes from %source%.\"");
				source.ReplaceFirst("%variable%",
					endpoint->keyVariable.c_str());
				break;
			case ApiKeySource::None:
				return false;
		}
		fChatEndpointKeys[endpointId] = std::make_pair(key, source);
		return true;
	}

	if (fChatKeyLoaded && !fChatKey.IsEmpty()) {
		key = fChatKey;
		source = fChatKeySource;
		return true;
	}

	fChatKeyLoaded = false;
	switch (ApiKeyStore::Load(fChatKey)) {
		case ApiKeySource::KeyStore:
			fChatKeySource = B_TRANSLATE_COMMENT("the key store",
				"Fills %source% in \"Chat: the API key comes from %source%.\"");
			break;
		case ApiKeySource::Environment:
			fChatKeySource = B_TRANSLATE_COMMENT(
				"the environment variable ANTHROPIC_API_KEY",
				"Fills %source% in \"Chat: the API key comes from %source%.\"");
			break;
		case ApiKeySource::None:
			return false;
	}
	fChatKeyLoaded = true;
	key = fChatKey;
	source = fChatKeySource;
	return true;
}


BString
MainWindow::ChatModel()
{
	return fSettings->ChatModel();
}


std::string
MainWindow::ChatEndpointId()
{
	return fSettings->ChatEndpointId().String();
}


bool
MainWindow::FindChatEndpoint(const std::string& id,
	HiLo::ChatEndpoint& endpoint)
{
	const std::vector<HiLo::ChatEndpoint> endpoints
		= fSettings->ChatEndpoints();
	const HiLo::ChatEndpoint* found = HiLo::FindChatEndpoint(endpoints, id);
	if (found == NULL)
		return false;
	endpoint = *found;
	return true;
}


HiLo::ChatMode
MainWindow::ChatMode()
{
	return fSettings->ChatMode();
}


// Kept with the other settings when the application quits.
void
MainWindow::SetChatMode(HiLo::ChatMode mode)
{
	fSettings->SetChatMode(mode);
}


BString
MainWindow::ChatRequestDirectory()
{
	BPath path;
	if (find_directory(B_SYSTEM_TEMP_DIRECTORY, &path) == B_OK)
		return path.Path();
	return "/tmp";
}


void
MainWindow::Log(const char* line)
{
	_Log(line);
}


// #pragma mark - Chat


// A file open in a tab is changed on disk like any other: its tab is
// closed, the file written and the tab opened again at the first changed
// line. The tab's text is no longer edited in place, as a change pasted
// into a tab once landed in the wrong place. Unsaved edits are first saved
// or discarded, as the user chooses in an alert; Cancel leaves everything
// as it was. The proposal was made against the tab's text, so a change
// after discarded edits does not fit the file and is not applied.
bool
MainWindow::_ApplyChangeToOpenDocument(DocumentView* document,
	const std::string& path, const HiLo::ChangeProposal& proposal,
	std::string& error)
{
	bool discarded = false;
	if (document->IsModified()) {
		const size_t slash = path.rfind('/');
		const std::string name = slash == std::string::npos
			? path : path.substr(slash + 1);
		BString text(B_TRANSLATE("\"%name%\" has unsaved changes. Claude's "
			"change is written to the file on disk, so its tab is closed and "
			"opened again. Save your changes first, or discard them?"));
		text.ReplaceFirst("%name%", name.c_str());
		BAlert* alert = new (std::nothrow) BAlert(
			B_TRANSLATE("Unsaved Changes"), text.String(),
			B_TRANSLATE("Cancel"), B_TRANSLATE("Discard"),
			B_TRANSLATE("Save"), B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		if (alert == NULL) {
			error = strerror(B_NO_MEMORY);
			return false;
		}
		alert->SetShortcut(0, B_ESCAPE);
		// Synchronous: the chat waits for the answer of its call.
		const int32 choice = alert->Go();
		if (choice == 0) {
			BString kept(B_TRANSLATE("The user kept the unsaved changes of "
				"%path%, so the change was not applied."));
			kept.ReplaceFirst("%path%", proposal.path.c_str());
			error = kept.String();
			return false;
		}
		if (choice == 2) {
			if (_SaveDocument(document) != B_OK) {
				error = B_TRANSLATE("The unsaved changes could not be saved, "
					"so the change was not applied.");
				return false;
			}
		} else
			discarded = true;
	}

	fEditor->CloseDocument(document);
	const bool applied = _ApplyChangeOnDisk(path, proposal, error);
	if (!applied && discarded) {
		error = B_TRANSLATE("The unsaved changes were discarded, but the "
			"change was made against them, so it was not applied. Read the "
			"file again and propose the change anew.");
	}

	// Opened again, at the first changed line once the change is made.
	int32 line = 1;
	if (applied) {
		size_t prefix;
		size_t suffix;
		HiLo::ChangedRegion(proposal.oldText, proposal.newText, prefix,
			suffix);
		for (size_t i = 0; i < prefix && i < proposal.newText.size(); i++) {
			if (proposal.newText[i] == '\n')
				line++;
		}
	}
	BMessage open(kMsgOpenFileAtLine);
	open.AddString("path", path.c_str());
	open.AddInt32("line", line);
	_OpenFileAtLine(&open);
	return applied;
}


// Written atomically, as Save writes; a new file joins the project as File
// > New File adds it, and opens in a tab.
bool
MainWindow::_ApplyChangeOnDisk(const std::string& path,
	const HiLo::ChangeProposal& proposal, std::string& error)
{
	const char* changed = B_TRANSLATE("The file changed after the change "
		"was proposed; it was not applied.");
	BEntry entry(path.c_str());
	if (entry.Exists() == proposal.isNew) {
		error = changed;
		return false;
	}
	if (!proposal.isNew) {
		std::string current;
		const status_t status = ReadFileText(path.c_str(), current);
		if (status != B_OK) {
			error = strerror(status);
			return false;
		}
		if (current != proposal.oldText) {
			error = changed;
			return false;
		}
	}

	BPath filePath(path.c_str());
	BPath parent;
	entry_ref ref;
	status_t status = filePath.InitCheck();
	if (status == B_OK)
		status = filePath.GetParent(&parent);
	if (status == B_OK)
		status = create_directory(parent.Path(), 0755);
	if (status == B_OK)
		status = entry.SetTo(filePath.Path());
	if (status == B_OK)
		status = entry.GetRef(&ref);
	if (status == B_OK) {
		status = WriteFileAtomically(ref, proposal.newText.data(),
			proposal.newText.size());
	}
	if (status != B_OK) {
		BString text(B_TRANSLATE("Could not write \"%path%\": %error%"));
		text.ReplaceFirst("%path%", proposal.path.c_str());
		text.ReplaceFirst("%error%", strerror(status));
		error = text.String();
		return false;
	}

	if (!proposal.isNew) {
		// As after a save; the file may be the project file itself.
		fNavigator->SymbolsNavigator()->Refresh();
		fNavigator->SourceControlNavigator()->Refresh();
		_CheckProjectFile();
		return true;
	}

	// A new file outside the project only opens.
	if (proposal.outside) {
		_OpenRef(ref);
		return true;
	}

	// Into the targets and the group of the files beside it: a test source
	// joins the unit-test target, not the application.
	const std::vector<std::string> targets
		= HiLo::TargetsForNewFile(fProject, proposal.path);
	std::string addError;
	bool added = HiLo::AddFile(fProject, proposal.path,
		targets.empty() ? std::string() : targets.front(),
		HiLo::GroupForNewFile(fProject, proposal.path), addError);
	for (size_t i = 1; added && i < targets.size(); i++) {
		added = HiLo::SetTargetMembership(fProject, proposal.path,
			targets[i], true, addError);
	}
	if (added) {
		if (targets.empty() && HiLo::FileRoleForPath(proposal.path)
				!= HiLo::FileRole::Other) {
			BString line(B_TRANSLATE("\"%path%\" was added to the project "
				"but to no target; choose its targets in the File "
				"Inspector."));
			line.ReplaceFirst("%path%", proposal.path.c_str());
			_Log(line.String());
		}
		if (_SaveProject()) {
			_RefreshProjectTree();
			fNavigator->ProjectNavigator()->SelectFile(proposal.path.c_str());
		}
	} else {
		BString line(B_TRANSLATE("Could not add \"%path%\" to the project: "
			"%error%"));
		line.ReplaceFirst("%path%", proposal.path.c_str());
		line.ReplaceFirst("%error%", addError.c_str());
		_Log(line.String());
	}
	_OpenRef(ref);
	return true;
}


// After kMsgBuildFinished: the chat hears how its build or clean ended; the
// build of a target it tests counts towards the test run.
void
MainWindow::_ChatActionFinished(Action action, int32 exitCode)
{
	if (!fChatActionPending)
		return;

	if (fChatAction == kTestAction) {
		// A target that does not build has no test summary.
		if (action == kTestAction && exitCode != 0) {
			if (fChatTestExitCode == 0)
				fChatTestExitCode = exitCode;
			fChatTestsSummarized = false;
		}
		_ChatTestsDone();
		return;
	}

	fChatActionPending = false;
	fNavigator->ChatNavigator()->BuildFinished(fStopRequested, exitCode,
		fErrorCount, fWarningCount);
}


// Before _TestsFinished(): counts the run of a target the chat tests.
void
MainWindow::_ChatTestsFinished(BMessage* message)
{
	if (!fChatActionPending || fChatAction != kTestAction
		|| fAction != kTestAction || !fTestsRunning) {
		return;
	}

	fChatTestRuns++;
	const int32 exitCode = message->GetInt32("exit_code", -1);
	if (exitCode != 0 && fChatTestExitCode == 0)
		fChatTestExitCode = exitCode;
	const int32 passed = message->GetInt32("passed", -1);
	const int32 failed = message->GetInt32("failed", -1);
	const int32 errors = message->GetInt32("errors", -1);
	if (passed < 0 || failed < 0 || errors < 0) {
		fChatTestsSummarized = false;
		return;
	}
	fChatTestsPassed += passed;
	fChatTestsFailed += failed;
	fChatTestsErrors += errors;
}


// The test queue is over exactly when no action runs after a handler
// returned, as each one starts the next build or clears the queue.
void
MainWindow::_ChatTestsDone()
{
	if (!fChatActionPending || fChatAction != kTestAction
		|| fAction != kNoAction || !fTestQueue.empty()) {
		return;
	}

	fChatActionPending = false;
	const bool summarized = fChatTestRuns > 0 && fChatTestsSummarized;
	fNavigator->ChatNavigator()->TestsFinished(fStopRequested,
		fChatTestExitCode, summarized ? fChatTestsPassed : -1,
		fChatTestsFailed, fChatTestsErrors);
}


// Only one at a time: a second request brings it to the front.
void
MainWindow::_ShowSettingsWindow()
{
	if (fSettingsWindow.LockTarget()) {
		BLooper* looper = NULL;
		fSettingsWindow.Target(&looper);
		BWindow* window = dynamic_cast<BWindow*>(looper);
		if (window != NULL)
			window->Activate();
		looper->Unlock();
		return;
	}

	const bool environmentKey = ApiKeyStore::HasEnvironmentKey();
	ApiKeySource source = ApiKeySource::None;
	if (ApiKeyStore::HasStoredKey())
		source = ApiKeySource::KeyStore;
	else if (environmentKey)
		source = ApiKeySource::Environment;

	std::vector<KeyCommandLabel> commands;
	CollectCommandLabels(KeyMenuBar(), "", commands);
	SettingsWindow* window = new (std::nothrow) SettingsWindow(
		BMessenger(this), Frame(), fSettings->EditorPreferences(), fKeyMap,
		commands, fSettings->ChatModel().String(),
		fSettings->ChatEndpointId().String(), fSettings->ChatEndpoints(),
		source, environmentKey, fSettings->LanguageServers().String());
	if (window == NULL) {
		_Log(B_TRANSLATE("Could not create the Settings window."));
		return;
	}
	fSettingsWindow = BMessenger(window);
	window->Show();
}


// The preferences are the application's: this window stores them, applies
// them and tells the other windows, which apply them too.
void
MainWindow::_EditorSettingsChanged(BMessage* message)
{
	const HiLo::EditorPreferences preferences
		= Settings::EditorPreferencesFrom(*message);
	if (preferences == fSettings->EditorPreferences())
		return;

	fSettings->SetEditorPreferences(preferences);
	SyntaxTheme::SetEditorPreferences(preferences);
	_ApplyEditorPreferences();

	BMessage applied(kMsgEditorSettingsApplied);
	applied.AddMessenger("window", BMessenger(this));
	be_app_messenger.SendMessage(&applied);
}


void
MainWindow::_KeyBindingsChanged(BMessage* message)
{
	std::vector<std::string> warnings;
	const HiLo::KeyMap map = HiLo::KeyMapFromText(
		message->GetString("bindings", ""), warnings);
	if (map.preset == fKeyMap.preset && map.bindings == fKeyMap.bindings)
		return;

	fSettings->SetKeyBindings(map);
	_ApplyKeyBindings();

	BMessage applied(kMsgKeyBindingsApplied);
	applied.AddMessenger("window", BMessenger(this));
	be_app_messenger.SendMessage(&applied);
}


// The settings' bindings: menu shortcuts on the items, function keys
// through _InvokeFunctionKey().
void
MainWindow::_ApplyKeyBindings(BMenu* menuBar)
{
	fKeyMap = fSettings->KeyBindings();
	if (menuBar == NULL)
		menuBar = KeyMenuBar();
	fCommandItems.clear();
	if (menuBar == NULL)
		return;

	CollectCommandItems(menuBar, fCommandItems);
	for (const auto& [id, item] : fCommandItems) {
		const HiLo::KeyBinding binding = fKeyMap.BindingFor(id);
		if (binding.IsMenuShortcut()) {
			item->SetShortcut(ShortcutChar(binding),
				HaikuModifiers(binding.modifiers));
		} else
			item->SetShortcut(0, 0);
	}
}


// The first command bound to the function key whose menu item is enabled,
// as MenusBeginning() leaves them; none in the Terminal, whose programs
// read function keys themselves.
bool
MainWindow::_InvokeFunctionKey(BMessage* message)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK
		|| bytes[0] != B_FUNCTION_KEY
		|| fDebugArea->IsInTerminal(CurrentFocus())) {
		return false;
	}
	HiLo::KeyBinding binding;
	if (!BindingFromKeyMessage(message, binding))
		return false;

	bool bound = false;
	for (const HiLo::KeyCommand& command : HiLo::KeyCommands())
		bound = bound || fKeyMap.BindingFor(command.id) == binding;
	if (!bound)
		return false;

	MenusBeginning();
	for (const HiLo::KeyCommand& command : HiLo::KeyCommands()) {
		if (fKeyMap.BindingFor(command.id) != binding)
			continue;
		auto found = fCommandItems.find(command.id);
		if (found == fCommandItems.end() || !found->second->IsEnabled())
			continue;
		// BMenuItem::Invoke() is protected; BInvoker's is the same call.
		static_cast<BInvoker*>(found->second)->Invoke();
		break;
	}
	// A bound key does nothing else, even with its commands disabled.
	return true;
}


/*static*/ filter_result
MainWindow::_FunctionKeyFilter(BMessage* message, BHandler** target,
	BMessageFilter* filter)
{
	MainWindow* window = dynamic_cast<MainWindow*>(filter->Looper());
	if (window == NULL || !window->_InvokeFunctionKey(message))
		return B_DISPATCH_MESSAGE;
	return B_SKIP_MESSAGE;
}


// On the caret's line, as a click in the gutter's breakpoint column.
void
MainWindow::_ToggleBreakpointAtCaret()
{
	DocumentView* document = fEditor->CurrentDocument();
	if (document == NULL || document->CurrentPath() == NULL)
		return;
	int32 start;
	int32 end;
	document->TextView()->GetSelection(&start, &end);
	_ToggleBreakpoint(document->CurrentPath(),
		document->TextView()->LogicalLineAt(start) + 1);
}


void
MainWindow::_ApplyEditorPreferences()
{
	for (int32 i = 0; i < fEditor->CountDocuments(); i++) {
		DocumentView* document = fEditor->DocumentAt(i);
		if (document != NULL)
			document->TextView()->ApplyEditorFont();
	}
}


// The model and its endpoint apply from the next conversation; the keys are
// stored at once and never logged. The next request loads a key again,
// whether the store succeeded or not, as a failed store may have removed
// the old key. The stored key of an endpoint that was removed is removed
// too, so that an endpoint added later with the same id does not get it.
void
MainWindow::_ChatSettingsChanged(BMessage* message)
{
	const char* endpointsJson;
	if (message->FindString("endpoints", &endpointsJson) == B_OK) {
		std::vector<HiLo::ChatEndpoint> endpoints;
		std::string error;
		if (HiLo::ChatEndpointsFromJson(endpointsJson, endpoints,
				error)) {
			for (const HiLo::ChatEndpoint& old
					: fSettings->ChatEndpoints()) {
				if (HiLo::FindChatEndpoint(endpoints, old.id) != NULL)
					continue;
				fChatEndpointKeys.erase(old.id);
				ApiKeyStore::RemoveEndpointKey(old.id.c_str());
			}
			// An endpoint that changed may take its key from elsewhere
			// now.
			fChatEndpointKeys.clear();
			fSettings->SetChatEndpoints(endpoints);
		}
	}

	const char* model;
	if (message->FindString("model", &model) == B_OK) {
		fSettings->SetChatModel(model);
		fSettings->SetChatEndpointId(message->GetString("endpoint", ""));
	}
	fNavigator->ChatNavigator()->ChatSettingsChanged();

	const std::vector<HiLo::ChatEndpoint> endpoints
		= fSettings->ChatEndpoints();
	const char* endpointId;
	const char* endpointKey;
	for (int32 i = 0; message->FindString("endpoint_key_id", i, &endpointId)
			== B_OK && message->FindString("endpoint_key", i, &endpointKey)
			== B_OK; i++) {
		const HiLo::ChatEndpoint* endpoint = HiLo::FindChatEndpoint(
			endpoints, endpointId);
		if (endpoint == NULL)
			continue;
		fChatEndpointKeys.erase(endpointId);
		const status_t status = ApiKeyStore::StoreEndpointKey(endpointId,
			endpointKey);
		BString line;
		if (status == B_OK) {
			line = B_TRANSLATE("The API key of %endpoint% was stored in the "
				"key store.");
		} else {
			line = B_TRANSLATE("Could not store the API key of %endpoint%: "
				"%error%");
			line.ReplaceFirst("%error%", strerror(status));
		}
		line.ReplaceFirst("%endpoint%", endpoint->name.c_str());
		_Log(line.String());
	}

	const char* key;
	if (message->FindString("key", &key) != B_OK)
		return;
	fChatKeyLoaded = false;
	const status_t status = ApiKeyStore::Store(key);
	if (status == B_OK) {
		_Log(B_TRANSLATE("The API key was stored in the key store."));
		_SendChatKeyStatus();
		return;
	}
	BString line(B_TRANSLATE("Could not store the API key: %error%"));
	line.ReplaceFirst("%error%", strerror(status));
	_Log(line.String());
}


// Tells the other windows that the chat settings or keys changed.
void
MainWindow::_AnnounceChatSettings()
{
	BMessage message(kMsgChatSettingsApplied);
	message.AddMessenger("window", BMessenger(this));
	be_app_messenger.SendMessage(&message);
}


// Another window changed the chat settings or keys: the keys cached here
// may be stale, and the chat shows the new model.
void
MainWindow::_ChatSettingsApplied()
{
	fChatEndpointKeys.clear();
	fChatKeyLoaded = false;
	fNavigator->ChatNavigator()->ChatSettingsChanged();
}


// The key store may refuse; the settings window shows what is there
// afterwards either way. The key of an endpoint is removed for the endpoint
// editor, which is answered with a reply.
void
MainWindow::_RemoveChatKey(BMessage* message)
{
	const char* endpointId;
	if (message->FindString("endpoint", &endpointId) == B_OK) {
		fChatEndpointKeys.erase(endpointId);
		const status_t status = ApiKeyStore::RemoveEndpointKey(endpointId);
		if (status == B_OK) {
			_Log(B_TRANSLATE("The API key was removed from the key "
				"store."));
		} else {
			BString line(B_TRANSLATE("Could not remove the API key: "
				"%error%"));
			line.ReplaceFirst("%error%", strerror(status));
			_Log(line.String());
		}
		BMessage reply(kMsgChatKeyStatus);
		reply.AddString("endpoint", endpointId);
		reply.AddBool("stored", ApiKeyStore::HasStoredEndpointKey(endpointId));
		reply.AddBool("environment", ApiKeyStore::HasEnvironmentVariable(
			message->GetString("variable", "")));
		message->SendReply(&reply);
		return;
	}

	fChatKeyLoaded = false;
	const status_t status = ApiKeyStore::Remove();
	if (status == B_OK)
		_Log(B_TRANSLATE("The API key was removed from the key store."));
	else {
		BString line(B_TRANSLATE("Could not remove the API key: %error%"));
		line.ReplaceFirst("%error%", strerror(status));
		_Log(line.String());
	}
	_SendChatKeyStatus();
}


// Tells the Settings window, when it is open, where the key comes from
// now. HasStoredKey() asks the key store, which may show its access dialog;
// this follows the user's own click.
void
MainWindow::_SendChatKeyStatus()
{
	if (!fSettingsWindow.IsValid())
		return;

	BMessage status(kMsgChatKeyStatus);
	status.AddBool("stored", ApiKeyStore::HasStoredKey());
	status.AddBool("environment", ApiKeyStore::HasEnvironmentKey());
	fSettingsWindow.SendMessage(&status);
}
