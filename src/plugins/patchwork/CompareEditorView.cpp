// Derived from PatchWork (Druware), src/MergeWindow.cpp at commit 841cef5,
// which is MIT; see third_party/patchwork/PROVENANCE.md.


// The panes, gutter, merge pane and choices of PatchWork's MergeWindow
// (third_party/patchwork/PROVENANCE.md), moved from a window into an editor
// plugin view. Its menus, Save Merge's panel (Save writes the right file)
// and the close prompt are not ported: HiLo's window has the menus and
// asks before closing a dirty tab. Save Patch is a button; Apply Patch is
// in HiLo's File menu (MainWindow).


#include "CompareEditorView.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <Entry.h>
#include <FilePanel.h>
#include <NodeInfo.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <Shape.h>
#include <SplitView.h>
#include <StringView.h>
#include <TextView.h>
#include <Window.h>

#include <algorithm>
#include <math.h>
#include <string.h>

#include "AtomicFile.h"
#include "CompareCommands.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CompareEditorView"


// PatchWork's values; none equals a code of src/app/Messages.h, and each
// goes to this view.
enum {
	kMsgSelect			= 'slct',	// "index"
	kMsgNext			= 'nxdf',
	kMsgPrevious		= 'pvdf',
	kMsgChoose			= 'chos',	// "choice"
	kMsgDiscardReply	= 'dscr',	// "index", "choice", "which"
	kMsgSavePatch		= 'svpt',
	kMsgPatchTarget		= 'pttg'
};

static const char* kChoiceLabels[] = { B_TRANSLATE_MARK("Left"),
	B_TRANSLATE_MARK("Right"), B_TRANSLATE_MARK("Both (Left First)"),
	B_TRANSLATE_MARK("Both (Right First)"), B_TRANSLATE_MARK("Neither") };
static const char* kChoiceArrows[] = { "←", "→", "↔", "↔", "✕" };


/** Shade for differences, picked against the document background so dark
	themes stay readable; drawn with B_OP_ALPHA over the text. */
static rgb_color
Tint(bool selected)
{
	rgb_color tint = ui_color(B_DOCUMENT_BACKGROUND_COLOR).IsLight()
		? make_color(40, 100, 220) : make_color(110, 170, 255);
	tint.alpha = selected ? 110 : 45;
	return tint;
}


/** Top of a line in view coordinates. Panes use one fixed font and no word
	wrap, so every line has the same height. */
static float
LineTop(const BTextView* view, int line)
{
	return view->PointAt(0).y + line * view->LineHeight(0);
}


static void
ScrollClamped(BTextView* view, float x, float y)
{
	float min;
	float max;
	if (BScrollBar* bar = view->ScrollBar(B_HORIZONTAL)) {
		bar->GetRange(&min, &max);
		x = std::max(min, std::min(max, x));
	}
	if (BScrollBar* bar = view->ScrollBar(B_VERTICAL)) {
		bar->GetRange(&min, &max);
		y = std::max(min, std::min(max, y));
	}
	view->ScrollTo(BPoint(roundf(x), roundf(y)));
}


/** Scrolls so the line sits a third of the way down. */
static void
ScrollToLine(BTextView* view, int line)
{
	ScrollClamped(view, view->Bounds().left,
		LineTop(view, line) - view->Bounds().Height() / 3);
}


static std::string
Join(const std::vector<std::string>& lines)
{
	std::string text;
	for (const std::string& line : lines)
		text += line;
	return text;
}


namespace patchwork {


// #pragma mark - DiffTextView


/** Read-only pane that shades its side of every difference. */
class DiffTextView : public BTextView {
public:
	DiffTextView(const char* name, CompareEditorView* owner, bool isLeft,
		const std::string& text)
		:
		BTextView(name, be_fixed_font, NULL, B_WILL_DRAW),
		fOwner(owner),
		fIsLeft(isLeft)
	{
		rgb_color color = ui_color(B_DOCUMENT_TEXT_COLOR);
		SetFontAndColor(be_fixed_font, B_FONT_ALL, &color);
		MakeEditable(false);
		SetWordWrap(false);
		// Without this a BTextView's minimum height is its whole text, so a
		// long file would grow the window past the screen.
		SetExplicitMinSize(BSize(100, 60));
		SetText(text.c_str(), text.size());
	}

	using BTextView::ScrollTo;

	virtual void ScrollTo(BPoint where)
	{
		BTextView::ScrollTo(where);
		fOwner->PaneScrolled(this);
	}

	virtual void Draw(BRect update)
	{
		BTextView::Draw(update);
		PushState();
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		for (size_t i = 0; i < fOwner->Hunks().size(); i++) {
			BRect rect = _HunkRect(i);
			if (!rect.Intersects(update))
				continue;
			SetHighColor(Tint((int)i == fOwner->Selected()));
			FillRect(rect);
		}
		PopState();
	}

	virtual void MouseDown(BPoint where)
	{
		for (size_t i = 0; i < fOwner->Hunks().size(); i++) {
			BRect rect = _HunkRect(i).InsetByCopy(0, -2);
			if (where.y >= rect.top && where.y <= rect.bottom) {
				BMessage select(kMsgSelect);
				select.AddInt32("index", i);
				Window()->PostMessage(&select, fOwner);
				return;
			}
		}
		BTextView::MouseDown(where);
	}

private:
	/** This side's lines of a hunk; a thin bar where the other side has
		lines but this one has none. */
	BRect _HunkRect(size_t index) const
	{
		const Hunk& hunk = fOwner->Hunks()[index];
		int start = fIsLeft ? hunk.leftStart : hunk.rightStart;
		int count = fIsLeft ? hunk.leftCount : hunk.rightCount;
		float top = LineTop(this, start);
		float bottom = LineTop(this, start + count) - 1;
		if (count == 0) {
			top -= 1;
			bottom = top + 2;
		}
		return BRect(Bounds().left, top, Bounds().right, bottom);
	}

	CompareEditorView*	fOwner;
	bool				fIsLeft;
};


// #pragma mark - GutterView


/** Center strip: a band from each difference's left lines to its right
	lines, with an arrow showing the choice. */
class GutterView : public BView {
public:
	GutterView(CompareEditorView* owner)
		:
		BView("gutter", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
		fOwner(owner)
	{
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		SetExplicitMinSize(BSize(44, B_SIZE_UNSET));
		SetExplicitMaxSize(BSize(44, B_SIZE_UNLIMITED));
		BFont font(be_bold_font);
		font.SetSize(15);
		SetFont(&font);
	}

	virtual void Draw(BRect update)
	{
		float width = Bounds().Width();
		font_height height;
		GetFontHeight(&height);
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		for (size_t i = 0; i < fOwner->Hunks().size(); i++) {
			float lt, lb, rt, rb;
			_Band(i, lt, lb, rt, rb);
			if (std::max(lb, rb) < update.top
				|| std::min(lt, rt) > update.bottom)
				continue;

			BShape shape;
			shape.MoveTo(BPoint(0, lt));
			shape.BezierTo(BPoint(width / 2, lt), BPoint(width / 2, rt),
				BPoint(width, rt));
			shape.LineTo(BPoint(width, rb));
			shape.BezierTo(BPoint(width / 2, rb), BPoint(width / 2, lb),
				BPoint(0, lb));
			shape.Close();

			rgb_color tint = Tint((int)i == fOwner->Selected());
			MovePenTo(B_ORIGIN);
			SetHighColor(tint);
			FillShape(&shape);
			tint.alpha = 200;
			SetHighColor(tint);
			StrokeShape(&shape);

			const char* arrow = kChoiceArrows[fOwner->Hunks()[i].choice];
			float middle = (lt + lb + rt + rb) / 4;
			SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
			DrawString(arrow, BPoint((width - StringWidth(arrow)) / 2,
				middle + (height.ascent - height.descent) / 2));
		}
	}

	virtual void MouseDown(BPoint where)
	{
		// shortcut: hit-tests the straight line between the band's ends, not
		// the curve; close enough for a 44 pixel wide strip.
		float t = where.x / std::max(1.0f, Bounds().Width());
		for (size_t i = 0; i < fOwner->Hunks().size(); i++) {
			float lt, lb, rt, rb;
			_Band(i, lt, lb, rt, rb);
			if (where.y >= lt + (rt - lt) * t - 3
				&& where.y <= lb + (rb - lb) * t + 3) {
				BMessage select(kMsgSelect);
				select.AddInt32("index", i);
				Window()->PostMessage(&select, fOwner);
				return;
			}
		}
	}

private:
	float _Y(const BView* pane, float y) const
	{
		return ConvertFromScreen(pane->ConvertToScreen(BPoint(0, y))).y;
	}

	/** The band's ends in this view: left top/bottom, right top/bottom. */
	void _Band(size_t index, float& lt, float& lb, float& rt, float& rb) const
	{
		const Hunk& hunk = fOwner->Hunks()[index];
		const BTextView* left = fOwner->LeftView();
		const BTextView* right = fOwner->RightView();
		lt = _Y(left, LineTop(left, hunk.leftStart));
		lb = _Y(left, LineTop(left, hunk.leftStart + hunk.leftCount));
		rt = _Y(right, LineTop(right, hunk.rightStart));
		rb = _Y(right, LineTop(right, hunk.rightStart + hunk.rightCount));
	}

	CompareEditorView*	fOwner;
};


// #pragma mark - MergeTextView


/** The editable merge pane; tells the view of every edit, for IsDirty().
	New here: the window only compared the text when it closed. */
class MergeTextView : public BTextView {
public:
	MergeTextView(CompareEditorView* owner)
		:
		BTextView("merge", be_fixed_font, NULL, B_WILL_DRAW),
		fOwner(owner)
	{
		rgb_color color = ui_color(B_DOCUMENT_TEXT_COLOR);
		SetFontAndColor(be_fixed_font, B_FONT_ALL, &color);
	}

protected:
	virtual void InsertText(const char* text, int32 length, int32 offset,
		const text_run_array* runs)
	{
		BTextView::InsertText(text, length, offset, runs);
		fOwner->MergeEdited();
	}

	virtual void DeleteText(int32 fromOffset, int32 toOffset)
	{
		BTextView::DeleteText(fromOffset, toOffset);
		fOwner->MergeEdited();
	}

private:
	CompareEditorView*	fOwner;
};


} // namespace patchwork


using patchwork::DiffTextView;
using patchwork::GutterView;
using patchwork::MergeTextView;


// #pragma mark - CompareEditorView


CompareEditorView::CompareEditorView(const BPath& left, const BPath& right,
	const Comparison& comparison, const char* headPath)
	:
	EditorPluginView("compareEditor"),
	fLeftPath(left),
	fRightPath(right),
	fHeadPath(headPath),
	fModel(comparison),
	fSelected(0),
	fDirty(false),
	fFirstSelected(false),
	fLeftView(NULL),
	fRightView(NULL),
	fGutter(NULL),
	fMergeView(NULL),
	fSavePanel(NULL),
	fSyncing(false)
{
	fChoiceMenu = new BPopUpMenu("choice");
	for (int32 choice = kChooseLeft; choice <= kChooseNeither; choice++) {
		BMessage* message = new BMessage(kMsgChoose);
		message->AddInt32("choice", choice);
		fChoiceMenu->AddItem(new BMenuItem(B_TRANSLATE(kChoiceLabels[choice]),
			message));
	}

	fLeftView = new DiffTextView("left", this, true, Join(fModel.left));
	fRightView = new DiffTextView("right", this, false, Join(fModel.right));
	fGutter = new GutterView(this);
	fMergeView = new MergeTextView(this);
	fMergeView->SetWordWrap(false);
	fMergeView->SetExplicitMinSize(BSize(100, 60));

	fStatus = new BStringView("status", "");
	fPreviousButton = new BButton("previous",
		B_TRANSLATE("Previous Difference"), new BMessage(kMsgPrevious));
	fNextButton = new BButton("next", B_TRANSLATE("Next Difference"),
		new BMessage(kMsgNext));
	fSavePatchButton = new BButton("savePatch",
		B_TRANSLATE("Save Patch" B_UTF8_ELLIPSIS), new BMessage(kMsgSavePatch));
	BMenuField* choiceField = new BMenuField("choiceField",
		B_TRANSLATE("Actions:"), fChoiceMenu);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.AddSplit(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_SMALL_INSETS, B_USE_SMALL_INSETS,
				B_USE_SMALL_INSETS, 0)
			.AddGroup(B_HORIZONTAL, 0, 3)
				.Add(new BScrollView("leftScroll", fLeftView, 0, true, true))
				.Add(fGutter)
				.Add(new BScrollView("rightScroll", fRightView, 0, true, true))
			.End()
			.Add(new BScrollView("mergeScroll", fMergeView, 0, true, true), 2)
		.End()
		.AddGroup(B_HORIZONTAL)
			.SetInsets(B_USE_SMALL_INSETS)
			.Add(fStatus)
			.AddGlue()
			.Add(fPreviousButton)
			.Add(fNextButton)
			.Add(choiceField)
			.Add(fSavePatchButton)
		.End();

	_Regenerate();
	fSaved = fGenerated;	// nothing to lose until the user changes something
	fDirty = false;
}


CompareEditorView::~CompareEditorView()
{
	delete fSavePanel;
	if (!fHeadPath.IsEmpty())
		HiLo::RemoveGitHeadFile(fLeftPath.Path());
}


// The controls would otherwise target the window. The first difference is
// selected once the panes are laid out, as the window did after Show().
void
CompareEditorView::AllAttached()
{
	EditorPluginView::AllAttached();
	fChoiceMenu->SetTargetForItems(this);
	fPreviousButton->SetTarget(this);
	fNextButton->SetTarget(this);
	fSavePatchButton->SetTarget(this);
	if (!fFirstSelected) {
		fFirstSelected = true;
		BMessage select(kMsgSelect);
		select.AddInt32("index", 0);
		Window()->PostMessage(&select, this);
	}
}


void
CompareEditorView::MessageReceived(BMessage* message)
{
	int32 count = fModel.hunks.size();
	switch (message->what) {
		case kMsgSelect:
		{
			int32 index;
			if (message->FindInt32("index", &index) == B_OK && index >= 0
				&& index < count)
				_Select(index);
			break;
		}
		case kMsgNext:
			if (fSelected + 1 < count)
				_Select(fSelected + 1);
			break;
		case kMsgPrevious:
			if (fSelected > 0)
				_Select(fSelected - 1);
			break;

		case kMsgChoose:
		{
			int32 choice;
			if (message->FindInt32("choice", &choice) == B_OK
				&& choice >= kChooseLeft && choice <= kChooseNeither)
				_SetChoice((Choice)choice, false);
			break;
		}

		case kMsgDiscardReply:
		{
			int32 which;
			int32 index;
			int32 choice;
			if (message->FindInt32("which", &which) == B_OK && which == 1
				&& message->FindInt32("index", &index) == B_OK
				&& message->FindInt32("choice", &choice) == B_OK
				&& index >= 0 && index < count) {
				_Select(index);
				_SetChoice((Choice)choice, true);
			}
			break;
		}

		case kMsgSavePatch:
			_ShowSavePatchPanel();
			break;
		case kMsgPatchTarget:
			_SavePatch(message);
			break;

		default:
			EditorPluginView::MessageReceived(message);
			break;
	}
}


status_t
CompareEditorView::OpenFile(const entry_ref& /*ref*/)
{
	return B_NOT_SUPPORTED;
}


BString
CompareEditorView::Label() const
{
	BString label(fLeftPath.Leaf());
	label << " ↔ " << fRightPath.Leaf();
	return label;
}


bool
CompareEditorView::IsDirty() const
{
	return fDirty;
}


// Save Merge without its panel: the right file is the working copy.
status_t
CompareEditorView::Save()
{
	entry_ref ref;
	status_t status = get_ref_for_path(fRightPath.Path(), &ref);
	if (status != B_OK)
		return status;

	std::string text = _MergeText();
	status = WriteFileAtomically(ref, text.data(), text.size());
	if (status != B_OK)
		return status;

	fSaved = text;
	MergeEdited();
	return B_OK;
}


/** Keeps the other pane aligned through the hunk mapping. */
void
CompareEditorView::PaneScrolled(DiffTextView* pane)
{
	if (fGutter == NULL)
		return;		// still constructing
	fGutter->Invalidate();
	if (fSyncing)
		return;

	fSyncing = true;
	DiffTextView* other = pane == fLeftView ? fRightView : fLeftView;
	double top = (pane->Bounds().top - LineTop(pane, 0)) / pane->LineHeight(0);
	double mapped = MapLine(fModel.hunks, top, pane == fLeftView);
	ScrollClamped(other, pane->Bounds().left,
		LineTop(other, 0) + mapped * other->LineHeight(0));
	fSyncing = false;
}


void
CompareEditorView::MergeEdited()
{
	if (fMergeView == NULL)
		return;		// still constructing
	const bool dirty = _MergeText() != fSaved;
	if (dirty == fDirty)
		return;
	fDirty = dirty;
	DirtyChanged();
}


void
CompareEditorView::_Select(int index)
{
	fSelected = index;
	_UpdateStatus();

	const Hunk& hunk = fModel.hunks[index];
	fSyncing = true;	// each pane goes to its own side of the hunk
	ScrollToLine(fLeftView, hunk.leftStart);
	ScrollToLine(fRightView, hunk.rightStart);
	ScrollToLine(fMergeView, fMergeLines[index]);
	fSyncing = false;
	fLeftView->Invalidate();
	fRightView->Invalidate();
	fGutter->Invalidate();
}


/** Applies a choice to the selected difference. Unless confirmed, asks
	first when the merge pane holds hand edits that regenerating would lose. */
void
CompareEditorView::_SetChoice(Choice choice, bool confirmed)
{
	if (fModel.hunks[fSelected].choice == choice)
		return;

	if (!confirmed && _MergeText() != fGenerated) {
		BMessage* reply = new BMessage(kMsgDiscardReply);
		reply->AddInt32("index", fSelected);
		reply->AddInt32("choice", choice);
		BAlert* alert = new BAlert(B_TRANSLATE("Discard"),
			B_TRANSLATE("Discard your edits in the merge pane?"),
			B_TRANSLATE("Cancel"), B_TRANSLATE("Discard"), NULL,
			B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetShortcut(0, B_ESCAPE);
		alert->Go(new BInvoker(reply, this));
		_UpdateStatus();	// the popup shows the old choice until confirmed
		return;
	}

	fModel.hunks[fSelected].choice = choice;
	_Regenerate();
	_Select(fSelected);
}


void
CompareEditorView::_Regenerate()
{
	fGenerated = BuildMerge(fModel, &fMergeLines);
	fMergeView->SetText(fGenerated.c_str(), fGenerated.size());
	MergeEdited();
}


void
CompareEditorView::_UpdateStatus()
{
	BString text(B_TRANSLATE("Difference %index% of %count%"));
	BString number;
	number << fSelected + 1;
	text.ReplaceFirst("%index%", number.String());
	number.SetTo("");
	number << (int32)fModel.hunks.size();
	text.ReplaceFirst("%count%", number.String());
	fStatus->SetText(text.String());
	BMenuItem* item = fChoiceMenu->ItemAt(fModel.hunks[fSelected].choice);
	if (item != NULL)
		item->SetMarked(true);
	fPreviousButton->SetEnabled(fSelected > 0);
	fNextButton->SetEnabled(fSelected + 1 < (int)fModel.hunks.size());
}


std::string
CompareEditorView::_MergeText() const
{
	return std::string(fMergeView->Text(), fMergeView->TextLength());
}


void
CompareEditorView::_ShowSavePatchPanel()
{
	if (fSavePanel == NULL) {
		BMessenger messenger(this);
		BMessage message(kMsgPatchTarget);
		fSavePanel = new BFilePanel(B_SAVE_PANEL, &messenger, NULL, 0, false,
			&message);
	}
	BPath directory;
	if (fRightPath.GetParent(&directory) == B_OK)
		fSavePanel->SetPanelDirectory(directory.Path());
	fSavePanel->SetSaveText((BString(fRightPath.Leaf()) << ".patch").String());
	fSavePanel->Show();
}


/** Writes "diff -u left right" to the file the panel chose. A comparison
	with HEAD names the file as git would, not by its temporary file. */
void
CompareEditorView::_SavePatch(const BMessage* message)
{
	entry_ref directory;
	const char* name;
	entry_ref ref;
	if (message->FindRef("directory", &directory) != B_OK
		|| message->FindString("name", &name) != B_OK) {
		return;
	}
	BPath target(&directory);
	if (target.Append(name) != B_OK
		|| get_ref_for_path(target.Path(), &ref) != B_OK)
		return;

	std::string leftLabel;
	std::string rightLabel;
	if (!fHeadPath.IsEmpty()) {
		leftLabel = HiLo::GitPatchLabel(fHeadPath.String(), true);
		rightLabel = HiLo::GitPatchLabel(fHeadPath.String(), false);
	}
	std::string out;
	std::string err;
	int result = HiLo::RunArguments(HiLo::DiffPatchArguments(fLeftPath.Path(),
		fRightPath.Path(), leftLabel, rightLabel), out, err);
	if (result == 0) {
		_ShowAlert(B_TRANSLATE("Save Patch"), B_TRANSLATE("The files are now "
			"identical; there is no patch to save."), B_INFO_ALERT);
		return;
	}
	if (result != 1) {
		_ShowAlert(B_TRANSLATE("diff failed"), err.empty()
			? B_TRANSLATE("Could not run diff.") : err.c_str(), B_STOP_ALERT);
		return;
	}

	status_t status = WriteFileAtomically(ref, out.data(), out.size());
	if (status == B_OK) {
		BNode node(&ref);
		BNodeInfo info(&node);
		status = info.SetType("text/x-patch");
	}
	if (status != B_OK)
		_ShowAlert(B_TRANSLATE("Save failed"), strerror(status), B_STOP_ALERT);
}


void
CompareEditorView::_ShowAlert(const char* title, const char* text,
	alert_type type)
{
	BAlert* alert = new BAlert(title, text, B_TRANSLATE("OK"), NULL, NULL,
		B_WIDTH_AS_USUAL, type);
	alert->SetFlags(alert->Flags() | B_CLOSE_ON_ESCAPE);
	alert->Go(NULL);
}
