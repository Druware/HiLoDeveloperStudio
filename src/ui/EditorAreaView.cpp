/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorAreaView.h"

#include <CardLayout.h>
#include <CardView.h>
#include <Catalog.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <String.h>
#include <StringView.h>
#include <TabView.h>
#include <Window.h>
#include <new>
#include <string.h>

#include "DocumentView.h"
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


// Tells the window whenever another document becomes the current one.
class DocumentTabView : public BTabView {
public:
								DocumentTabView();

	virtual	void				Select(int32 index);
};


DocumentTabView::DocumentTabView()
	:
	BTabView("documentTabs", B_WIDTH_FROM_LABEL)
{
}


void
DocumentTabView::Select(int32 index)
{
	BTabView::Select(index);
	if (Window() != NULL)
		Window()->PostMessage(kMsgDocumentSelected);
}


EditorAreaView::EditorAreaView()
	:
	BGroupView("editorArea", B_VERTICAL, 0),
	fProjectEditor(NULL),
	fFindBarVisible(false)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BStringView* placeholder = new (std::nothrow) BStringView("noEditor",
		B_TRANSLATE("No Editor"));
	placeholder->SetAlignment(B_ALIGN_CENTER);
	placeholder->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fTabView = new (std::nothrow) DocumentTabView();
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


status_t
EditorAreaView::OpenFile(const entry_ref& ref)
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

	DocumentView* document = new (std::nothrow) DocumentView();
	BTab* tab = new (std::nothrow) BTab(document);
	if (document == NULL || tab == NULL) {
		delete tab;
		delete document;
		return B_NO_MEMORY;
	}

	// Added first, so that the document is attached while it loads.
	fTabView->AddTab(document, tab);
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
	return fTabView->CountTabs() - (fProjectEditor != NULL ? 1 : 0);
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
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		if (fTabView->TabAt(i)->View() == document) {
			// The tab owns its view, so this deletes the document.
			delete fTabView->RemoveTab(i);
			break;
		}
	}
	_UpdateCard();
	if (Window() != NULL)
		Window()->PostMessage(kMsgDocumentSelected);
}


bool
EditorAreaView::AnyModified() const
{
	for (int32 i = 0; i < CountDocuments(); i++) {
		if (DocumentAt(i)->IsModified())
			return true;
	}
	return false;
}


void
EditorAreaView::SelectAdjacentDocument(int32 direction)
{
	const int32 count = fTabView->CountTabs();
	if (count < 2)
		return;

	fTabView->Select((fTabView->Selection() + direction + count) % count);
}


void
EditorAreaView::UpdateTabLabels()
{
	for (int32 i = 0; i < fTabView->CountTabs(); i++) {
		DocumentView* document
			= dynamic_cast<DocumentView*>(fTabView->TabAt(i)->View());
		if (document == NULL)
			continue;
		BString label;
		if (document->IsModified())
			label = "\xE2\x80\xA2 ";
		label << document->Ref().name;
		BTab* tab = fTabView->TabAt(i);
		if (strcmp(tab->Label(), label.String()) != 0)
			tab->SetLabel(label.String());
	}
}


void
EditorAreaView::ShowProjectEditor(ProjectEditorView* editor,
	const char* label)
{
	if (fProjectEditor == NULL) {
		BTab* tab = new (std::nothrow) BTab(editor);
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


DocumentView*
EditorAreaView::DocumentForPath(const char* path) const
{
	int32 index = _IndexOf(path);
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
	if (CurrentDocument() == NULL)
		return;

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
	if (document != NULL)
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
		DocumentView* document
			= dynamic_cast<DocumentView*>(fTabView->TabAt(i)->View());
		const char* documentPath
			= document != NULL ? document->CurrentPath() : NULL;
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
