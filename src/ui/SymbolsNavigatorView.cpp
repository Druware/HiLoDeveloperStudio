/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SymbolsNavigatorView.h"

#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <OutlineListView.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <math.h>
#include <new>
#include <string.h>
#include <utility>

#include "BuildRunner.h"
#include "FileIcons.h"
#include "Messages.h"
#include "PluralText.h"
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


// The badge of a kind: a letter on a coloured rounded square, as Xcode
// shows them.
struct KindBadge {
	const char*		letter;
	rgb_color		color;
};


// A row of a symbol, or of a scope without one, with its absolute path,
// 1-based line and row key, drawn after the badge of its kind.
class SymbolItem : public BStringItem {
public:
								SymbolItem(const char* label,
									const char* path, int32 line,
									const char* key,
									const KindBadge& badge);

			const char*			Path() const;
			int32				Line() const;
			const char*			Key() const;

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete = false);
	virtual	void				Update(BView* owner, const BFont* font);

private:
			BString				fPath;
			int32				fLine;
			BString				fKey;
			KindBadge			fBadge;
			float				fTextBaseline;
};


static const rgb_color kNamespaceColor = { 120, 124, 140, 255 };
static const rgb_color kClassColor = { 148, 86, 204, 255 };
static const rgb_color kStructColor = { 176, 104, 196, 255 };
static const rgb_color kEnumColor = { 222, 136, 44, 255 };
static const rgb_color kConstantColor = { 190, 120, 48, 255 };
static const rgb_color kMethodColor = { 58, 123, 213, 255 };
static const rgb_color kFunctionColor = { 60, 160, 90, 255 };
static const rgb_color kVariableColor = { 42, 157, 154, 255 };
static const rgb_color kMacroColor = { 200, 75, 75, 255 };
static const rgb_color kTypeColor = { 154, 123, 79, 255 };
static const rgb_color kOtherColor = { 140, 140, 140, 255 };


// The badge of the node's kind, by ctags' kind names; a function inside a
// scope is a method. A scope without a symbol of its own gets a neutral
// dot, as it may be a class or a namespace.
static KindBadge
BadgeFor(const HiLo::SymbolNode& node)
{
	if (!node.hasSymbol)
		return { "\xE2\x80\xA2", kOtherColor };

	const std::string& kind = node.symbol.kind;
	if (kind == "namespace")
		return { "N", kNamespaceColor };
	if (kind == "class")
		return { "C", kClassColor };
	if (kind == "struct")
		return { "S", kStructColor };
	if (kind == "union")
		return { "U", kStructColor };
	if (kind == "enum")
		return { "E", kEnumColor };
	if (kind == "enumerator")
		return { "K", kConstantColor };
	if (kind == "function" || kind == "prototype" || kind == "method") {
		return node.symbol.scope.empty() ? KindBadge{ "F", kFunctionColor }
			: KindBadge{ "M", kMethodColor };
	}
	if (kind == "member" || kind == "field" || kind == "variable"
		|| kind == "externvar") {
		return { "V", kVariableColor };
	}
	if (kind == "macro" || kind == "define")
		return { "#", kMacroColor };
	if (kind == "typedef" || kind == "alias")
		return { "T", kTypeColor };
	return { "?", kOtherColor };
}


SymbolItem::SymbolItem(const char* label, const char* path, int32 line,
	const char* key, const KindBadge& badge)
	:
	BStringItem(label),
	fPath(path),
	fLine(line),
	fKey(key),
	fBadge(badge),
	fTextBaseline(0)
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


const char*
SymbolItem::Key() const
{
	return fKey.String();
}


// As IconStringItem draws its icon, with the badge in the icon's place:
// the list's file icon size, a bold white letter centred on the colour.
// BListView::DrawItem() has set the text colour.
void
SymbolItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	if (Text() == NULL)
		return;

	const rgb_color lowColor = owner->LowColor();
	const rgb_color textColor = owner->HighColor();
	if (IsSelected() || complete) {
		const rgb_color color = IsSelected()
			? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : owner->ViewColor();
		owner->SetLowColor(color);
		owner->FillRect(frame, B_SOLID_LOW);
	} else
		owner->SetLowColor(owner->ViewColor());

	const float spacing = be_control_look->DefaultLabelSpacing();
	const float size = FileIcons::IconSize();
	const float top = floorf((frame.top + frame.bottom - size + 1) / 2.0f);
	const BRect badge(frame.left + spacing, top, frame.left + spacing + size
		- 1, top + size - 1);
	owner->SetHighColor(fBadge.color);
	owner->FillRoundRect(badge, 3, 3);

	BFont font;
	owner->GetFont(&font);
	BFont badgeFont(font);
	badgeFont.SetFace(B_BOLD_FACE);
	badgeFont.SetSize(roundf(size * 0.7f));
	font_height height;
	badgeFont.GetHeight(&height);
	const float letterWidth = badgeFont.StringWidth(fBadge.letter);

	const drawing_mode mode = owner->DrawingMode();
	owner->SetDrawingMode(B_OP_OVER);
	owner->SetFont(&badgeFont, B_FONT_SIZE | B_FONT_FACE);
	owner->SetHighColor(255, 255, 255);
	owner->DrawString(fBadge.letter, BPoint(
		badge.left + floorf((size - letterWidth) / 2.0f),
		badge.top + floorf((size + height.ascent - height.descent) / 2.0f)));
	owner->SetFont(&font, B_FONT_SIZE | B_FONT_FACE);
	owner->SetDrawingMode(mode);

	owner->SetHighColor(textColor);
	owner->MovePenTo(badge.right + 1 + spacing, frame.top + fTextBaseline);
	owner->DrawString(Text());

	owner->SetLowColor(lowColor);
}


// Leaves room for the badge before the label, and makes the row high
// enough for it, with the label centred.
void
SymbolItem::Update(BView* owner, const BFont* font)
{
	BStringItem::Update(owner, font);

	const float size = FileIcons::IconSize();
	SetWidth(Width() + size + be_control_look->DefaultLabelSpacing());

	fTextBaseline = BaselineOffset();
	const float minimumHeight = size + 2;
	if (Height() < minimumHeight) {
		fTextBaseline += floorf((minimumHeight - Height()) / 2.0f);
		SetHeight(minimumHeight);
	}
}


// "Name — kind", the kind names being ctags' own; a scope without a
// symbol, or a symbol without a kind, shows its name alone.
static BString
SymbolLabel(const HiLo::SymbolNode& node)
{
	if (!node.hasSymbol || node.symbol.kind.empty())
		return BString(node.name.c_str());

	BString label(B_TRANSLATE("%name% \xE2\x80\x94 %kind%"));
	label.ReplaceFirst("%name%", node.name.c_str());
	label.ReplaceFirst("%kind%", node.symbol.kind.c_str());
	return label;
}


// The state remembered for the row, else the default.
static bool
ExpandedState(const std::map<std::string, bool>& states,
	const std::string& key, bool defaultState)
{
	std::map<std::string, bool>::const_iterator found = states.find(key);
	return found != states.end() ? found->second : defaultState;
}


SymbolsNavigatorView::SymbolsNavigatorView()
	:
	BGroupView("symbolsNavigator", B_VERTICAL, 0),
	fRunner(NULL),
	fHasProject(false),
	fShownCount(0),
	fListFiltered(false),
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

	fListView = new (std::nothrow) BOutlineListView("symbols");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgSymbolSelected));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgSymbolSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView("symbolsScroll",
		fListView, 0, false, true, B_FANCY_BORDER);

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
		.AddGroup(B_VERTICAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS, 0, B_USE_HALF_ITEM_INSETS, 0)
			.Add(scrollView)
		.End()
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
SymbolsNavigatorView::SetProject(const HiLo::Project& project)
{
	// The output of a scan still running is for the old file list.
	fGeneration++;

	if (!fHasProject || project.directory != fDirectory) {
		// Another project: its symbols must not be shown with the paths of
		// the previous one, and it gets its own ctags hint and rows.
		fSymbols.clear();
		fNote.clear();
		fMissingCtagsLogged = false;
		_EmptyList();
		fExpanded.clear();
		_ApplyFilter();
	}

	fHasProject = true;
	fDirectory = project.directory;
	fFiles = HiLo::SymbolSourceFiles(HiLo::AllFiles(project));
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
	_EmptyList();
	fExpanded.clear();
	_ApplyFilter();
}


void
SymbolsNavigatorView::Refresh()
{
	if (fHasProject)
		_StartScan();
}


const std::vector<HiLo::IndexedSymbol>&
SymbolsNavigatorView::Symbols() const
{
	return fSymbols;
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
		_ShowSymbols(std::vector<HiLo::IndexedSymbol>(), NULL);
		return;
	}

	std::string error;
	status_t status = B_NO_MEMORY;
	if (fRunner != NULL) {
		status = fRunner->Start(HiLo::CtagsCommand(fDirectory, fFiles),
			kMsgCtagsFinished, error, false, kMsgCtagsOutput);
	}
	if (status != B_OK) {
		if (error.empty())
			error = strerror(status);
		BString line(B_TRANSLATE("Could not run ctags: %error%"));
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		_ShowSymbols(HiLo::ScanFilesForSymbols(fDirectory, fFiles),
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
			_ShowSymbols(HiLo::ParseCtagsOutput(fOutput), NULL);
		} else if (exitCode == kExitNotExecutable) {
			if (!fMissingCtagsLogged) {
				fMissingCtagsLogged = true;
				_Log(B_TRANSLATE("ctags is not installed; install it with "
					"\"pkgman install ctags\" for a complete Symbols "
					"navigator."));
			}
			_ShowSymbols(HiLo::ScanFilesForSymbols(fDirectory, fFiles),
				B_TRANSLATE("ctags is not installed; built-in outline"));
		} else {
			BString code;
			code << exitCode;
			BString line(B_TRANSLATE("ctags failed with exit code %code%; "
				"the Symbols navigator shows the built-in outline."));
			line.ReplaceFirst("%code%", code);
			_Log(line.String());
			_ShowSymbols(HiLo::ScanFilesForSymbols(fDirectory, fFiles),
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
	std::vector<HiLo::IndexedSymbol> symbols, const char* note)
{
	HiLo::SortSymbols(symbols);
	fSymbols = std::move(symbols);
	fNote = note != NULL ? note : "";
	_ApplyFilter();
}


// Rebuilds the outline of the symbols the filter keeps: scopes collapsed
// unless the user expanded them, everything expanded while the filter
// holds text.
void
SymbolsNavigatorView::_ApplyFilter()
{
	_RememberExpanded();
	_EmptyList();

	const std::string filter = fFilterControl->Text();
	const bool filtered = !filter.empty();
	const std::vector<HiLo::IndexedSymbol> shown
		= HiLo::FilterSymbols(fSymbols, filter);
	fShownCount = shown.size();

	_AddNodes(HiLo::BuildSymbolOutline(shown), NULL, "", filtered);
	fListFiltered = filtered;

	_UpdateStatus();
}


// The top level is appended in order. AddUnder() inserts right after the
// superitem, before its other children, so below it the nodes are added
// last to first, each followed by its own children.
void
SymbolsNavigatorView::_AddNodes(
	const std::vector<HiLo::SymbolNode>& nodes, BListItem* parent,
	const std::string& parentKey, bool filtered)
{
	for (size_t i = 0; i < nodes.size(); i++) {
		const HiLo::SymbolNode& node
			= nodes[parent == NULL ? i : nodes.size() - 1 - i];
		const std::string key = parentKey.empty()
			? node.name : parentKey + "\n" + node.name;
		const std::string path = fDirectory + "/" + node.path;
		SymbolItem* item = new (std::nothrow) SymbolItem(
			SymbolLabel(node).String(), path.c_str(), node.line, key.c_str(),
			BadgeFor(node));
		if (item == NULL)
			return;
		if (!node.children.empty()) {
			item->SetExpanded(filtered
				|| ExpandedState(fExpanded, key, false));
		}
		const bool added = parent == NULL ? fListView->AddItem(item)
			: fListView->AddUnder(item, parent);
		if (!added) {
			delete item;
			continue;
		}
		_AddNodes(node.children, item, key, filtered);
	}
}


// Keeps the expanded state of each row with children, unless the list was
// built for a filter, which expands everything.
void
SymbolsNavigatorView::_RememberExpanded()
{
	if (fListFiltered)
		return;

	for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
		BListItem* item = fListView->FullListItemAt(i);
		if (fListView->CountItemsUnder(item, true) == 0)
			continue;
		if (SymbolItem* symbol = dynamic_cast<SymbolItem*>(item))
			fExpanded[symbol->Key()] = item->IsExpanded();
	}
}


void
SymbolsNavigatorView::_EmptyList()
{
	std::vector<BListItem*> items;
	for (int32 i = 0; i < fListView->FullListCountItems(); i++)
		items.push_back(fListView->FullListItemAt(i));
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

	fStatusView->SetText(PluralText(
		B_TRANSLATE("{0, plural, one{# symbol} other{# symbols}}"),
		(int32)fShownCount).String());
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
