/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorAreaView.h"

#include <CardLayout.h>
#include <CardView.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <String.h>
#include <StringView.h>
#include <TabView.h>
#include <Window.h>
#include <math.h>
#include <new>
#include <string.h>

#include "DocumentView.h"
#include "EditorPlugin.h"
#include "FindBar.h"
#include "Messages.h"
#include "ProjectEditorView.h"
#include "SourceTextView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "EditorAreaView"


enum {
	kPlaceholderCard = 0,
	kTabsCard
};


// A tab with a close box at its right end.
class DocumentTab : public BTab {
public:
								DocumentTab(BView* view);

	virtual	void				DrawFocusMark(BView* owner, BRect frame);
	virtual	void				DrawLabel(BView* owner, BRect frame);
};


// Tells the window whenever another document becomes the current one, and
// when the close box of a tab is clicked; has the editor area check the
// selected document for changes on disk.
class DocumentTabView : public BTabView {
public:
								DocumentTabView(BHandler* diskCheckTarget);

	virtual	void				Select(int32 index);
	virtual	BRect				TabFrame(int32 index) const;
	virtual	void				MouseDown(BPoint where);

private:
			BHandler*			fDiskCheckTarget;
};


// The side of the square close box: the ascent of the font.
static float
CloseBoxSide(const BView* view)
{
	font_height height;
	view->GetFontHeight(&height);
	return ceilf(height.ascent);
}


// What the close box adds to the width of a tab: the box and the margin on
// its right.
static float
CloseBoxWidth(const BView* view)
{
	return CloseBoxSide(view) + be_control_look->DefaultLabelSpacing();
}


// The close box of the tab with the frame: at its right end, centred
// vertically. Used both to draw the box and to find clicks on it.
static BRect
CloseBoxFrame(const BView* view, BRect tabFrame)
{
	const float side = CloseBoxSide(view);
	const float right = floorf(tabFrame.right
		- be_control_look->DefaultLabelSpacing());
	const float top = floorf((tabFrame.top + tabFrame.bottom - side) / 2.0f);
	return BRect(right - side + 1, top, right, top + side - 1);
}


DocumentTab::DocumentTab(BView* view)
	:
	BTab(view)
{
}


// Under the label, which does not take the close box's part of the frame.
void
DocumentTab::DrawFocusMark(BView* owner, BRect frame)
{
	frame.right -= CloseBoxWidth(owner);
	BTab::DrawFocusMark(owner, frame);
}


// The label keeps the width the base class gives it; the close box is an
// "x" of about 60% of the font's ascent, dimmed on the tabs in the back.
void
DocumentTab::DrawLabel(BView* owner, BRect frame)
{
	BRect labelFrame(frame);
	labelFrame.right -= CloseBoxWidth(owner);
	BTab::DrawLabel(owner, labelFrame);

	const BRect box = CloseBoxFrame(owner, frame);
	const float inset = floorf((box.Width() + 1) * 0.2f);
	rgb_color color = ui_color(B_PANEL_TEXT_COLOR);
	if (!IsSelected())
		color = mix_color(color, ui_color(B_PANEL_BACKGROUND_COLOR), 96);

	const rgb_color highColor = owner->HighColor();
	owner->SetHighColor(color);
	owner->StrokeLine(BPoint(box.left + inset, box.top + inset),
		BPoint(box.right - inset, box.bottom - inset));
	owner->StrokeLine(BPoint(box.left + inset, box.bottom - inset),
		BPoint(box.right - inset, box.top + inset));
	owner->SetHighColor(highColor);
}


DocumentTabView::DocumentTabView(BHandler* diskCheckTarget)
	:
	BTabView("documentTabs", B_WIDTH_FROM_LABEL),
	fDiskCheckTarget(diskCheckTarget)
{
}


void
DocumentTabView::Select(int32 index)
{
	BTabView::Select(index);
	if (Window() != NULL) {
		Window()->PostMessage(kMsgDocumentSelected);
		Window()->PostMessage(kMsgCheckDiskChanges, fDiskCheckTarget);
	}
}


// The base class's widths from the labels, each with room for its close
// box. The tabs are only at the top.
BRect
DocumentTabView::TabFrame(int32 index) const
{
	if (index < 0 || index >= CountTabs())
		return BRect();

	const float padding = ceilf(be_control_look->DefaultLabelSpacing() * 3.3f)
		+ CloseBoxWidth(this);
	float x = BControlLook::ComposeSpacing(B_USE_WINDOW_SPACING);
	for (int32 i = 0; i < index; i++)
		x += StringWidth(TabAt(i)->Label()) + padding;
	return BRect(x, 0.0f, x + StringWidth(TabAt(index)->Label()) + padding,
		TabHeight());
}


// A click on a close box asks the window to close that tab, without
// selecting it here; the back and forward buttons keep their meaning.
void
DocumentTabView::MouseDown(BPoint where)
{
	int32 buttons = 0;
	BMessage* current = Window()->CurrentMessage();
	if (current != NULL)
		current->FindInt32("buttons", &buttons);

	if ((buttons & (B_MOUSE_BUTTON(4) | B_MOUSE_BUTTON(5))) == 0) {
		for (int32 i = 0; i < CountTabs(); i++) {
			if (!CloseBoxFrame(this, TabFrame(i)).Contains(where))
				continue;

			BMessage message(kMsgCloseTab);
			message.AddInt32("index", i);
			Window()->PostMessage(&message);
			return;
		}
	}

	BTabView::MouseDown(where);
}


EditorAreaView::EditorAreaView()
	:
	BGroupView("editorArea", B_VERTICAL, 0),
	fProjectEditor(NULL),
	fFindBarVisible(false),
	fMarkdownPaneLayout(kEditorAndPreview),
	fJsonPaneLayout(kEditorAndPreview)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BStringView* placeholder = new (std::nothrow) BStringView("noEditor",
		B_TRANSLATE("No Editor"));
	placeholder->SetAlignment(B_ALIGN_CENTER);
	placeholder->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fTabView = new (std::nothrow) DocumentTabView(this);
	fTabView->SetBorder(B_NO_BORDER);
	fTabView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fFindBar = new (std::nothrow) FindBar();
	fFindBar->Hide();

	fCardView = new (std::nothrow) BCardView("editorCards");

	BLayoutBuilder::Group<>(this)
		.Add(fFindBar)
		.Add(fCardView);

	// A card layout's maximum is the smallest maximum of its cards, so the
	// placeholder sits between glue to leave the card height unlimited.
	BLayoutBuilder::Cards<>(fCardView)
		.AddGroup(B_VERTICAL, 0)
			.AddGlue()
			.Add(placeholder)
			.AddGlue()
		.End()
		.Add(fTabView)
		.SetVisibleItem(kPlaceholderCard);
}


void
EditorAreaView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCheckDiskChanges:
			_CheckDiskChanges(message->GetBool("all", false));
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


// Checked from the message loop rather than here: an alert shown while the
// window is still being activated would take the activation away from it.
void
EditorAreaView::WindowActivated(bool active)
{
	BGroupView::WindowActivated(active);
	if (!active || Window() == NULL)
		return;

	BMessage message(kMsgCheckDiskChanges);
	message.AddBool("all", true);
	Window()->PostMessage(&message, this);
}


status_t
EditorAreaView::OpenFile(const entry_ref& ref, bool readOnly)
{
	BPath path(&ref);
	status_t status = path.InitCheck();
	if (status != B_OK)
		return status;

	int32 index = _IndexOf(path.Path());
	if (index >= 0) {
		fTabView->Select(index);
		return B_OK;
	}

	// Read-only tabs, such as the user guide, are text.
	const EditorPlugin* plugin = readOnly ? NULL : EditorPluginFor(ref);
	EditorPluginView* pluginView = plugin != NULL ? plugin->create() : NULL;
	BTab* pluginTab = pluginView != NULL
		? new (std::nothrow) DocumentTab(pluginView) : NULL;
	if (pluginTab != NULL) {
		// Added first, so that the view is attached while it loads.
		fTabView->AddTab(pluginView, pluginTab);
		const int32 tabIndex = fTabView->CountTabs() - 1;
		if (pluginView->OpenFile(ref) == B_OK) {
			UpdateTabLabels();
			fTabView->Select(tabIndex);
			_UpdateCard();
			return B_OK;
		}
		// Such as a .issues file that is not an issues document: the text
		// can still be read and repaired.
		delete fTabView->RemoveTab(tabIndex);
	} else
		delete pluginView;

	const HiLo::SourceLanguage language
		= HiLo::SourceLanguageForPath(path.Path());
	DocumentView* document = new (std::nothrow) DocumentView(language,
		readOnly);
	BTab* tab = new (std::nothrow) DocumentTab(document);
	if (document == NULL || tab == NULL) {
		delete tab;
		delete document;
		return B_NO_MEMORY;
	}

	// Added first, so that the document is attached while it loads.
	fTabView->AddTab(document, tab);
	// Before the text is loaded, so that a hidden preview is not rendered.
	// Does nothing without a preview.
	document->SetPaneLayout(language == HiLo::SourceLanguage::Json
		? fJsonPaneLayout : fMarkdownPaneLayout);
	const int32 tabIndex = fTabView->CountTabs() - 1;
	status = document->OpenFile(ref);
	if (status != B_OK) {
		delete fTabView->RemoveTab(tabIndex);
		_UpdateCard();
		return status;
	}

	UpdateTabLabels();
	fTabView->Select(tabIndex);
	_UpdateCard();
	return B_OK;
}


DocumentView*
EditorAreaView::CurrentDocument() const
{
	if (fTabView->CountTabs() == 0)
		return NULL;
	BTab* tab = fTabView->TabAt(fTabView->Selection());
	return tab != NULL ? dynamic_cast<DocumentView*>(tab->View()) : NULL;
}


int32
EditorAreaView::CountDocuments() const
{
	int32 count = 0;
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		if (dynamic_cast<DocumentView*>(fTabView->TabAt(i)->View()) != NULL)
			count++;
	}
	return count;
}


DocumentView*
EditorAreaView::DocumentAt(int32 index) const
{
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		DocumentView* document
			= dynamic_cast<DocumentView*>(fTabView->TabAt(i)->View());
		if (document != NULL && index-- == 0)
			return document;
	}
	return NULL;
}


void
EditorAreaView::CloseDocument(DocumentView* document)
{
	if (document != NULL && document->CurrentPath() != NULL
		&& Window() != NULL) {
		BMessage closed(kMsgDocumentClosed);
		closed.AddString("path", document->CurrentPath());
		Window()->PostMessage(&closed);
	}
	_CloseTabOf(document);
}


bool
EditorAreaView::AnyModified() const
{
	for (int32 i = 0; i < CountDocuments(); i++) {
		if (DocumentAt(i)->IsModified())
			return true;
	}
	for (int32 i = 0; i < CountPluginViews(); i++) {
		if (PluginViewAt(i)->IsDirty())
			return true;
	}
	return false;
}


EditorPluginView*
EditorAreaView::CurrentPluginView() const
{
	if (fTabView->CountTabs() == 0)
		return NULL;
	BTab* tab = fTabView->TabAt(fTabView->Selection());
	return tab != NULL ? dynamic_cast<EditorPluginView*>(tab->View()) : NULL;
}


int32
EditorAreaView::CountPluginViews() const
{
	int32 count = 0;
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		if (dynamic_cast<EditorPluginView*>(fTabView->TabAt(i)->View())
				!= NULL) {
			count++;
		}
	}
	return count;
}


EditorPluginView*
EditorAreaView::PluginViewAt(int32 index) const
{
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		EditorPluginView* view
			= dynamic_cast<EditorPluginView*>(fTabView->TabAt(i)->View());
		if (view != NULL && index-- == 0)
			return view;
	}
	return NULL;
}


void
EditorAreaView::ClosePluginView(EditorPluginView* view)
{
	_CloseTabOf(view);
}


void
EditorAreaView::ShowPluginView(EditorPluginView* view)
{
	BTab* tab = new (std::nothrow) DocumentTab(view);
	if (tab == NULL) {
		delete view;
		return;
	}
	fTabView->AddTab(view, tab);
	UpdateTabLabels();
	fTabView->Select(fTabView->CountTabs() - 1);
	_UpdateCard();
}


void
EditorAreaView::_CloseTabOf(BView* view)
{
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		if (fTabView->TabAt(i)->View() == view) {
			// The tab owns its view, so this deletes it.
			delete fTabView->RemoveTab(i);
			break;
		}
	}
	_UpdateCard();
	if (Window() != NULL)
		Window()->PostMessage(kMsgDocumentSelected);
}


void
EditorAreaView::SelectAdjacentDocument(int32 direction)
{
	const int32 count = fTabView->CountTabs();
	if (count < 2)
		return;

	fTabView->Select((fTabView->Selection() + direction + count) % count);
}


bool
EditorAreaView::SelectTab(int32 index)
{
	if (index < 0 || index >= fTabView->CountTabs())
		return false;

	fTabView->Select(index);
	return true;
}


void
EditorAreaView::UpdateTabLabels()
{
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		BView* view = fTabView->TabAt(i)->View();
		DocumentView* document = dynamic_cast<DocumentView*>(view);
		EditorPluginView* pluginView = dynamic_cast<EditorPluginView*>(view);
		if (document == NULL && pluginView == NULL)
			continue;
		BString label;
		if (document != NULL ? document->IsModified() : pluginView->IsDirty())
			label = "\xE2\x80\xA2 ";
		if (document != NULL)
			label << document->Ref().name;
		else
			label << pluginView->Label();
		BTab* tab = fTabView->TabAt(i);
		if (strcmp(tab->Label(), label.String()) != 0)
			tab->SetLabel(label.String());
	}
}


void
EditorAreaView::SetMarkdownPaneLayout(MarkdownLayout layout)
{
	fMarkdownPaneLayout = layout;
}


void
EditorAreaView::SetJsonPaneLayout(MarkdownLayout layout)
{
	fJsonPaneLayout = layout;
}


void
EditorAreaView::ShowProjectEditor(ProjectEditorView* editor,
	const char* label)
{
	if (fProjectEditor == NULL) {
		BTab* tab = new (std::nothrow) DocumentTab(editor);
		if (tab == NULL) {
			delete editor;
			return;
		}
		fProjectEditor = editor;
		fTabView->AddTab(editor, tab);
	}

	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		BTab* tab = fTabView->TabAt(i);
		if (tab->View() != fProjectEditor)
			continue;
		tab->SetLabel(label);
		fTabView->Select(i);
		break;
	}
	_UpdateCard();
}


ProjectEditorView*
EditorAreaView::ProjectEditor() const
{
	return fProjectEditor;
}


bool
EditorAreaView::IsProjectEditorSelected() const
{
	if (fProjectEditor == NULL || fTabView->CountTabs() == 0)
		return false;
	BTab* tab = fTabView->TabAt(fTabView->Selection());
	return tab != NULL && tab->View() == fProjectEditor;
}


void
EditorAreaView::CloseProjectEditor()
{
	for (int32 i = 0; fProjectEditor != NULL && i < fTabView->CountTabs();
			i++) {
		if (fTabView->TabAt(i)->View() == fProjectEditor) {
			// The tab owns its view, so this deletes the editor.
			delete fTabView->RemoveTab(i);
			fProjectEditor = NULL;
		}
	}
	_UpdateCard();
	if (Window() != NULL)
		Window()->PostMessage(kMsgDocumentSelected);
}


bool
EditorAreaView::HasTabs() const
{
	return fTabView->CountTabs() > 0;
}


const char*
EditorAreaView::CurrentPath() const
{
	DocumentView* document = CurrentDocument();
	return document != NULL ? document->CurrentPath() : NULL;
}


void
EditorAreaView::GoToLine(int32 line)
{
	DocumentView* document = CurrentDocument();
	if (document != NULL)
		document->GoToLine(line);
}


void
EditorAreaView::SelectRange(int32 line, int32 column, int32 length)
{
	DocumentView* document = CurrentDocument();
	if (document != NULL)
		document->SelectRange(line, column, length);
}


// A path with ".." components, such as that of a listed file outside the
// project directory joined to the project directory by the window, names
// its tab by the normalized path, which a tab keeps from its entry_ref.
// When BPath cannot normalize it, as when a directory on the way is gone,
// the path is used as given and matches no tab.
DocumentView*
EditorAreaView::DocumentForPath(const char* path) const
{
	BPath normalized(path);
	int32 index = _IndexOf(normalized.InitCheck() == B_OK
		? normalized.Path() : path);
	return index >= 0
		? dynamic_cast<DocumentView*>(fTabView->TabAt(index)->View()) : NULL;
}


void
EditorAreaView::ClearAnnotations()
{
	for (int32 i = 0; i < CountDocuments(); i++)
		DocumentAt(i)->ClearAnnotations();
}


void
EditorAreaView::ShowFindBar(const char* initialText)
{
	DocumentView* document = CurrentDocument();
	if (document == NULL)
		return;

	document->RevealEditor();
	BString selection;
	if (initialText != NULL)
		fFindBar->SetText(initialText);
	else if (SingleLineSelection(selection))
		fFindBar->SetText(selection.String());

	if (!fFindBarVisible) {
		fFindBar->Show();
		fFindBarVisible = true;
	}
	fFindBar->FocusField();
}


void
EditorAreaView::HideFindBar()
{
	if (!fFindBarVisible)
		return;

	fFindBar->Hide();
	fFindBarVisible = false;
	fFindBar->SetStatus("");
	DocumentView* document = CurrentDocument();
	if (document != NULL && document->PaneLayout() != kPreviewOnly)
		document->TextView()->MakeFocus(true);
}


void
EditorAreaView::FindNext()
{
	_Find(true);
}


void
EditorAreaView::FindPrevious()
{
	_Find(false);
}


// Searches as the user types: from the start of the selection, so that a
// match that only grows stays selected.
void
EditorAreaView::FindTextChanged()
{
	DocumentView* document = CurrentDocument();
	if (document == NULL)
		return;

	if (fFindBar->Text()[0] == '\0') {
		fFindBar->SetStatus("");
		return;
	}

	int32 start;
	int32 end;
	document->TextView()->GetSelection(&start, &end);
	document->TextView()->Select(start, start);
	_Find(true);
}


void
EditorAreaView::UseSelectionForFind()
{
	BString selection;
	if (SingleLineSelection(selection))
		fFindBar->SetText(selection.String());
}


int32
EditorAreaView::_IndexOf(const char* path) const
{
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		BView* view = fTabView->TabAt(i)->View();
		DocumentView* document = dynamic_cast<DocumentView*>(view);
		EditorPluginView* pluginView = dynamic_cast<EditorPluginView*>(view);
		const char* documentPath = document != NULL ? document->CurrentPath()
			: pluginView != NULL ? pluginView->Path() : NULL;
		if (documentPath != NULL && strcmp(documentPath, path) == 0)
			return i;
	}
	return -1;
}


void
EditorAreaView::_UpdateCard()
{
	fCardView->CardLayout()->SetVisibleItem(
		fTabView->CountTabs() > 0 ? kTabsCard : kPlaceholderCard);
}


// The documents in the back are not attached, so their console lines are
// sent from here. An alert blocks the window's thread, so no tab closes
// while this runs.
void
EditorAreaView::_CheckDiskChanges(bool all)
{
	DocumentView* current = CurrentDocument();
	bool reloaded = false;
	for (int32 i = 0; i < CountDocuments(); i++) {
		DocumentView* document = DocumentAt(i);
		if (!all && document != current)
			continue;

		BString logLine;
		if (document->CheckDiskChange(logLine))
			reloaded = true;
		if (logLine.Length() > 0 && Window() != NULL) {
			BMessage message(kMsgLogLine);
			message.AddString("line", logLine.String());
			Window()->PostMessage(&message);
		}
	}
	// A reload drops the modified mark of a tab.
	if (reloaded)
		UpdateTabLabels();
}


bool
EditorAreaView::SingleLineSelection(BString& text) const
{
	DocumentView* document = CurrentDocument();
	if (document == NULL)
		return false;

	SourceTextView* textView = document->TextView();
	int32 start;
	int32 end;
	textView->GetSelection(&start, &end);
	if (start == end)
		return false;

	text.SetTo(textView->Text() + start, end - start);
	return text.FindFirst('\n') < 0;
}


void
EditorAreaView::_Find(bool forward)
{
	DocumentView* document = CurrentDocument();
	if (document == NULL)
		return;

	document->RevealEditor();
	int32 index;
	int32 count;
	bool found = document->TextView()->Find(fFindBar->Text(), forward,
		fFindBar->MatchCase(), true, &index, &count);

	BString status;
	if (found) {
		status = B_TRANSLATE("%index% of %count%");
		BString number;
		number << index;
		status.ReplaceFirst("%index%", number.String());
		number = "";
		number << count;
		status.ReplaceFirst("%count%", number.String());
	} else if (fFindBar->Text()[0] != '\0')
		status = B_TRANSLATE("Not found");
	fFindBar->SetStatus(status.String());
}
