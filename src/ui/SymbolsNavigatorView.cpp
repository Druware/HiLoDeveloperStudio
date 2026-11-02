/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SymbolsNavigatorView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <List.h>
#include <ListView.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <new>
#include <string.h>
#include <utility>

#include "BuildRunner.h"
#include "Messages.h"
#include "ProjectEdit.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SymbolsNavigatorView"


enum {
	kMsgSymbolsFilterChanged	= 'smFl',
	kMsgSymbolSelected			= 'smSl',
		// Also the invocation message, so that a double click on the
		// selected item opens it again.
	kMsgCtagsOutput				= 'smOu',
		// string "line"
	kMsgCtagsFinished			= 'smFn'
		// int32 "exit_code"
};


// ProcessRunner's exit code when the program cannot be executed.
static const int32 kExitNotExecutable = 127;


// An item of the Symbols navigator: one symbol with its absolute path and
// 1-based line.
class SymbolItem : public BStringItem {
public:
								SymbolItem(const char* label,
									const char* path, int32 line);

			const char*			Path() const;
			int32				Line() const;

private:
			BString				fPath;
			int32				fLine;
};


SymbolItem::SymbolItem(const char* label, const char* path, int32 line)
	:
	BStringItem(label),
	fPath(path),
	fLine(line)
{
}


const char*
SymbolItem::Path() const
{
	return fPath.String();
}


int32
SymbolItem::Line() const
{
	return fLine;
}


// "Outer::Name — kind, File.cpp:12"; the kind names are ctags' own.
static BString
SymbolLabel(const HaikuCode::IndexedSymbol& symbol)
{
	std::string name = symbol.scope.empty()
		? symbol.name : symbol.scope + "::" + symbol.name;
	size_t slash = symbol.path.rfind('/');
	std::string baseName = slash == std::string::npos
		? symbol.path : symbol.path.substr(slash + 1);

	BString lineText;
	lineText << symbol.line;

	BString label;
	if (symbol.kind.empty())
		label = B_TRANSLATE("%name% \xE2\x80\x94 %file%:%line%");
	else {
		label = B_TRANSLATE("%name% \xE2\x80\x94 %kind%, %file%:%line%");
		label.ReplaceFirst("%kind%", symbol.kind.c_str());
	}
	label.ReplaceFirst("%name%", name.c_str());
	label.ReplaceFirst("%file%", baseName.c_str());
	label.ReplaceFirst("%line%", lineText);
	return label;
}


SymbolsNavigatorView::SymbolsNavigatorView()
	:
	BGroupView("symbolsNavigator", B_VERTICAL, 0),
	fRunner(NULL),
	fHasProject(false),
	fRunning(false),
	fScanPending(false),
	fGeneration(0),
	fRunGeneration(0),
	fMissingCtagsLogged(false)
{
	fFilterControl = new (std::nothrow) BTextControl("symbolsFilter",
		B_TRANSLATE("Filter:"), "", NULL);
	fFilterControl->SetModificationMessage(
		new (std::nothrow) BMessage(kMsgSymbolsFilterChanged));
	// Neither the label nor the text may size the navigator pane.
	fFilterControl->SetExplicitMinSize(BSize(120, B_SIZE_UNSET));
	fFilterControl->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fListView = new (std::nothrow) BListView("symbols");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgSymbolSelected));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgSymbolSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView("symbolsScroll",
		fListView, 0, false, true, B_NO_BORDER);

	fStatusView = new (std::nothrow) BStringView("symbolsStatus", "");
	// Neither the text width nor its maximum may size the navigator pane.
	fStatusView->SetTruncation(B_TRUNCATE_END);
	fStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fFilterControl)
		.End()
		.Add(scrollView)
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fStatusView)
		.End();

	_UpdateStatus();
}


SymbolsNavigatorView::~SymbolsNavigatorView()
{
	// Waits for the runner thread; a ctags still running is stopped.
	delete fRunner;
	_EmptyList();
}


void
SymbolsNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fFilterControl->SetTarget(this);
	fListView->SetTarget(this);

	// A messenger to a view needs the view's looper.
	if (fRunner == NULL)
		fRunner = new (std::nothrow) BuildRunner(BMessenger(this));

	if (fScanPending && !fRunning)
		_StartScan();
}


void
SymbolsNavigatorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSymbolsFilterChanged:
			_ApplyFilter();
			break;

		case kMsgSymbolSelected:
			_OpenSelection();
			break;

		case kMsgCtagsOutput:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK) {
				fOutput += line;
				fOutput += '\n';
			}
			break;
		}

		case kMsgCtagsFinished:
			_ScanFinished(message->GetInt32("exit_code", -1));
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
SymbolsNavigatorView::SetProject(const HaikuCode::Project& project)
{
	// The output of a scan still running is for the old file list.
	fGeneration++;

	if (!fHasProject || project.directory != fDirectory) {
		// Another project: its symbols must not be shown with the paths of
		// the previous one, and it gets its own ctags hint.
		fSymbols.clear();
		fNote.clear();
		fMissingCtagsLogged = false;
		_ApplyFilter();
	}

	fHasProject = true;
	fDirectory = project.directory;
	fFiles = HaikuCode::SymbolSourceFiles(HaikuCode::AllFiles(project));
	_StartScan();
}


void
SymbolsNavigatorView::Clear()
{
	fGeneration++;
	if (fRunning && fRunner != NULL)
		fRunner->Stop();

	fHasProject = false;
	fDirectory.clear();
	fFiles.clear();
	fSymbols.clear();
	fNote.clear();
	fScanPending = false;
	fMissingCtagsLogged = false;
	_ApplyFilter();
}


void
SymbolsNavigatorView::Refresh()
{
	if (fHasProject)
		_StartScan();
}


// Runs ctags, or only remembers to when a scan is running or the view is
// not attached yet: _ScanFinished() and AttachedToWindow() start it then.
void
SymbolsNavigatorView::_StartScan()
{
	if (!fHasProject)
		return;
	if (fRunning || Window() == NULL) {
		fScanPending = true;
		return;
	}

	fScanPending = false;
	fOutput.clear();
	fRunGeneration = fGeneration;

	if (fFiles.empty()) {
		_ShowSymbols(std::vector<HaikuCode::IndexedSymbol>(), NULL);
		return;
	}

	std::string error;
	status_t status = B_NO_MEMORY;
	if (fRunner != NULL) {
		status = fRunner->Start(HaikuCode::CtagsCommand(fDirectory, fFiles),
			kMsgCtagsFinished, error, false, kMsgCtagsOutput);
	}
	if (status != B_OK) {
		if (error.empty())
			error = strerror(status);
		BString line(B_TRANSLATE("Could not run ctags: %error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		_ShowSymbols(HaikuCode::ScanFilesForSymbols(fDirectory, fFiles),
			B_TRANSLATE("ctags failed; built-in outline"));
		return;
	}

	fRunning = true;
	_UpdateStatus();
}


void
SymbolsNavigatorView::_ScanFinished(int32 exitCode)
{
	fRunning = false;

	// Clear() and SetProject() since the start make this output stale.
	if (fHasProject && fRunGeneration == fGeneration) {
		if (exitCode == 0) {
			_ShowSymbols(HaikuCode::ParseCtagsOutput(fOutput), NULL);
		} else if (exitCode == kExitNotExecutable) {
			if (!fMissingCtagsLogged) {
				fMissingCtagsLogged = true;
				_Log(B_TRANSLATE("ctags is not installed; install it with "
					"\"pkgman install ctags\" for a complete Symbols "
					"navigator."));
			}
			_ShowSymbols(HaikuCode::ScanFilesForSymbols(fDirectory, fFiles),
				B_TRANSLATE("ctags is not installed; built-in outline"));
		} else {
			BString code;
			code << exitCode;
			BString line(B_TRANSLATE("ctags failed with exit code %code%; "
				"the Symbols navigator shows the built-in outline."));
			line.ReplaceFirst("%code%", code);
			_Log(line.String());
			_ShowSymbols(HaikuCode::ScanFilesForSymbols(fDirectory, fFiles),
				B_TRANSLATE("ctags failed; built-in outline"));
		}
	}
	fOutput.clear();

	if (fScanPending)
		_StartScan();
	else
		_UpdateStatus();
}


void
SymbolsNavigatorView::_ShowSymbols(
	std::vector<HaikuCode::IndexedSymbol> symbols, const char* note)
{
	HaikuCode::SortSymbols(symbols);
	fSymbols = std::move(symbols);
	fNote = note != NULL ? note : "";
	_ApplyFilter();
}


void
SymbolsNavigatorView::_ApplyFilter()
{
	_EmptyList();

	std::vector<HaikuCode::IndexedSymbol> shown
		= HaikuCode::FilterSymbols(fSymbols, fFilterControl->Text());

	// One AddList() instead of an AddItem() per symbol.
	BList items((int32)shown.size() + 1);
	for (const HaikuCode::IndexedSymbol& symbol : shown) {
		std::string path = fDirectory + "/" + symbol.path;
		SymbolItem* item = new (std::nothrow) SymbolItem(
			SymbolLabel(symbol).String(), path.c_str(), symbol.line);
		if (item == NULL)
			break;
		if (!items.AddItem(item)) {
			delete item;
			break;
		}
	}
	if (!fListView->AddList(&items)) {
		for (int32 i = 0; i < items.CountItems(); i++)
			delete static_cast<SymbolItem*>(items.ItemAt(i));
	}

	_UpdateStatus();
}


void
SymbolsNavigatorView::_EmptyList()
{
	std::vector<BListItem*> items;
	for (int32 i = 0; i < fListView->CountItems(); i++)
		items.push_back(fListView->ItemAt(i));
	fListView->MakeEmpty();
	for (BListItem* item : items)
		delete item;
}


void
SymbolsNavigatorView::_UpdateStatus()
{
	if (!fHasProject) {
		fStatusView->SetText(B_TRANSLATE("No project"));
		return;
	}
	if (fRunning) {
		fStatusView->SetText(B_TRANSLATE("Scanning" B_UTF8_ELLIPSIS));
		return;
	}
	if (!fNote.empty()) {
		fStatusView->SetText(fNote.c_str());
		return;
	}

	int32 count = fListView->CountItems();
	if (count == 1) {
		fStatusView->SetText(B_TRANSLATE("1 symbol"));
		return;
	}
	BString countText;
	countText << count;
	BString status(B_TRANSLATE("%count% symbols"));
	status.ReplaceFirst("%count%", countText);
	fStatusView->SetText(status.String());
}


void
SymbolsNavigatorView::_OpenSelection()
{
	SymbolItem* item = dynamic_cast<SymbolItem*>(
		fListView->ItemAt(fListView->CurrentSelection()));
	if (item == NULL || Window() == NULL)
		return;

	// No column: the window selects the whole line.
	BMessage message(kMsgOpenFileAtLine);
	message.AddString("path", item->Path());
	message.AddInt32("line", item->Line());
	Window()->PostMessage(&message);
}


void
SymbolsNavigatorView::_Log(const char* line)
{
	if (Window() == NULL)
		return;

	BMessage message(kMsgLogLine);
	message.AddString("line", line);
	Window()->PostMessage(&message);
}
