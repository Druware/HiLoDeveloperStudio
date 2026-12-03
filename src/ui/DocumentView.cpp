/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DocumentView.h"

#include <Alert.h>
#include <CardLayout.h>
#include <CardView.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <File.h>
#include <Font.h>
#include <GroupLayout.h>
#include <Layout.h>
#include <LayoutBuilder.h>
#include <LayoutItem.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Node.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <SplitView.h>
#include <String.h>
#include <StringView.h>
#include <Window.h>
#include <algorithm>
#include <math.h>
#include <new>
#include <stdint.h>
#include <string>
#include <string.h>
#include <sys/stat.h>
#include <vector>

#include "AtomicFile.h"
#include "BuildRunner.h"
#include "DiffView.h"
#include "GitChanges.h"
#include "GutterView.h"
#include "Json.h"
#include "JsonOutline.h"
#include "JsonPreviewView.h"
#include "MarkdownPreviewView.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DocumentView"


static const bigtime_t kRescanDelay = 400000;
// Caret moves and scrolling within this time make one preview sync.
static const bigtime_t kPreviewSyncDelay = 100000;
// Edits of a JSON document within this time make one parse.
static const bigtime_t kJsonUpdateDelay = 100000;

// Typing that pauses this long diffs the text against HEAD again.
static const bigtime_t kChangesDelay = 400000;
// Typing that pauses this long sends the text to the language server.
static const bigtime_t kEditedDelay = 250000;

// The items of a Markdown or a JSON document's split.
enum {
	kTextItem = 0,
	kPreviewItem
};

// The cards below the jump bar.
enum {
	kEditorCard = 0,
	kChangesCard
};

enum {
	kMsgChangesOutput			= 'dcOt',
		// string "line"
	kMsgChangesFinished			= 'dcFn',
		// int32 "exit_code"
	kMsgUpdateChanges			= 'dcUp',
	kMsgEditedTimer				= 'dcEd'
};


static const char*
KindPrefix(HiLo::SymbolKind kind)
{
	switch (kind) {
		case HiLo::SymbolKind::Class:
			return "class ";
		case HiLo::SymbolKind::Struct:
			return "struct ";
		case HiLo::SymbolKind::Enum:
			return "enum ";
		case HiLo::SymbolKind::Namespace:
			return "namespace ";
		case HiLo::SymbolKind::Macro:
			return "#define ";
		case HiLo::SymbolKind::Heading:
			return "";
		case HiLo::SymbolKind::Function:
			break;
	}
	return "fn ";
}


// Whole seconds: two changes within the same second that keep the size are
// not told apart.
static HiLo::FileStamp
StampFor(const struct stat& info)
{
	HiLo::FileStamp stamp;
	stamp.exists = true;
	stamp.modificationTime = (int64)info.st_mtime;
	stamp.size = info.st_size;
	return stamp;
}


DocumentView::DocumentView(HiLo::SourceLanguage language,
	bool readOnly)
	:
	BGroupView("document", B_VERTICAL, 0),
	fPreviewSplit(NULL),
	fPreview(NULL),
	fJsonPreview(NULL),
	fLanguage(language),
	fRescanRunner(NULL),
	fPreviewSyncRunner(NULL),
	fJsonUpdateRunner(NULL),
	fEditedRunner(NULL),
	fHasParseError(false),
	fParseAnnotation(),
	fReadOnly(readOnly),
	fReportedModified(false),
	fDiskChangedSinceLoad(false),
	fReportedDeleted(false),
	fCards(NULL),
	fDiffView(NULL),
	fGitRunner(NULL),
	fChangesRunner(NULL),
	fCommittedKnown(false),
	fInRepository(false),
	fChangesErrorLogged(false),
	fChangesStep(kChangesStepNone),
	fChangesGeneration(0),
	fChangesRunGeneration(0),
	fChangesRefreshPending(false)
{
	const bool markdown = language == HiLo::SourceLanguage::Markdown;
	const bool json = language == HiLo::SourceLanguage::Json;

	// A tab must not cap the editor: its size comes from the split weights
	// and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fPathView = new (std::nothrow) BStringView("path", "");
	fPathView->SetTruncation(B_TRUNCATE_MIDDLE);
	fPathView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fPathView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BStringView* separator = new (std::nothrow) BStringView("separator",
		"\xE2\x80\xBA");

	fSymbolMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE_COMMENT("Symbols",
		"Pop-up menu of the symbols in the file"));
	fSymbolField = new (std::nothrow) BMenuField("symbols", NULL,
		fSymbolMenu);
	// Long symbol names must not widen the window.
	fSymbolField->SetExplicitMinSize(BSize(80, B_SIZE_UNSET));
	fSymbolField->SetExplicitMaxSize(BSize(320, B_SIZE_UNSET));

	fTextView = new (std::nothrow) SourceTextView("editor");
	// A non-wrapping text view reports its longest line as its minimum
	// width; fixed limits keep the window from growing with the content.
	fTextView->SetExplicitMinSize(BSize(200, 100));
	fTextView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fTextView->SetStylable(false);
	fTextView->ApplyEditorFont();
	// Markdown is prose: its lines wrap at the view's width.
	fTextView->SetWordWrap(markdown);
	// SetWordWrap() scrolls the still unattached view by its left inset.
	fTextView->ScrollTo(B_ORIGIN);
	// Padding that sticks: SetText() on a view that is not laid out yet
	// recomputes the default insets from an editable/selectable state of
	// false and would zero them. SetInsets() ignores a call that changes
	// nothing, so the insets are first changed and then set.
	const float inset = floorf(be_control_look->DefaultLabelSpacing() / 2.0f);
	fTextView->SetInsets(0, 0, 0, 0);
	fTextView->SetInsets(inset, 1, inset, 1);
	fTextView->MakeEditable(false);
	fTextView->MakeSelectable(false);
	fTextView->SetDocument(this);

	// Wrapped lines never need a horizontal scroll bar.
	BScrollView* scrollView = new (std::nothrow) BScrollView("editorScroll",
		fTextView, 0, !markdown, true, B_NO_BORDER);

	fDiffView = new (std::nothrow) DiffView();
	BScrollView* diffScrollView = new (std::nothrow) BScrollView(
		"diffScroll", fDiffView, 0, true, true, B_NO_BORDER);

	fCards = new (std::nothrow) BCardView("documentCards");

	// The jump bar stays above both cards.
	BGroupLayout* jumpBar;
	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.GetLayout(&jumpBar)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fPathView)
			.Add(separator)
			.Add(fSymbolField)
		.End()
		.Add(fCards);
	if (readOnly) {
		jumpBar->AddView(new (std::nothrow) BStringView("readOnly",
			B_TRANSLATE_COMMENT("Read Only",
				"In the jump bar of a document that cannot be edited")));
	}

	BLayoutBuilder::Cards<> cards(fCards);
	if (markdown) {
		// Line numbers of wrapped lines would not match the rows, so a
		// Markdown document has no gutter.
		fPreview = new (std::nothrow) MarkdownPreviewView();
		cards
			.AddSplit(B_HORIZONTAL, 0)
				.GetSplitView(&fPreviewSplit)
				.Add(scrollView, 1.0f)
				.Add(fPreview, 1.0f)
				// Preview Only collapses the text item; a drag must not.
				.SetCollapsible(kTextItem, false)
				.SetCollapsible(kPreviewItem, true)
			.End();
	} else {
		// The gutter has a fixed width and an unlimited height, so it leaves
		// the size limits of the editor to the scroll view.
		GutterView* gutter = new (std::nothrow) GutterView(fTextView);
		fTextView->SetGutter(gutter);
		if (json) {
			// The text keeps its gutter and its unwrapped lines; the group
			// of both is the split's text item.
			fJsonPreview = new (std::nothrow) JsonPreviewView(this);
			cards
				.AddSplit(B_HORIZONTAL, 0)
					.GetSplitView(&fPreviewSplit)
					.AddGroup(B_HORIZONTAL, 0, 1.0f)
						.Add(gutter)
						.Add(scrollView)
					.End()
					.Add(fJsonPreview, 1.0f)
					// Preview Only collapses the text item; a drag must not.
					.SetCollapsible(kTextItem, false)
					.SetCollapsible(kPreviewItem, true)
				.End();
		} else {
			cards
				.AddGroup(B_HORIZONTAL, 0)
					.Add(gutter)
					.Add(scrollView)
				.End();
		}
	}
	// A card layout's maximum is the smallest maximum of its cards; the
	// diff's is unlimited, like the editor's.
	cards
		.Add(diffScrollView)
		.SetVisibleItem(kEditorCard);

	_RescanSymbols();
}


DocumentView::~DocumentView()
{
	delete fRescanRunner;
	delete fPreviewSyncRunner;
	delete fJsonUpdateRunner;
	delete fEditedRunner;
	delete fChangesRunner;
	// Waits for a git process that still runs.
	delete fGitRunner;
}


void
DocumentView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	// Menu items can only target a handler that has a looper.
	fSymbolMenu->SetTargetForItems(this);

	// Its messenger needs the looper too.
	if (fGitRunner == NULL)
		fGitRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	RefreshChanges();
}


void
DocumentView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgJumpToSymbol:
		{
			int32 line;
			if (message->FindInt32("line", &line) == B_OK)
				GoToLine(line + 1);
			break;
		}

		case kMsgRescanSymbols:
			delete fRescanRunner;
			fRescanRunner = NULL;
			_RescanSymbols();
			break;

		case kMsgSyncPreview:
			delete fPreviewSyncRunner;
			fPreviewSyncRunner = NULL;
			_SyncPreview();
			break;

		case kMsgUpdateJsonPreview:
			delete fJsonUpdateRunner;
			fJsonUpdateRunner = NULL;
			_UpdateJsonPreview();
			break;

		case kMsgJsonRowSelected:
			_JumpToSelectedRow();
			break;

		case kMsgChangesOutput:
		{
			const char* line;
			if (fChangesStep != kChangesStepNone
				&& message->FindString("line", &line) == B_OK) {
				fGitOutput.push_back(line);
			}
			break;
		}

		case kMsgChangesFinished:
			_ChangesStepFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgUpdateChanges:
			delete fChangesRunner;
			fChangesRunner = NULL;
			_UpdateChanges();
			break;

		case kMsgEditedTimer:
			delete fEditedRunner;
			fEditedRunner = NULL;
			_TellWindow(kMsgDocumentEdited);
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


status_t
DocumentView::OpenFile(const entry_ref& ref)
{
	BFile file(&ref, B_READ_ONLY);
	status_t status = file.InitCheck();
	if (status != B_OK)
		return status;

	// Taken before reading: a change while reading is then noticed later.
	struct stat info;
	status = file.GetStat(&info);
	if (status != B_OK)
		return status;

	off_t size;
	status = file.GetSize(&size);
	if (status != B_OK)
		return status;
	// BString and BTextView address text with int32 offsets.
	if (size >= INT32_MAX)
		return B_FILE_TOO_LARGE;

	BString text;
	if (size > 0) {
		char* buffer = text.LockBuffer(size);
		if (buffer == NULL)
			return B_NO_MEMORY;
		ssize_t bytesRead = file.Read(buffer, size);
		text.UnlockBuffer(bytesRead >= 0 ? bytesRead : 0);
		if (bytesRead < 0)
			return bytesRead;
		if (bytesRead != size)
			return B_IO_ERROR;
	}

	BPath path;
	status = path.SetTo(&ref);
	if (status != B_OK)
		return status;

	fRef = ref;
	fPath = path;
	fDiskStamp = StampFor(info);
	fDiskChangedSinceLoad = false;
	fReportedDeleted = false;
	fLanguage = HiLo::SourceLanguageForPath(fPath.Path());
	fTextView->SetLanguage(fLanguage);
	// Toggling undo drops the undo history of the previous file.
	fTextView->SetDoesUndo(false);
	fTextView->LoadText(text.String(), text.Length());
	fTextView->SetDoesUndo(true);
	fTextView->SetModified(false);
	fReportedModified = false;
	fTextView->MakeEditable(!fReadOnly);
	fTextView->MakeSelectable(true);
	fTextView->Select(0, 0);
	fTextView->ScrollToOffset(0);
	fPathView->SetText(fPath.Path());

	// The load's own edits scheduled these; the rescan below does both.
	delete fRescanRunner;
	fRescanRunner = NULL;
	delete fJsonUpdateRunner;
	fJsonUpdateRunner = NULL;
	delete fEditedRunner;
	fEditedRunner = NULL;
	_TellWindow(kMsgDocumentLoaded);
	_RescanSymbols();

	// Another file, or this one reloaded: HEAD is read again, and a run
	// still in flight is ignored. Until then nothing counts as changed.
	delete fChangesRunner;
	fChangesRunner = NULL;
	fChangesGeneration++;
	fGitRoot.clear();
	fGitPath.clear();
	fCommittedLines.clear();
	fCommittedKnown = false;
	fInRepository = false;
	fChangesErrorLogged = false;
	_RecomputeChanges();
	RefreshChanges();
	return B_OK;
}


// Writes a temporary file next to the original, gives it the original's
// permissions and attributes (the MIME type among them), and renames it over
// the original, so a failure never leaves a half-written file.
status_t
DocumentView::Save()
{
	if (CurrentPath() == NULL)
		return B_NO_INIT;
	if (!_ConfirmOverwrite())
		return B_CANCELED;

	status_t status = WriteFileAtomically(fRef, fTextView->Text(),
		fTextView->TextLength());
	if (status != B_OK)
		return status;

	fTextView->SetModified(false);
	fReportedModified = false;
	// After the rename the file is a new node with a new modification time.
	// Without a stamp no change is noticed until the next load.
	if (_ReadDiskStamp(fDiskStamp) != B_OK)
		fDiskStamp = HiLo::FileStamp();
	fDiskChangedSinceLoad = false;
	fReportedDeleted = false;
	// A save often follows a commit or a checkout made elsewhere.
	RefreshChanges();
	_TellWindow(kMsgDocumentSaved);
	return B_OK;
}


bool
DocumentView::IsModified() const
{
	return fTextView->IsModified();
}


bool
DocumentView::IsReadOnly() const
{
	return fReadOnly;
}


const char*
DocumentView::CurrentPath() const
{
	if (fPath.InitCheck() != B_OK)
		return NULL;
	return fPath.Path();
}


const entry_ref&
DocumentView::Ref() const
{
	return fRef;
}


bool
DocumentView::CheckDiskChange(BString& logLine)
{
	logLine = "";
	HiLo::FileStamp current;
	if (CurrentPath() == NULL || _ReadDiskStamp(current) != B_OK)
		return false;

	switch (HiLo::ClassifyDiskChange(fDiskStamp, current,
			IsModified())) {
		case HiLo::DiskChange::None:
			if (current.exists)
				fReportedDeleted = false;
			return false;

		case HiLo::DiskChange::Deleted:
			if (!fReportedDeleted) {
				fReportedDeleted = true;
				logLine = B_TRANSLATE(
					"%path% was deleted on disk; Save recreates it.");
				logLine.ReplaceFirst("%path%", CurrentPath());
			}
			return false;

		case HiLo::DiskChange::AskToReload:
			fReportedDeleted = false;
			if (!_AskToReload()) {
				// Keep Mine: this version is not asked about again, and
				// the next Save warns.
				fDiskStamp = current;
				fDiskChangedSinceLoad = true;
				return false;
			}
			break;

		case HiLo::DiskChange::ReloadSilently:
			fReportedDeleted = false;
			break;
	}

	const status_t status = _Reload();
	if (status == B_OK)
		return true;

	// The text stays; this version is not tried again, and the next Save
	// warns.
	fDiskStamp = current;
	fDiskChangedSinceLoad = true;
	logLine = B_TRANSLATE("Could not reload \"%path%\": %error%");
	logLine.ReplaceFirst("%path%", CurrentPath());
	logLine.ReplaceFirst("%error%", strerror(status));
	return false;
}


status_t
DocumentView::_ReadDiskStamp(HiLo::FileStamp& stamp) const
{
	stamp = HiLo::FileStamp();
	BNode node(fPath.Path());
	status_t status = node.InitCheck();
	if (status == B_ENTRY_NOT_FOUND)
		return B_OK;
	if (status != B_OK)
		return status;

	struct stat info;
	status = node.GetStat(&info);
	if (status != B_OK)
		return status;
	stamp = StampFor(info);
	return B_OK;
}


// Keep Mine is the default and the escape button.
bool
DocumentView::_AskToReload()
{
	BString text(B_TRANSLATE("%name% was changed on disk. Reload it and "
		"discard your edits?"));
	text.ReplaceFirst("%name%", fRef.name);
	BAlert* alert = new (std::nothrow) BAlert(
		B_TRANSLATE("File Changed on Disk"), text.String(),
		B_TRANSLATE("Reload"), B_TRANSLATE("Keep Mine"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL)
		return false;
	alert->SetShortcut(1, B_ESCAPE);
	return alert->Go() == 0;
}


// Asks when the file changed on disk since it was loaded or saved last, or
// after Keep Mine; a deleted file is recreated without a question. Cancel
// is the default and the escape button.
bool
DocumentView::_ConfirmOverwrite()
{
	HiLo::FileStamp current;
	if (_ReadDiskStamp(current) != B_OK || !current.exists)
		return true;
	if (!fDiskChangedSinceLoad
		&& HiLo::ClassifyDiskChange(fDiskStamp, current, true)
			!= HiLo::DiskChange::AskToReload) {
		return true;
	}

	BString text(B_TRANSLATE("%name% was changed on disk since you opened "
		"it. Overwrite it?"));
	text.ReplaceFirst("%name%", fRef.name);
	BAlert* alert = new (std::nothrow) BAlert(
		B_TRANSLATE("File Changed on Disk"), text.String(),
		B_TRANSLATE("Overwrite"), B_TRANSLATE("Cancel"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL)
		return false;
	alert->SetShortcut(1, B_ESCAPE);
	if (alert->Go() != 0)
		return false;

	// A save that then fails does not ask again about this version.
	fDiskStamp = current;
	fDiskChangedSinceLoad = false;
	return true;
}


// Through OpenFile(), as the first load, keeping the selection and the
// scroll position as far as the new text reaches. The path is resolved
// again, since a checkout may have recreated the file's directory.
status_t
DocumentView::_Reload()
{
	int32 selectionStart;
	int32 selectionEnd;
	fTextView->GetSelection(&selectionStart, &selectionEnd);
	const BPoint scrollPosition = fTextView->Bounds().LeftTop();

	entry_ref ref;
	if (get_ref_for_path(fPath.Path(), &ref) != B_OK)
		ref = fRef;
	status_t status = OpenFile(ref);
	if (status != B_OK)
		return status;

	const int32 length = fTextView->TextLength();
	fTextView->Select(std::min(selectionStart, length),
		std::min(selectionEnd, length));

	// The bottom of the last row, as in _ScrollToLine(). The view clamps
	// the horizontal position to its scroll bar's range.
	float lastHeight;
	const float textBottom = fTextView->PointAt(length, &lastHeight).y
		+ lastHeight - 1;
	const float maxTop = std::max(0.0f,
		textBottom - fTextView->Bounds().Height());
	fTextView->ScrollTo(BPoint(std::max(0.0f, scrollPosition.x),
		std::min(maxTop, std::max(0.0f, scrollPosition.y))));
	return B_OK;
}


void
DocumentView::GoToLine(int32 line)
{
	const int32 lineCount = fTextView->NumberedLineCount();
	if (CurrentPath() == NULL || line < 1 || line > lineCount)
		return;

	// Without the newline, so that the selection end, and with it the
	// current line, stays on the requested line.
	int32 start = fTextView->OffsetOfLine(line);
	int32 end = line < lineCount
		? fTextView->OffsetOfLine(line + 1) - 1 : fTextView->TextLength();
	RevealEditor();
	fTextView->Select(start, end);
	_ScrollToLine(line);
	fTextView->MakeFocus(true);
}


void
DocumentView::SelectRange(int32 line, int32 column, int32 length)
{
	const int32 lineCount = fTextView->NumberedLineCount();
	if (CurrentPath() == NULL || line < 1 || line > lineCount)
		return;

	const int32 lineStart = fTextView->OffsetOfLine(line);
	const int32 lineEnd = line < lineCount
		? fTextView->OffsetOfLine(line + 1) - 1 : fTextView->TextLength();
	const int32 start = lineStart
		+ std::min(std::max(column, (int32)0), lineEnd - lineStart);
	const int32 end = start
		+ std::min(std::max(length, (int32)0), fTextView->TextLength() - start);
	RevealEditor();
	fTextView->Select(start, end);
	_ScrollToLine(line);
	fTextView->MakeFocus(true);
}


// The line goes about a third down the view, without scrolling past the
// end of the text; the line start stays visible. Positions come from
// offsets, so a wrapped line is found by its first row.
void
DocumentView::_ScrollToLine(int32 line)
{
	const BPoint lineStart = fTextView->PointAt(
		fTextView->OffsetOfLine(line));
	// The bottom of the last row, the empty one after a final newline
	// included.
	float lastHeight;
	const float textBottom = fTextView->PointAt(fTextView->TextLength(),
		&lastHeight).y + lastHeight - 1;
	const BRect bounds = fTextView->Bounds();
	const float maxTop = std::max(0.0f, textBottom - bounds.Height());
	const float top = std::min(maxTop, std::max(0.0f,
		lineStart.y - bounds.Height() / 3));
	const float left = lineStart.x < bounds.left ? 0.0f : bounds.left;
	fTextView->ScrollTo(BPoint(left, top));
}


// A JSON document keeps its parse error among the window's annotations.
void
DocumentView::SetAnnotations(
	const std::vector<SourceTextView::Annotation>& annotations)
{
	if (fJsonPreview == NULL || !fHasParseError) {
		fTextView->SetAnnotations(annotations);
		return;
	}

	std::vector<SourceTextView::Annotation> withParseError(annotations);
	withParseError.push_back(fParseAnnotation);
	fTextView->SetAnnotations(withParseError);
}


// A JSON document keeps its parse error.
void
DocumentView::ClearAnnotations()
{
	if (fJsonPreview != NULL)
		_ShowParseAnnotation();
	else
		fTextView->ClearAnnotations();
}


void
DocumentView::SetBreakpointLines(const std::set<int32>& lines)
{
	fTextView->SetBreakpointLines(lines);
}


void
DocumentView::SetExecutionLine(int32 line)
{
	fTextView->SetExecutionLine(line);
}


SourceTextView*
DocumentView::TextView() const
{
	return fTextView;
}


HiLo::SourceLanguage
DocumentView::Language() const
{
	return fLanguage;
}


bool
DocumentView::HasPreview() const
{
	return fPreviewSplit != NULL;
}


// A hidden Markdown preview is not kept up to date, so showing it renders
// it; a hidden JSON preview is, since its parse also feeds the parse
// annotation. A hidden editor keeps no focus, so that typing does not edit
// unseen text; showing it again focuses it.
void
DocumentView::SetPaneLayout(MarkdownLayout layout)
{
	if (fPreviewSplit == NULL)
		return;
	// A layout is chosen to be seen, so the editor card comes back.
	SetChangesVisible(false);
	if (layout == PaneLayout())
		return;

	const bool editorWasVisible = _IsSplitItemVisible(kTextItem);
	const bool previewWasVisible = _IsSplitItemVisible(kPreviewItem);
	fPreviewSplit->SetItemCollapsed(kTextItem, layout == kPreviewOnly);
	fPreviewSplit->SetItemCollapsed(kPreviewItem, layout == kEditorOnly);

	if (!previewWasVisible) {
		_RenderPreview();
		// The caret may have moved while the preview was hidden.
		_SchedulePreviewSync();
	}
	if (layout == kPreviewOnly) {
		if (fTextView->IsFocus())
			fTextView->MakeFocus(false);
	} else if (!editorWasVisible && Window() != NULL)
		fTextView->MakeFocus(true);
}


MarkdownLayout
DocumentView::PaneLayout() const
{
	if (fPreviewSplit == NULL)
		return kEditorOnly;
	if (!_IsSplitItemVisible(kTextItem))
		return kPreviewOnly;
	return _IsSplitItemVisible(kPreviewItem) ? kEditorAndPreview : kEditorOnly;
}


bool
DocumentView::IsPreviewVisible() const
{
	return fPreviewSplit != NULL && _IsSplitItemVisible(kPreviewItem);
}


void
DocumentView::RevealEditor()
{
	SetChangesVisible(false);
	if (PaneLayout() == kPreviewOnly)
		SetPaneLayout(kEditorAndPreview);
}


void
DocumentView::RefreshChanges()
{
	if (CurrentPath() == NULL)
		return;

	// Detached, its messenger would lose the results; AttachedToWindow()
	// refreshes.
	if (fGitRunner == NULL || Window() == NULL
		|| fChangesStep != kChangesStepNone) {
		fChangesRefreshPending = true;
		return;
	}
	_StartChangesRefresh();
}


bool
DocumentView::HasChanges() const
{
	return !fChanges.IsEmpty();
}


bool
DocumentView::IsShowingChanges() const
{
	return fCards->CardLayout()->VisibleIndex() == kChangesCard;
}


// The editor keeps its selection and scroll position while the Changes view
// is shown, so switching back returns to the same place. A hidden editor
// keeps no focus, as with Preview Only, so that typing does not edit unseen
// text.
void
DocumentView::SetChangesVisible(bool visible)
{
	if (visible == IsShowingChanges())
		return;

	if (visible) {
		fCards->CardLayout()->SetVisibleItem(kChangesCard);
		if (fTextView->IsFocus())
			fTextView->MakeFocus(false);
		// The edits of the last moments may not be diffed yet.
		if (fCommittedKnown)
			_RecomputeChanges();
		else
			fDiffView->SetDiff(fChanges);
		return;
	}

	fCards->CardLayout()->SetVisibleItem(kEditorCard);
	if (Window() != NULL && PaneLayout() != kPreviewOnly)
		fTextView->MakeFocus(true);
}


// BSplitView::IsItemCollapsed() answers from the last layout pass, so right
// after SetItemCollapsed() it still reports the old state; the layout item
// is shown or hidden at once.
bool
DocumentView::_IsSplitItemVisible(int32 index) const
{
	BLayoutItem* item = fPreviewSplit->GetLayout()->ItemAt(index);
	return item != NULL && item->IsVisible();
}


// Rescans the symbols once typing pauses, or parses a JSON document, and
// tells the window when the document first becomes modified so that its tab
// label can follow.
void
DocumentView::TextChanged()
{
	if (fTextView->IsModified() && !fReportedModified && Window() != NULL) {
		fReportedModified = true;
		Window()->PostMessage(kMsgDocumentModified);
	}

	_ScheduleChangesUpdate();

	if (!fReadOnly && Window() != NULL) {
		delete fEditedRunner;
		BMessage edited(kMsgEditedTimer);
		fEditedRunner = new (std::nothrow) BMessageRunner(BMessenger(this),
			&edited, kEditedDelay, 1);
	}

	if (fLanguage == HiLo::SourceLanguage::None || Window() == NULL)
		return;

	// JSON has no symbols to rescan.
	if (fJsonPreview != NULL) {
		_ScheduleJsonUpdate();
		return;
	}

	delete fRescanRunner;
	BMessage message(kMsgRescanSymbols);
	fRescanRunner = new (std::nothrow) BMessageRunner(BMessenger(this),
		&message, kRescanDelay, 1);
	if (fRescanRunner != NULL && fRescanRunner->InitCheck() != B_OK) {
		delete fRescanRunner;
		fRescanRunner = NULL;
		_RescanSymbols();
	}
}


void
DocumentView::CaretMoved()
{
	_MarkSymbol();
	_SchedulePreviewSync();
	// The window's Quick Reference follows the caret.
	if (Window() != NULL)
		Window()->PostMessage(kMsgDocumentCaretMoved);
}


void
DocumentView::EditorScrolled()
{
	_SchedulePreviewSync();
}


// Edits moved or removed breakpoints; the window keeps the store in step,
// conditions included.
void
DocumentView::BreakpointsMoved(int32 firstLine, int32 lineDelta)
{
	if (Window() == NULL || CurrentPath() == NULL)
		return;

	BMessage message(kMsgBreakpointsMoved);
	message.AddString("path", CurrentPath());
	message.AddInt32("first_line", firstLine);
	message.AddInt32("delta", lineDelta);
	for (int32 line : fTextView->BreakpointLines())
		message.AddInt32("line", line);
	Window()->PostMessage(&message);
}


void
DocumentView::_TellWindow(uint32 what)
{
	if (Window() == NULL || CurrentPath() == NULL)
		return;
	BMessage message(what);
	message.AddString("path", CurrentPath());
	Window()->PostMessage(&message);
}


void
DocumentView::_RescanSymbols()
{
	fSymbols.clear();
	if (fLanguage != HiLo::SourceLanguage::None) {
		fSymbols = HiLo::ScanSymbols(
			std::string(fTextView->Text(), fTextView->TextLength()),
			fLanguage);
	}

	for (int32 i = fSymbolMenu->CountItems() - 1; i >= 0; i--)
		delete fSymbolMenu->RemoveItem(i);

	if (fSymbols.empty()) {
		BMenuItem* item = new (std::nothrow) BMenuItem(
			B_TRANSLATE("No Symbols"), NULL);
		if (item != NULL) {
			item->SetEnabled(false);
			item->SetMarked(true);
			fSymbolMenu->AddItem(item);
		}
		_RenderPreview();
		_SchedulePreviewSync();
		return;
	}

	for (const HiLo::Symbol& symbol : fSymbols) {
		BMessage* message = new (std::nothrow) BMessage(kMsgJumpToSymbol);
		if (message != NULL)
			message->AddInt32("line", symbol.line);
		BString label(KindPrefix(symbol.kind));
		if (symbol.kind == HiLo::SymbolKind::Heading
			&& symbol.level > 1)
			label.Append(' ', 2 * (symbol.level - 1));
		label << symbol.name.c_str();
		fSymbolMenu->AddItem(new (std::nothrow) BMenuItem(label.String(),
			message));
	}
	if (Window() != NULL)
		fSymbolMenu->SetTargetForItems(this);
	_MarkSymbol();
	_RenderPreview();
	_SchedulePreviewSync();
}


// Marks the last symbol that starts at or above the caret line. Symbol
// lines count newlines, so the caret line does too.
void
DocumentView::_MarkSymbol()
{
	if (fSymbols.empty())
		return;

	int32 selectionStart;
	int32 selectionEnd;
	fTextView->GetSelection(&selectionStart, &selectionEnd);
	const int32 caretLine = fTextView->LogicalLineAt(selectionEnd);
	int32 index = -1;
	for (size_t i = 0; i < fSymbols.size(); i++) {
		if (fSymbols[i].line > caretLine)
			break;
		index = i;
	}

	BMenuItem* item = index >= 0 ? fSymbolMenu->ItemAt(index) : NULL;
	if (item != NULL) {
		item->SetMarked(true);
		return;
	}

	// The field's label only follows newly marked items; unmarking or
	// removing the marked one leaves the old label, so it is set here.
	if ((item = fSymbolMenu->FindMarked()) != NULL)
		item->SetMarked(false);
	fSymbolField->MenuItem()->SetLabel(B_TRANSLATE("No Selection"));
}


// Renders the text into the preview, unless there is none or a Markdown
// preview is hidden; a JSON document is parsed either way, since the parse
// also feeds the parse annotation. Called with the symbol rescan, so when a
// file is loaded and, for Markdown, after typing pauses.
void
DocumentView::_RenderPreview()
{
	if (fJsonPreview != NULL) {
		_UpdateJsonPreview();
		return;
	}
	if (fPreview == NULL || !IsPreviewVisible())
		return;

	fPreview->SetMarkdown(fTextView->Text(), fTextView->TextLength());
}


// One sync per burst of caret moves and scrolling: a pending sync takes
// the later changes along, since it reads the caret when it runs. A tab in
// the back has no window and is synced when it is shown and its caret or
// scroll position changes; without a runner the sync is immediate.
void
DocumentView::_SchedulePreviewSync()
{
	if (fPreview == NULL || PaneLayout() == kEditorOnly
		|| fPreviewSyncRunner != NULL || Window() == NULL) {
		return;
	}

	BMessage message(kMsgSyncPreview);
	fPreviewSyncRunner = new (std::nothrow) BMessageRunner(BMessenger(this),
		&message, kPreviewSyncDelay, 1);
	if (fPreviewSyncRunner != NULL && fPreviewSyncRunner->InitCheck() != B_OK) {
		delete fPreviewSyncRunner;
		fPreviewSyncRunner = NULL;
		_SyncPreview();
	}
}


// Scrolls the preview to the caret's line, by the headings of the last
// symbol scan. Lines end at newlines, so wrapped rows do not count.
void
DocumentView::_SyncPreview()
{
	if (fPreview == NULL || PaneLayout() == kEditorOnly)
		return;

	int32 selectionStart;
	int32 selectionEnd;
	fTextView->GetSelection(&selectionStart, &selectionEnd);
	std::vector<std::string> headingTexts;
	std::vector<int32> headingLines;
	for (const HiLo::Symbol& symbol : fSymbols) {
		if (symbol.kind != HiLo::SymbolKind::Heading)
			continue;
		headingTexts.push_back(symbol.name);
		headingLines.push_back(symbol.line);
	}
	fPreview->SyncToEditorLine(fTextView->LogicalLineAt(selectionStart),
		fTextView->NumberedLineCount(), headingTexts, headingLines);
}


// One parse per burst of edits: a pending update takes the later edits
// along, since it reads the text when it runs. A tab in the back has no
// window and is parsed when its text next changes while it is shown, or when
// it is loaded; without a runner the update is immediate.
void
DocumentView::_ScheduleJsonUpdate()
{
	if (fJsonPreview == NULL || fJsonUpdateRunner != NULL || Window() == NULL)
		return;

	BMessage message(kMsgUpdateJsonPreview);
	fJsonUpdateRunner = new (std::nothrow) BMessageRunner(BMessenger(this),
		&message, kJsonUpdateDelay, 1);
	if (fJsonUpdateRunner == NULL || fJsonUpdateRunner->InitCheck() != B_OK) {
		delete fJsonUpdateRunner;
		fJsonUpdateRunner = NULL;
		_UpdateJsonPreview();
	}
}


// Shows the value tree in the preview, or the parse error there and as an
// annotation on its line. Before a file is loaded there is nothing to parse.
void
DocumentView::_UpdateJsonPreview()
{
	if (fJsonPreview == NULL || CurrentPath() == NULL)
		return;

	HiLo::JsonValue value;
	HiLo::JsonError error;
	if (HiLo::ParseJson(
			std::string(fTextView->Text(), fTextView->TextLength()), value,
			error)) {
		fJsonPreview->SetRows(HiLo::JsonOutlineRows(value));
		fHasParseError = false;
	} else {
		fJsonPreview->SetError(error.message.c_str());
		fHasParseError = true;
		const int32 lastLine
			= std::max(fTextView->NumberedLineCount() - 1, (int32)0);
		fParseAnnotation.line
			= std::min(std::max((int32)error.line - 1, (int32)0), lastLine);
		fParseAnnotation.severity = HiLo::Severity::Error;
		fParseAnnotation.message = error.message.c_str();
	}
	_ShowParseAnnotation();
}


// The parse error as the only annotation, or none.
void
DocumentView::_ShowParseAnnotation()
{
	if (fHasParseError) {
		fTextView->SetAnnotations(
			std::vector<SourceTextView::Annotation>(1, fParseAnnotation));
	} else
		fTextView->ClearAnnotations();
}


// Places the caret at the selected row's value. The focus stays in the
// preview, so that the keyboard keeps moving through the rows; the
// current-line tint shows the caret's line.
void
DocumentView::_JumpToSelectedRow()
{
	if (fJsonPreview == NULL)
		return;

	int32 offset = fJsonPreview->SelectedOffset();
	if (offset < 0 || !_IsSplitItemVisible(kTextItem))
		return;

	offset = std::min(offset, fTextView->TextLength());
	fTextView->Select(offset, offset);
	_ScrollToLine(fTextView->LogicalLineAt(offset) + 1);
}


void
DocumentView::_StartChangesRefresh()
{
	fChangesRefreshPending = false;
	fChangesRunGeneration = fChangesGeneration;
	_StartChangesStep(kChangesStepFileInfo);
}


// File info runs in the file's directory, which need not be inside the
// project; show runs at the root, where the path is relative to.
void
DocumentView::_StartChangesStep(ChangesStep step)
{
	HiLo::Command command;
	if (step == kChangesStepFileInfo) {
		BPath directory;
		if (fPath.GetParent(&directory) != B_OK) {
			_ChangesFailed(NULL);
			return;
		}
		command = HiLo::GitFileInfoCommand(directory.Path());
	} else
		command = HiLo::GitShowHeadCommand(fGitRoot, fGitPath);

	fGitOutput.clear();
	std::string error;
	if (fGitRunner->Start(command, kMsgChangesFinished, error, false,
			kMsgChangesOutput) != B_OK) {
		_ChangesFailed(error.c_str());
		return;
	}
	fChangesStep = step;
}


void
DocumentView::_ChangesStepFinished(int32 exitCode)
{
	const ChangesStep step = fChangesStep;
	fChangesStep = kChangesStepNone;
	if (fChangesRunGeneration != fChangesGeneration) {
		// Another file was opened, or this one reloaded, while git ran.
		fGitOutput.clear();
		_ChangesSequenceEnded();
		return;
	}

	switch (step) {
		case kChangesStepFileInfo:
			_FileInfoFinished(exitCode);
			break;
		case kChangesStepShow:
			_ShowFinished(exitCode);
			break;
		case kChangesStepNone:
			break;
	}
}


// Outside a repository, or without git, there is nothing to compare with
// and nothing to report; that is known until the file is opened again.
void
DocumentView::_FileInfoFinished(int32 exitCode)
{
	if (exitCode == 0) {
		std::string output;
		for (const std::string& line : fGitOutput)
			output += line + "\n";
		std::string root;
		std::string prefix;
		if (HiLo::ParseGitFileInfo(output, root, prefix)) {
			fInRepository = true;
			fGitRoot = root;
			fGitPath = prefix + fPath.Leaf();
			_StartChangesStep(kChangesStepShow);
			return;
		}
	} else if (exitCode == 128 || exitCode == 127) {
		fInRepository = false;
		fGitRoot.clear();
		fGitPath.clear();
		fCommittedLines.clear();
		fCommittedKnown = true;
		fGitOutput.clear();
		_RecomputeChanges();
		_ChangesSequenceEnded();
		return;
	}
	_ChangesFailed(NULL);
}


// The output lines are the file's lines in HEAD. Exit code 128: the file
// is not in HEAD (untracked, newly added, or no commit yet), so all of it
// counts as added.
void
DocumentView::_ShowFinished(int32 exitCode)
{
	if (exitCode == 0)
		fCommittedLines.swap(fGitOutput);
	else if (exitCode == 128)
		fCommittedLines.clear();
	else {
		_ChangesFailed(NULL);
		return;
	}

	fGitOutput.clear();
	fCommittedKnown = true;
	_RecomputeChanges();
	_ChangesSequenceEnded();
}


// The committed lines stay unknown, so the next refresh tries again, and
// nothing counts as changed. git's messages reach the console once per
// file, not with every refresh.
void
DocumentView::_ChangesFailed(const char* error)
{
	fCommittedLines.clear();
	fCommittedKnown = false;

	std::vector<std::string> lines;
	lines.swap(fGitOutput);
	if (error != NULL && error[0] != '\0')
		lines.push_back(error);
	if (!fChangesErrorLogged && !lines.empty() && Window() != NULL) {
		fChangesErrorLogged = true;
		for (const std::string& line : lines) {
			BMessage message(kMsgLogLine);
			message.AddString("line", line.c_str());
			Window()->PostMessage(&message);
		}
	}

	_RecomputeChanges();
	_ChangesSequenceEnded();
}


// Runs the refresh that was asked for while git ran.
void
DocumentView::_ChangesSequenceEnded()
{
	if (fChangesRefreshPending && fChangesStep == kChangesStepNone
		&& fGitRunner != NULL && Window() != NULL && CurrentPath() != NULL) {
		_StartChangesRefresh();
	}
}


// One recomputation per burst of typing, as for the symbol rescan; outside
// a repository there is nothing to recompute.
void
DocumentView::_ScheduleChangesUpdate()
{
	if (Window() == NULL || CurrentPath() == NULL
		|| (fCommittedKnown && !fInRepository)) {
		return;
	}

	delete fChangesRunner;
	BMessage message(kMsgUpdateChanges);
	fChangesRunner = new (std::nothrow) BMessageRunner(BMessenger(this),
		&message, kChangesDelay, 1);
	if (fChangesRunner != NULL && fChangesRunner->InitCheck() != B_OK) {
		delete fChangesRunner;
		fChangesRunner = NULL;
		_UpdateChanges();
	}
}


// Typing diffs the cached lines of HEAD again and does not run git. Only
// when a failure left them unknown is HEAD read again; a run in flight
// diffs the text as it is when it ends.
void
DocumentView::_UpdateChanges()
{
	if (fCommittedKnown)
		_RecomputeChanges();
	else if (fChangesStep == kChangesStepNone)
		RefreshChanges();
}


// Diffs the editor's text, unsaved edits included, against the committed
// lines; the gutter and a shown Changes view follow.
void
DocumentView::_RecomputeChanges()
{
	fChanges = HiLo::LineDiff();
	if (fInRepository && fCommittedKnown) {
		fChanges = HiLo::DiffLines(fCommittedLines,
			HiLo::SplitLines(
				std::string(fTextView->Text(), fTextView->TextLength())));
	}
	fTextView->SetLineChanges(HiLo::ChangedLines(fChanges));
	if (IsShowingChanges())
		fDiffView->SetDiff(fChanges);
}
