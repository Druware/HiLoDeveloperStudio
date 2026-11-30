// Derived from I Have Issues (Druware Software Designs),
// apps/Haiku/src/ui/MainWindow.cpp at commit fe3d470, whose source is MIT;
// see third_party/ihaveissues/PROVENANCE.md.


// The list and detail wiring and the file reading and writing of I Have
// Issues' MainWindow (third_party/ihaveissues/PROVENANCE.md), moved from a
// window into an editor plugin view. Its menus, Save As, Markdown export
// and import, file watching, project settings and feedback are not ported:
// HiLo's window has the menus and the save path.


#include "IssuesEditorView.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <File.h>
#include <LayoutBuilder.h>
#include <OutlineListView.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <Window.h>
#include <new>
#include <stdint.h>
#include <vector>

#include <issueskit/IssueDate.h>
#include <issueskit/IssuesJsonCoder.h>
#include <issueskit/JsonParser.h>

// Not Messages.h: the vendored AppMessages.h declares kMsgSave and
// kMsgCancel as well.
#include "AppMessages.h"
#include "AtomicFile.h"
#include "IssueDetailPane.h"
#include "IssueEditWindow.h"
#include "IssueListItem.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "IssuesEditorView"


using namespace issueskit;
using ihaveissues::IssueDetailPane;
using ihaveissues::IssueEditWindow;
using ihaveissues::IssueListItem;


static EditorPluginView*
CreateIssuesEditor()
{
	return new (std::nothrow) IssuesEditorView();
}


static const char* const kIssuesExtensions[] = { ".issues", NULL };
static const char* const kIssuesMimeTypes[] = { kIssuesMimeType, NULL };

const EditorPlugin kIssuesEditorPlugin = {
	"I Have Issues",
	kIssuesExtensions,
	kIssuesMimeTypes,
	CreateIssuesEditor
};


IssuesEditorView::IssuesEditorView()
	:
	EditorPluginView("issuesEditor"),
	fDirty(false),
	fOpenGroup(NULL),
	fResolvedGroup(NULL)
{
	fListView = new (std::nothrow) BOutlineListView("issueList",
		B_SINGLE_SELECTION_LIST);
	fListView->SetSelectionMessage(new (std::nothrow)
		BMessage(kMsgIssueSelected));
	fListView->SetInvocationMessage(new (std::nothrow)
		BMessage(kMsgIssueInvoked));
	BScrollView* listScroll = new (std::nothrow) BScrollView("listScroll",
		fListView, 0, false, true, B_FANCY_BORDER);

	// The pane reports edits to this view; it never touches the model.
	fDetailPane = new (std::nothrow) IssueDetailPane("issueDetailPane", this);

	fAddButton = new (std::nothrow) BButton("add", B_TRANSLATE("Add"),
		new (std::nothrow) BMessage(kMsgAddIssue));
	fEditButton = new (std::nothrow) BButton("edit", B_TRANSLATE("Edit"),
		new (std::nothrow) BMessage(kMsgEditIssue));
	fDeleteButton = new (std::nothrow) BButton("delete",
		B_TRANSLATE("Delete"), new (std::nothrow) BMessage(kMsgDeleteIssue));

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_SMALL_INSETS)
		.AddSplit(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1.0f)
				.Add(listScroll, 1.0f)
				.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
					.Add(fAddButton)
					.Add(fEditButton)
					.Add(fDeleteButton)
					.AddGlue()
				.End()
			.End()
			.Add(fDetailPane, 2.0f)
		.End();

	_RebuildList();
}


IssuesEditorView::~IssuesEditorView()
{
	// The list view does not free its items when it is destroyed.
	_EmptyList();
}


// The controls would otherwise target the window.
void
IssuesEditorView::AllAttached()
{
	BGroupView::AllAttached();
	fListView->SetTarget(this);
	fAddButton->SetTarget(this);
	fEditButton->SetTarget(this);
	fDeleteButton->SetTarget(this);
}


void
IssuesEditorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAddIssue:
			_AddIssue();
			break;

		case kMsgEditIssue:
		case kMsgIssueInvoked:
			_EditIssue();
			break;

		case kMsgDeleteIssue:
			_DeleteIssue();
			break;

		case kMsgIssueSelected:
			_SelectionChanged();
			break;

		case kMsgIssueEdited:
			_HandleIssueEdited(message);
			break;

		// From the detail pane, which hands them over synchronously with
		// the issue's uuid added.
		case kMsgNotesEdited:
		case kMsgResolutionEdited:
			_HandleTextEdited(message);
			break;

		case kMsgResolveAs:
		case kMsgReopen:
			_HandleStatusChange(message);
			break;

		// From the issue editor as it closes; the window that counted
		// these is not ported, see the top of this file.
		case kMsgDialogClosed:
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


// Read whole, as I Have Issues does; the model is the document from then
// on, and the file is only written again by Save().
status_t
IssuesEditorView::OpenFile(const entry_ref& ref)
{
	BFile file(&ref, B_READ_ONLY);
	status_t status = file.InitCheck();
	if (status != B_OK)
		return status;
	off_t size;
	status = file.GetSize(&size);
	if (status != B_OK)
		return status;
	if (size >= INT32_MAX)
		return B_FILE_TOO_LARGE;

	std::string text((size_t)size, '\0');
	if (size > 0) {
		const ssize_t bytesRead = file.Read(&text[0], (size_t)size);
		if (bytesRead < 0)
			return bytesRead;
		if (bytesRead != size)
			return B_IO_ERROR;
	}

	IssuesDocumentModel model;
	IssuesError error;
	if (!IssuesJsonCoder::Decode(text, model, error))
		return B_BAD_DATA;

	status = fPath.SetTo(&ref);
	if (status != B_OK)
		return status;
	fRef = ref;
	fModel = model;
	fDirty = false;
	fSelectedIssueID.clear();
	_RebuildList();
	return B_OK;
}


const char*
IssuesEditorView::Path() const
{
	return fPath.InitCheck() == B_OK ? fPath.Path() : NULL;
}


BString
IssuesEditorView::Label() const
{
	return BString(fRef.name);
}


bool
IssuesEditorView::IsDirty() const
{
	return fDirty;
}


status_t
IssuesEditorView::Save()
{
	if (Path() == NULL)
		return B_NO_INIT;

	std::string json;
	IssuesError error;
	if (!IssuesJsonCoder::Encode(fModel, json, error))
		return B_BAD_DATA;

	const status_t status = WriteFileAtomically(fRef, json.c_str(),
		json.size());
	if (status != B_OK)
		return status;

	fDirty = false;
	DirtyChanged();
	return B_OK;
}


// #pragma mark - List


void
IssuesEditorView::_EmptyList()
{
	// Neither MakeEmpty() nor the list's destructor deletes the items. They
	// are collected from the full list, which also holds the children of a
	// collapsed group, and deleted after MakeEmpty(), which still touches
	// the selected one.
	std::vector<BListItem*> items;
	const int32 count = fListView->FullListCountItems();
	items.reserve(count);
	for (int32 i = 0; i < count; i++)
		items.push_back(fListView->FullListItemAt(i));

	fListView->MakeEmpty();
	fOpenGroup = NULL;
	fResolvedGroup = NULL;

	for (BListItem* item : items)
		delete item;
}


// Before a document is open the list stays empty.
void
IssuesEditorView::_RebuildList()
{
	_EmptyList();
	const bool open = Path() != NULL;
	fAddButton->SetEnabled(open);
	if (!open) {
		_SelectionChanged();
		return;
	}

	fOpenGroup = new (std::nothrow) BStringItem(B_TRANSLATE("Open"), 0,
		true);
	fListView->AddItem(fOpenGroup);
	std::vector<Issue> openIssues = fModel.OpenIssues();
	if (openIssues.empty()) {
		BStringItem* empty = new (std::nothrow) BStringItem(
			B_TRANSLATE("No open issues"), 1, true);
		empty->SetEnabled(false);
		fListView->AddUnder(empty, fOpenGroup);
	} else {
		for (const Issue& issue : openIssues) {
			fListView->AddUnder(new (std::nothrow) IssueListItem(issue, 1),
				fOpenGroup);
		}
	}

	fResolvedGroup = new (std::nothrow) BStringItem(B_TRANSLATE("Resolved"),
		0, true);
	fListView->AddItem(fResolvedGroup);
	std::vector<Issue> resolved = fModel.ResolvedIssues();
	if (resolved.empty()) {
		BStringItem* empty = new (std::nothrow) BStringItem(
			B_TRANSLATE("No resolved issues"), 1, true);
		empty->SetEnabled(false);
		fListView->AddUnder(empty, fResolvedGroup);
	} else {
		for (const Issue& issue : resolved) {
			fListView->AddUnder(new (std::nothrow) IssueListItem(issue, 1),
				fResolvedGroup);
		}
	}

	// The previous selection, if that issue still exists.
	if (!fSelectedIssueID.empty()) {
		for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
			IssueListItem* item = dynamic_cast<IssueListItem*>(
				fListView->FullListItemAt(i));
			if (item != NULL
				&& fSelectedIssueID == item->IssueID().String()) {
				fListView->Select(fListView->IndexOf(item));
				break;
			}
		}
	}
	_SelectionChanged();
}


void
IssuesEditorView::_SelectionChanged()
{
	const Issue* issue = _SelectedIssue();
	if (issue != NULL) {
		fSelectedIssueID = issue->uuid;
		fDetailPane->SetIssue(*issue, fModel);
	} else {
		fSelectedIssueID.clear();
		fDetailPane->Clear();
	}

	fEditButton->SetEnabled(issue != NULL);
	fDeleteButton->SetEnabled(issue != NULL);
}


const Issue*
IssuesEditorView::_SelectedIssue() const
{
	const int32 index = fListView->CurrentSelection();
	if (index < 0)
		return NULL;
	IssueListItem* item
		= dynamic_cast<IssueListItem*>(fListView->ItemAt(index));
	if (item == NULL)
		return NULL;
	return fModel.IssueWithID(item->IssueID().String());
}


// #pragma mark - Issue actions


void
IssuesEditorView::_AddIssue()
{
	if (Path() == NULL)
		return;

	Issue issue;
	issue.number = fModel.NextNumber();
	issue.reported = IssueDate::Today();
	IssueEditWindow* editor = new (std::nothrow) IssueEditWindow(Window(),
		issue, BMessenger(this));
	if (editor != NULL)
		editor->Show();
}


void
IssuesEditorView::_EditIssue()
{
	const Issue* issue = _SelectedIssue();
	if (issue == NULL)
		return;

	IssueEditWindow* editor = new (std::nothrow) IssueEditWindow(Window(),
		*issue, BMessenger(this));
	if (editor != NULL)
		editor->Show();
}


// Relations that pointed at the issue are left dangling on purpose, as in
// I Have Issues: the detail pane shows them as a missing issue.
void
IssuesEditorView::_DeleteIssue()
{
	const Issue* issue = _SelectedIssue();
	if (issue == NULL)
		return;

	// Copied before the alert runs: the issue lives in fModel.
	const std::string uuid = issue->uuid;
	BString title(B_TRANSLATE("Delete %issue%?"));
	title.ReplaceFirst("%issue%", issue->DisplayNumber().c_str());

	BAlert* alert = new (std::nothrow) BAlert(title.String(),
		B_TRANSLATE("This removes the issue from the document."),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Delete Issue"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	if (alert == NULL)
		return;
	alert->SetShortcut(0, B_ESCAPE);
	if (alert->Go() != 1)
		return;

	for (size_t i = 0; i < fModel.issues.size(); i++) {
		if (fModel.issues[i].uuid == uuid) {
			fModel.issues.erase(fModel.issues.begin() + (long)i);
			break;
		}
	}
	fSelectedIssueID.clear();
	_RebuildList();
	_Edited();
}


void
IssuesEditorView::_ApplyIssue(const Issue& issue)
{
	bool replaced = false;
	for (Issue& existing : fModel.issues) {
		if (existing.uuid == issue.uuid) {
			existing = issue;
			replaced = true;
			break;
		}
	}
	if (!replaced)
		fModel.issues.push_back(issue);

	fSelectedIssueID = issue.uuid;
	_RebuildList();
	_Edited();
}


// The issue editor's Save.
void
IssuesEditorView::_HandleIssueEdited(BMessage* message)
{
	const char* json = NULL;
	if (message->FindString("issue", &json) != B_OK
		|| json == NULL) {
		return;
	}

	JsonValue value;
	std::string parseError;
	if (!JsonParser::Parse(json, value, parseError)) {
		_ShowError(B_TRANSLATE("Edit failed"), parseError);
		return;
	}

	Issue issue;
	IssuesError error;
	if (!IssuesJsonCoder::DecodeIssue(value, issue, error)) {
		_ShowError(B_TRANSLATE("Edit failed"), error.Message());
		return;
	}
	_ApplyIssue(issue);
}


// #pragma mark - Detail pane edits


Issue*
IssuesEditorView::_IssueFromMessage(BMessage* message)
{
	const char* uuid = NULL;
	if (message->FindString("uuid", &uuid) != B_OK
		|| uuid == NULL) {
		return NULL;
	}
	return fModel.IssueWithID(uuid);
}


// Per keystroke. The list shows neither field and the pane already shows
// the text, so nothing is rebuilt and the editor keeps its caret.
void
IssuesEditorView::_HandleTextEdited(BMessage* message)
{
	Issue* issue = _IssueFromMessage(message);
	const char* text = NULL;
	if (issue == NULL || message->FindString("text", &text) != B_OK
		|| text == NULL) {
		return;
	}

	std::string& field = message->what == kMsgNotesEdited ? issue->notes
		: issue->resolution;
	if (field == text)
		return;

	field = text;
	issue->updatedAt = IssueDate::Now();
	_Edited();
}


void
IssuesEditorView::_HandleStatusChange(BMessage* message)
{
	Issue* issue = _IssueFromMessage(message);
	if (issue == NULL)
		return;

	// The same instant for both stamps, as IssueEditWindow::_Save does.
	Timestamp now = IssueDate::Now();
	if (message->what == kMsgResolveAs) {
		int32 kind = 0;
		if (issue->IsResolved() || message->FindInt32("kind", &kind) != B_OK
			|| kind < 0 || kind >= kResolutionKindCount) {
			return;
		}
		issue->status = kIssueStatusResolved;
		issue->resolutionKind = ResolutionKindAt((int)kind);
		issue->closedAt = now;
	} else {
		if (!issue->IsResolved())
			return;
		issue->status = kIssueStatusOpen;
		issue->resolutionKind.reset();
		issue->closedAt.reset();
	}
	issue->updatedAt = now;

	// The row moves to the other group; the rebuild selects it again.
	fSelectedIssueID = issue->uuid;
	_RebuildList();
	_Edited();
}


// The tab label follows the first edit after an open or a save.
void
IssuesEditorView::_Edited()
{
	if (fDirty)
		return;
	fDirty = true;
	DirtyChanged();
}


void
IssuesEditorView::_ShowError(const char* title, const std::string& message)
{
	BAlert* alert = new (std::nothrow) BAlert(title, message.c_str(),
		B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_STOP_ALERT);
	if (alert == NULL)
		return;
	alert->SetShortcut(0, B_ESCAPE);
	alert->Go();
}
