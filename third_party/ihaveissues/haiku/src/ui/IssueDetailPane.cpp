/*
 * IssueDetailPane.cpp
 */
#include "IssueDetailPane.h"

#include <Button.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>

#include "AppMessages.h"
#include "IssueDetailView.h"

using namespace issueskit;

namespace ihaveissues {

namespace {

//! The macOS editors' minimum height (IssueDetailView.swift, minHeight: 72).
const float kEditorMinHeight = 72.0f;

} // unnamed namespace


// #pragma mark - EditorView

/*!	One of the two editable text areas: a BTextView that tells the pane about
	every change the user makes to its text, and none of the ones the pane makes.

	BTextView sends no notification of its own when its text changes, so the
	two protected hooks every change passes through are overridden instead.
*/
class IssueDetailPane::EditorView : public BTextView {
public:
								EditorView(const char* name,
									IssueDetailPane* pane, uint32 what);

			uint32				What() const { return fWhat; }

	//! Shows \a text without reporting it as an edit, and starts a fresh undo
	//! history. Unless \a force is set, an editor already showing exactly
	//! \a text is left alone, caret and undo history included.
			void				Populate(const std::string& text, bool force);

protected:
	// VERIFY: Haiku's BTextView funnels every change to its text through these
	// two protected virtuals -- typing, Backspace and Delete, Cut, Paste,
	// drag and drop, input-method text, Undo and Redo (UndoBuffer replays
	// through Insert() and Delete(), which call them), and SetText() as well.
	// If some path turns out to bypass them, that change reaches the model at
	// the next keystroke instead, because every notification carries the whole
	// text.
	virtual	void				InsertText(const char* text, int32 length,
									int32 offset, const text_run_array* runs);
	virtual	void				DeleteText(int32 fromOffset, int32 toOffset);

private:
			IssueDetailPane*	fPane;
			uint32				fWhat;
			//! Set while Populate() runs: SetText() goes through the two
			//! hooks above, and what it writes is the model's own text.
			bool				fPopulating;
};


IssueDetailPane::EditorView::EditorView(const char* name,
	IssueDetailPane* pane, uint32 what)
	:
	BTextView(name),
	fPane(pane),
	fWhat(what),
	fPopulating(false)
{
	// Styled like IssueEditWindow::_MakeTextArea.
	SetWordWrap(true);
	SetStylable(false);
	SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
	SetLowUIColor(B_DOCUMENT_BACKGROUND_COLOR);
	SetHighUIColor(B_DOCUMENT_TEXT_COLOR);
	SetInsets(4.0f, 4.0f, 4.0f, 4.0f);

	// Edit > Undo reaches this view as B_UNDO (MainWindow targets the Edit menu
	// at the focused view), and BTextView answers it only with an undo buffer.
	//
	// Undo replays through InsertText and DeleteText below, so the model
	// follows it like any other edit. There is no Redo item in the Edit menu:
	// a second Undo redoes.
	//
	// VERIFY: a new BTextView does not keep undo history until
	// SetDoesUndo(true); StyledEdit turns it on explicitly the same way. And
	// BTextView's undo buffer alternates, so B_UNDO twice undoes, then redoes.
	SetDoesUndo(true);
}


void
IssueDetailPane::EditorView::Populate(const std::string& text, bool force)
{
	if (!force) {
		const char* current = Text();
		if (current != NULL && text == current)
			return;
	}

	fPopulating = true;
	// Undo history recorded against other text must not be replayed onto this
	// text: its offsets would land in the wrong place, and an undo of another
	// issue's typing would be sent to the model as an edit of this one.
	//
	// VERIFY: SetDoesUndo(false) deletes the undo buffer and SetDoesUndo(true)
	// starts an empty one, so the pair discards the history.
	SetDoesUndo(false);
	SetText(text.c_str());
	SetDoesUndo(true);
	fPopulating = false;
}


void
IssueDetailPane::EditorView::InsertText(const char* text, int32 length,
	int32 offset, const text_run_array* runs)
{
	BTextView::InsertText(text, length, offset, runs);
	if (!fPopulating)
		fPane->_EditorChanged(this);
}


void
IssueDetailPane::EditorView::DeleteText(int32 fromOffset, int32 toOffset)
{
	BTextView::DeleteText(fromOffset, toOffset);
	if (!fPopulating)
		fPane->_EditorChanged(this);
}


// #pragma mark - IssueDetailPane

IssueDetailPane::IssueDetailPane(const char* name, BHandler* target)
	:
	BView(name, 0),
	fTarget(target),
	// Every view starts out shown; Clear() below hides what an empty selection
	// does not show.
	fEditGroupShown(true),
	fResolveShown(true),
	fReopenShown(true)
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);

	fDetailView = new IssueDetailView("issueDetail");
	BScrollView* detailScroll = new BScrollView("detailScroll", fDetailView, 0,
		false, true, B_FANCY_BORDER);

	// One entry per ResolutionKind in declaration order, as macOS
	// (ResolutionKind.allCases) and WPF list them. Not a radio menu and not
	// labelled from a marked item, so the field always reads "Resolve As...".
	//
	// VERIFY: BPopUpMenu(name, radioMode, labelFromMarked); a BMenuField built
	// with a NULL label shows only its pop-up, titled with the menu's name.
	fResolveMenu = new BPopUpMenu("Resolve As" B_UTF8_ELLIPSIS, false, false);
	for (int i = 0; i < kResolutionKindCount; i++) {
		BMessage* message = new BMessage(kMsgResolveAs);
		message->AddInt32("kind", (int32)i);
		fResolveMenu->AddItem(new BMenuItem(
			ResolutionKindDisplayName(ResolutionKindAt(i)), message));
	}
	fResolveField = new BMenuField("resolveAs", NULL, fResolveMenu);

	fReopenButton = new BButton("reopen", "Reopen", new BMessage(kMsgReopen));

	fNotesView = new EditorView("notes", this, kMsgNotesEdited);
	fResolutionView = new EditorView("resolutionNotes", this,
		kMsgResolutionEdited);

	BScrollView* notesScroll = new BScrollView("notesScroll", fNotesView, 0,
		false, true, B_FANCY_BORDER);
	BScrollView* resolutionScroll = new BScrollView("resolutionScroll",
		fResolutionView, 0, false, true, B_FANCY_BORDER);
	notesScroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, kEditorMinHeight));
	resolutionScroll->SetExplicitMinSize(BSize(B_SIZE_UNSET, kEditorMinHeight));

	// Headings in bold, as the read-only text above draws its own.
	BStringView* notesLabel = new BStringView("notesLabel",
		"Notes / Investigation");
	notesLabel->SetFont(be_bold_font);
	BStringView* resolutionLabel = new BStringView("resolutionLabel",
		"Resolution Notes");
	resolutionLabel->SetFont(be_bold_font);
	// A BStringView's maximum width is its text's width, and a vertical group
	// is no wider than its narrowest child allows. Unstretched, these would
	// cap the pane's width the moment the edit group is shown, and the split
	// view would hand the rest of the window to the issue list.
	notesLabel->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	resolutionLabel->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fEditGroup = new BView("editGroup", 0);
	fEditGroup->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);

	// VERIFY: a hidden view's layout item reports itself invisible and the
	// group layouts leave it out, so hiding the Resolve As field, the Reopen
	// button or this whole group closes the gap instead of leaving a hole.
	// Weight 0 keeps the pop-up at its preferred width, the glue taking the
	// rest of the row. BLayoutBuilder::Group<>(BView*, ...) gives the plain
	// child view a layout of its own, as IssueEditWindow's steps pane relies on.
	BLayoutBuilder::Group<>(fEditGroup, B_VERTICAL, B_USE_SMALL_SPACING)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fResolveField, 0.0f)
			.Add(fReopenButton)
			.AddGlue()
			.End()
		.Add(notesLabel)
		.Add(notesScroll, 1.0f)
		.Add(resolutionLabel)
		.Add(resolutionScroll, 1.0f)
		.End();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(detailScroll, 2.0f)
		.Add(fEditGroup, 1.0f)
		.End();

	// Every widget exists by now, so this is the first point at which any of
	// them is shown, hidden or written to.
	Clear();
}


IssueDetailPane::~IssueDetailPane()
{
}


void
IssueDetailPane::AttachedToWindow()
{
	BView::AttachedToWindow();

	// The pop-up's items and the button report to this pane, which adds the
	// uuid of the issue shown before passing them on.
	//
	// VERIFY: a BMenuItem or BControl retargets itself at the window when it
	// is attached only if it has no valid target yet. This view is attached
	// before its children, so these targets are already set by then.
	fResolveMenu->SetTargetForItems(this);
	fReopenButton->SetTarget(this);
}


void
IssueDetailPane::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgResolveAs:
		{
			int32 kind = 0;
			if (fIssueID.empty() || message->FindInt32("kind", &kind) != B_OK)
				break;
			BMessage resolve(kMsgResolveAs);
			resolve.AddString("uuid", fIssueID.c_str());
			resolve.AddInt32("kind", kind);
			_Deliver(resolve);
			break;
		}

		case kMsgReopen:
		{
			if (fIssueID.empty())
				break;
			BMessage reopen(kMsgReopen);
			reopen.AddString("uuid", fIssueID.c_str());
			_Deliver(reopen);
			break;
		}

		default:
			BView::MessageReceived(message);
			break;
	}
}


void
IssueDetailPane::SetIssue(const Issue& issue, const IssuesDocumentModel& model)
{
	// Another issue always gets freshly populated editors, even where its text
	// happens to match, so the previous issue's undo history goes with it. The
	// same issue shown again -- a list rebuild, a status change -- leaves an
	// editor alone unless the model's text for it is different, which happens
	// only when something other than this editor changed it: a reload, or the
	// issue editor's Save. Typing never brings us here at all.
	bool sameIssue = issue.uuid == fIssueID;
	fIssueID = issue.uuid;

	// The read-only text is rebuilt every time. It has no Notes, Resolution or
	// Updated rows (neither has the macOS or WPF detail view an Updated row),
	// so nothing in it goes stale while the editors are typed into.
	fDetailView->SetIssue(issue, model);

	fNotesView->Populate(issue.notes, !sameIssue);
	fResolutionView->Populate(issue.resolution, !sameIssue);

	bool resolved = issue.IsResolved();
	_SetShown(fResolveField, fResolveShown, !resolved);
	_SetShown(fReopenButton, fReopenShown, resolved);
	_SetShown(fEditGroup, fEditGroupShown, true);
}


void
IssueDetailPane::Clear()
{
	fIssueID.clear();
	fDetailView->Clear();

	// Out of the editors before they are hidden, so nothing can be typed into
	// a view no one can see. With no issue shown it would go nowhere anyway:
	// _EditorChanged sends nothing without a uuid.
	if (fNotesView->IsFocus())
		fNotesView->MakeFocus(false);
	if (fResolutionView->IsFocus())
		fResolutionView->MakeFocus(false);

	fNotesView->Populate(std::string(), true);
	fResolutionView->Populate(std::string(), true);

	_SetShown(fEditGroup, fEditGroupShown, false);
}


void
IssueDetailPane::_EditorChanged(EditorView* editor)
{
	if (fIssueID.empty())
		return;

	// The whole text, not the change: the window replaces the field, so a
	// notification it compares against the model can never be applied twice
	// or out of step.
	const char* text = editor->Text();
	BMessage edited(editor->What());
	edited.AddString("uuid", fIssueID.c_str());
	edited.AddString("text", text != NULL ? text : "");
	_Deliver(edited);
}


void
IssueDetailPane::_Deliver(BMessage& message)
{
	// Handed straight to the target rather than posted. The target is the
	// window this pane lives in, so this runs on the window's own thread with
	// the window locked, exactly as a posted message would be handled.
	//
	// Posting would leave a gap between a keystroke reaching the editor and
	// reaching the model, and anything handled in that gap would see the two
	// disagree: an automatic reload would find the document clean (fDirty is
	// set only when the edit arrives) and replace it, and repopulating the
	// editor from the model would erase the keystroke. Delivered at once, the
	// model never lags behind what is on screen.
	fTarget->MessageReceived(&message);
}


void
IssueDetailPane::_SetShown(BView* view, bool& shown, bool wanted)
{
	if (shown == wanted)
		return;

	if (wanted)
		view->Show();
	else
		view->Hide();
	shown = wanted;
}

} // namespace ihaveissues
