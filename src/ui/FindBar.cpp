/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "FindBar.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <Looper.h>
#include <MessageFilter.h>
#include <StringView.h>
#include <TextControl.h>
#include <new>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FindBar"


// Enter and Escape in the field. BTextControl only invokes on Enter when the
// text changed since the last invocation, and it also invokes when it loses
// focus, so the field has no invocation message and these keys are handled
// here instead.
static filter_result
FieldKeyFilter(BMessage* message, BHandler** target, BMessageFilter*)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK)
		return B_DISPATCH_MESSAGE;

	uint32 what;
	if (bytes[0] == B_ENTER)
		what = kMsgFindNext;
	else if (bytes[0] == B_ESCAPE)
		what = kMsgHideFindBar;
	else
		return B_DISPATCH_MESSAGE;

	BLooper* looper = (*target)->Looper();
	if (looper != NULL)
		looper->PostMessage(what);
	return B_SKIP_MESSAGE;
}


FindBar::FindBar()
	:
	BGroupView("findBar", B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
{
	fTextControl = new (std::nothrow) BTextControl("findText",
		B_TRANSLATE("Find:"), "", NULL);
	fTextControl->SetModificationMessage(
		new (std::nothrow) BMessage(kMsgFindTextChanged));
	fTextControl->TextView()->AddFilter(new (std::nothrow) BMessageFilter(
		B_KEY_DOWN, &FieldKeyFilter));

	fMatchCaseBox = new (std::nothrow) BCheckBox("matchCase",
		B_TRANSLATE("Match case"), NULL);

	BButton* previousButton = new (std::nothrow) BButton("previous",
		B_TRANSLATE("Previous"), new (std::nothrow) BMessage(kMsgFindPrevious));
	BButton* nextButton = new (std::nothrow) BButton("next",
		B_TRANSLATE("Next"), new (std::nothrow) BMessage(kMsgFindNext));
	BButton* doneButton = new (std::nothrow) BButton("done",
		B_TRANSLATE("Done"), new (std::nothrow) BMessage(kMsgHideFindBar));

	fStatusView = new (std::nothrow) BStringView("findStatus", "");
	fStatusView->SetExplicitMinSize(BSize(80, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(fTextControl)
		.Add(fMatchCaseBox)
		.Add(previousButton)
		.Add(nextButton)
		.Add(fStatusView)
		.AddGlue()
		.Add(doneButton);
}


const char*
FindBar::Text() const
{
	return fTextControl->Text();
}


void
FindBar::SetText(const char* text)
{
	fTextControl->SetText(text);
}


bool
FindBar::MatchCase() const
{
	return fMatchCaseBox->Value() == B_CONTROL_ON;
}


void
FindBar::SetStatus(const char* status)
{
	fStatusView->SetText(status);
}


void
FindBar::FocusField()
{
	fTextControl->MakeFocus(true);
	fTextControl->TextView()->SelectAll();
}
