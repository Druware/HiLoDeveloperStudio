/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NamePromptWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <Looper.h>
#include <MessageFilter.h>
#include <TextControl.h>
#include <new>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NamePromptWindow"


enum {
	kMsgPromptOK		= 'pOK_',
	kMsgPromptCancel	= 'pCnl'
};


// Enter and Escape in the field; see FindBar for why the text control's own
// invocation is not used.
static filter_result
FieldKeyFilter(BMessage* message, BHandler** target, BMessageFilter*)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK)
		return B_DISPATCH_MESSAGE;

	uint32 what;
	if (bytes[0] == B_ENTER)
		what = kMsgPromptOK;
	else if (bytes[0] == B_ESCAPE)
		what = kMsgPromptCancel;
	else
		return B_DISPATCH_MESSAGE;

	BLooper* looper = (*target)->Looper();
	if (looper != NULL)
		looper->PostMessage(what);
	return B_SKIP_MESSAGE;
}


NamePromptWindow::NamePromptWindow(const char* title, const char* label,
	const BMessage& message, BMessenger target, const char* text,
	bool allowEmpty, bool secret, const char* optionLabel)
	:
	BWindow(BRect(200, 200, 560, 300), title, B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS
			| B_NOT_ZOOMABLE | B_NOT_RESIZABLE),
	fOptionControl(NULL),
	fMessage(message),
	fTarget(target),
	fAllowEmpty(allowEmpty)
{
	fNameControl = new (std::nothrow) BTextControl("name", label,
		text != NULL ? text : "", NULL);
	fNameControl->TextView()->AddFilter(new (std::nothrow) BMessageFilter(
		B_KEY_DOWN, &FieldKeyFilter));
	fNameControl->SetExplicitMinSize(BSize(300, B_SIZE_UNSET));
	if (secret)
		fNameControl->TextView()->HideTyping(true);

	BButton* cancelButton = new (std::nothrow) BButton("cancel",
		B_TRANSLATE("Cancel"), new (std::nothrow) BMessage(kMsgPromptCancel));
	BButton* okButton = new (std::nothrow) BButton("ok", B_TRANSLATE("OK"),
		new (std::nothrow) BMessage(kMsgPromptOK));

	if (optionLabel != NULL) {
		fOptionControl = new (std::nothrow) BCheckBox("option", optionLabel,
			NULL);
	}

	BLayoutBuilder::Group<> builder(this, B_VERTICAL);
	builder.SetInsets(B_USE_WINDOW_INSETS);
	builder.Add(fNameControl);
	if (fOptionControl != NULL)
		builder.Add(fOptionControl);
	builder.AddGroup(B_HORIZONTAL)
		.AddGlue()
		.Add(cancelButton)
		.Add(okButton)
	.End();

	SetDefaultButton(okButton);
	CenterOnScreen();
	fNameControl->MakeFocus(true);
	fNameControl->TextView()->SelectAll();
}


void
NamePromptWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPromptOK:
		{
			if (fNameControl->Text()[0] == '\0' && !fAllowEmpty)
				break;
			BMessage reply(fMessage);
			reply.AddString("name", fNameControl->Text());
			if (fOptionControl != NULL) {
				reply.AddBool("option",
					fOptionControl->Value() == B_CONTROL_ON);
			}
			fTarget.SendMessage(&reply);
			Quit();
			break;
		}

		case kMsgPromptCancel:
			Quit();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}
