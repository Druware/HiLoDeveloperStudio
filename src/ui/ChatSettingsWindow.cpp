/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSettingsWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TextControl.h>
#include <new>
#include <string.h>

#include "ChatProtocol.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ChatSettingsWindow"


enum {
	kMsgModelChosen		= 'csMd',
		// string "id"
	kMsgSettingsOK		= 'csOK',
	kMsgSettingsCancel	= 'csCn',
	kMsgRemoveKey		= 'csRm'
};


static BMenuItem*
ModelItem(const char* label, const char* id)
{
	BMessage* message = new (std::nothrow) BMessage(kMsgModelChosen);
	if (message != NULL)
		message->AddString("id", id);
	return new (std::nothrow) BMenuItem(label, message);
}


ChatSettingsWindow::ChatSettingsWindow(BMessenger mainWindow, BRect mainFrame,
	const char* model, ApiKeySource source, bool environmentKey)
	:
	BWindow(BRect(200, 200, 600, 360), B_TRANSLATE("Chat Settings"),
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_ASYNCHRONOUS_CONTROLS),
	fMainWindow(mainWindow),
	fSource(source),
	fEnvironmentKey(environmentKey)
{
	// The product names are not translated.
	fModelMenu = new (std::nothrow) BPopUpMenu("model");
	bool listed = false;
	for (const HaikuCode::ChatModelInfo& info : HaikuCode::ChatModels()) {
		BMenuItem* item = ModelItem(info.label, info.id);
		if (item == NULL)
			continue;
		if (strcmp(info.id, model) == 0) {
			item->SetMarked(true);
			listed = true;
		}
		fModelMenu->AddItem(item);
	}
	// An id from the settings file that the chat does not list stays
	// selectable as it is.
	if (!listed) {
		BMenuItem* item = ModelItem(model, model);
		if (item != NULL) {
			item->SetMarked(true);
			fModelMenu->AddItem(item);
		}
	}
	BMenuField* modelField = new (std::nothrow) BMenuField("model",
		B_TRANSLATE("Model:"), fModelMenu);

	fKeyControl = new (std::nothrow) BTextControl("apiKey",
		B_TRANSLATE("API key:"), "", NULL);
	fKeyControl->TextView()->HideTyping(true);
	fKeyControl->TextView()->SetExplicitMinSize(BSize(240, B_SIZE_UNSET));

	fKeyStatusView = new (std::nothrow) BStringView("keyStatus", "");
	fRemoveButton = new (std::nothrow) BButton("removeKey",
		B_TRANSLATE("Remove Key"), new (std::nothrow) BMessage(kMsgRemoveKey));

	BButton* cancelButton = new (std::nothrow) BButton("cancel",
		B_TRANSLATE("Cancel"), new (std::nothrow) BMessage(kMsgSettingsCancel));
	BButton* okButton = new (std::nothrow) BButton("ok", B_TRANSLATE("OK"),
		new (std::nothrow) BMessage(kMsgSettingsOK));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGrid()
			.AddMenuField(modelField, 0, 0)
			.AddTextControl(fKeyControl, 0, 1)
			.SetColumnWeight(1, 1.0f)
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fKeyStatusView)
			.AddGlue()
			.Add(fRemoveButton)
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(okButton)
		.End();

	_UpdateKeyStatus();
	SetDefaultButton(okButton);
	CenterIn(mainFrame);
	fKeyControl->MakeFocus(true);
}


void
ChatSettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgModelChosen:
			// The pop-up menu marks the item; OK reads it.
			break;

		case kMsgSettingsOK:
			_SendSettings();
			Quit();
			break;

		case kMsgSettingsCancel:
			Quit();
			break;

		case kMsgRemoveKey:
		{
			// The key store may refuse: the main window answers with
			// kMsgChatKeyStatus, and until then the button stays disabled.
			BMessage remove(kMsgChatRemoveKey);
			if (fMainWindow.SendMessage(&remove) == B_OK)
				fRemoveButton->SetEnabled(false);
			break;
		}

		case kMsgChatKeyStatus:
			fEnvironmentKey = message->GetBool("environment",
				fEnvironmentKey);
			if (message->GetBool("stored", false))
				fSource = ApiKeySource::KeyStore;
			else if (fEnvironmentKey)
				fSource = ApiKeySource::Environment;
			else
				fSource = ApiKeySource::None;
			_UpdateKeyStatus();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
ChatSettingsWindow::_UpdateKeyStatus()
{
	switch (fSource) {
		case ApiKeySource::KeyStore:
			fKeyStatusView->SetText(
				B_TRANSLATE("A key is stored in the key store."));
			break;
		case ApiKeySource::Environment:
			fKeyStatusView->SetText(B_TRANSLATE(
				"ANTHROPIC_API_KEY from the environment is used."));
			break;
		case ApiKeySource::None:
			fKeyStatusView->SetText(B_TRANSLATE("No key is configured."));
			break;
	}
	fRemoveButton->SetEnabled(fSource == ApiKeySource::KeyStore);
}


void
ChatSettingsWindow::_SendSettings()
{
	BMessage settings(kMsgChatSettingsChanged);
	const char* model = NULL;
	BMenuItem* marked = fModelMenu->FindMarked();
	if (marked != NULL && marked->Message() != NULL)
		model = marked->Message()->GetString("id", NULL);
	if (model != NULL)
		settings.AddString("model", model);
	if (fKeyControl->Text()[0] != '\0')
		settings.AddString("key", fKeyControl->Text());
	fMainWindow.SendMessage(&settings);
}
