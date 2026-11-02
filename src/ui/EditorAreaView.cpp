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
	index = fTabView->CountTabs() - 1;
	status = document->OpenFile(ref);
	if (status != B_OK) {
		delete fTabView->RemoveTab(index);
		_UpdateCard();
		return status;
	}

	UpdateTabLabels();
	fTabView->Select(index);
	_UpdateCard();
	return B_OK;
}


DocumentView*
EditorAreaView::CurrentDocument() const
{
	if (CountDocuments() == 0)
		return NULL;
	return DocumentAt(fTabView->Selection());
}


int32
EditorAreaView::CountDocuments() const
{
	return fTabView->CountTabs();
}


DocumentView*
EditorAreaView::DocumentAt(int32 index) const
{
	BTab* tab = fTabView->TabAt(index);
	return tab != NULL ? dynamic_cast<DocumentView*>(tab->View()) : NULL;
}


void
EditorAreaView::CloseDocument(DocumentView* document)
{
	for (int32 i = 0; i < CountDocuments(); i++) {
		if (DocumentAt(i) == document) {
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
	const int32 count = CountDocuments();
	if (count < 2)
		return;

	fTabView->Select((fTabView->Selection() + direction + count) % count);
}


void
EditorAreaView::UpdateTabLabels()
{
	for (int32 i = 0; i < CountDocuments(); i++) {
		DocumentView* document = DocumentAt(i);
		BString label;
		if (document->IsModified())
			label = "\xE2\x80\xA2 ";
		label << document->Ref().name;
		BTab* tab = fTabView->TabAt(i);
		if (strcmp(tab->Label(), label.String()) != 0)
			tab->SetLabel(label.String());
	}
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
	else if (_SingleLineSelection(selection))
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
	if (_SingleLineSelection(selection))
		fFindBar->SetText(selection.String());
}


int32
EditorAreaView::_IndexOf(const char* path) const
{
	for (int32 i = 0; i < CountDocuments(); i++) {
		const char* documentPath = DocumentAt(i)->CurrentPath();
		if (documentPath != NULL && strcmp(documentPath, path) == 0)
			return i;
	}
	return -1;
}


void
EditorAreaView::_UpdateCard()
{
	fCardView->CardLayout()->SetVisibleItem(
		CountDocuments() > 0 ? kTabsCard : kPlaceholderCard);
}


bool
EditorAreaView::_SingleLineSelection(BString& text) const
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
