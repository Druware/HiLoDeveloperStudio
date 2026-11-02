/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorAreaView.h"

#include <CardLayout.h>
#include <CardView.h>
#include <Catalog.h>
#include <File.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>
#include <String.h>
#include <StringView.h>
#include <new>
#include <stdint.h>

#include "SourceTextView.h"
#include "SyntaxHighlighter.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "EditorAreaView"


enum {
	kPlaceholderCard = 0,
	kEditorCard
};

static const int32 kTabColumns = 4;


EditorAreaView::EditorAreaView()
	:
	BGroupView("editorArea", B_VERTICAL, 0)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fJumpBar = new (std::nothrow) BStringView("jumpBar",
		B_TRANSLATE("No Selection"));
	fJumpBar->SetTruncation(B_TRUNCATE_MIDDLE);
	fJumpBar->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fJumpBar->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BStringView* placeholder = new (std::nothrow) BStringView("noEditor",
		B_TRANSLATE("No Editor"));
	placeholder->SetAlignment(B_ALIGN_CENTER);
	placeholder->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fTextView = new (std::nothrow) SourceTextView("editor");
	// A non-wrapping text view reports its longest line as its minimum
	// width; fixed limits keep the window from growing with the content.
	fTextView->SetExplicitMinSize(BSize(200, 100));
	fTextView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fTextView->SetStylable(false);
	fTextView->SetFontAndColor(be_fixed_font);
	fTextView->SetWordWrap(false);
	fTextView->SetTabWidth(be_fixed_font->StringWidth(" ") * kTabColumns);
	fTextView->MakeEditable(false);
	fTextView->MakeSelectable(false);

	BScrollView* scrollView = new (std::nothrow) BScrollView("editorScroll",
		fTextView, 0, true, true, B_NO_BORDER);

	fCardView = new (std::nothrow) BCardView("editorCards");

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL, 0)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fJumpBar)
		.End()
		.Add(fCardView);

	// A card layout's maximum is the smallest maximum of its cards, so the
	// placeholder sits between glue to leave the card height unlimited.
	BLayoutBuilder::Cards<>(fCardView)
		.AddGroup(B_VERTICAL, 0)
			.AddGlue()
			.Add(placeholder)
			.AddGlue()
		.End()
		.Add(scrollView)
		.SetVisibleItem(kPlaceholderCard);
}


status_t
EditorAreaView::OpenFile(const entry_ref& ref)
{
	BFile file(&ref, B_READ_ONLY);
	status_t status = file.InitCheck();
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
	fTextView->SetLanguage(HaikuCode::SourceLanguageForPath(fPath.Path()));
	// Toggling undo drops the undo history of the previous file.
	fTextView->SetDoesUndo(false);
	fTextView->LoadText(text.String(), text.Length());
	fTextView->SetDoesUndo(true);
	fTextView->SetModified(false);
	fTextView->MakeEditable(true);
	fTextView->MakeSelectable(true);
	fTextView->Select(0, 0);
	fTextView->ScrollToOffset(0);
	fJumpBar->SetText(fPath.Path());
	fCardView->CardLayout()->SetVisibleItem(kEditorCard);
	return B_OK;
}


status_t
EditorAreaView::Save()
{
	if (CurrentPath() == NULL)
		return B_NO_INIT;

	BFile file(&fRef, B_WRITE_ONLY | B_ERASE_FILE);
	status_t status = file.InitCheck();
	if (status != B_OK)
		return status;

	const int32 length = fTextView->TextLength();
	ssize_t written = file.Write(fTextView->Text(), length);
	if (written < 0)
		return written;
	if (written != length)
		return B_IO_ERROR;

	fTextView->SetModified(false);
	return B_OK;
}


bool
EditorAreaView::IsModified() const
{
	return fTextView->IsModified();
}


const char*
EditorAreaView::CurrentPath() const
{
	if (fPath.InitCheck() != B_OK)
		return NULL;
	return fPath.Path();
}


void
EditorAreaView::GoToLine(int32 line)
{
	if (CurrentPath() == NULL || line < 1 || line > fTextView->CountLines())
		return;

	int32 start = fTextView->OffsetAt(line - 1);
	int32 end = line < fTextView->CountLines()
		? fTextView->OffsetAt(line) : fTextView->TextLength();
	fTextView->Select(start, end);
	fTextView->ScrollToSelection();
	fTextView->MakeFocus(true);
}
