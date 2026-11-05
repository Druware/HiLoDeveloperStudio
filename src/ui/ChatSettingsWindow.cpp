/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSettingsWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <SeparatorItem.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <new>
#include <string.h>

#include "ChatEndpointWindow.h"
#include "ChatProtocol.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ChatSettingsWindow"


enum {
	kMsgModelChosen			= 'csMd',
		// strings "id" and "endpoint"
	kMsgSettingsOK			= 'csOK',
	kMsgSettingsCancel		= 'csCn',
	kMsgRemoveKey			= 'csRm',
	kMsgAddEndpoint			= 'csAd',
	kMsgEditEndpoint		= 'csEd',
	kMsgRemoveEndpoint		= 'csRe',
	kMsgEndpointSelected	= 'csSe'
};


static BMenuItem*
ModelItem(const char* label, const char* id, const char* endpoint)
{
	BMessage* message = new (std::nothrow) BMessage(kMsgModelChosen);
	if (message != NULL) {
		message->AddString("id", id);
		message->AddString("endpoint", endpoint);
	}
	return new (std::nothrow) BMenuItem(label, message);
}


ChatSettingsWindow::ChatSettingsWindow(BMessenger mainWindow, BRect mainFrame,
	const char* model, const char* endpointId,
	const std::vector<HaikuCode::ChatEndpoint>& endpoints,
	ApiKeySource source, bool environmentKey)
	:
	BWindow(BRect(200, 200, 600, 360), B_TRANSLATE("Chat Settings"),
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_ASYNCHRONOUS_CONTROLS),
	fMainWindow(mainWindow),
	fSource(source),
	fEnvironmentKey(environmentKey),
	fModel(model != NULL ? model : ""),
	fEndpointId(endpointId != NULL ? endpointId : ""),
	fEndpoints(endpoints)
{
	fModelMenu = new (std::nothrow) BPopUpMenu("model");
	_BuildModelMenu();
	BMenuField* modelField = new (std::nothrow) BMenuField("model",
		B_TRANSLATE("Model:"), fModelMenu);

	fKeyControl = new (std::nothrow) BTextControl("apiKey",
		B_TRANSLATE("Anthropic API key:"), "", NULL);
	fKeyControl->TextView()->HideTyping(true);
	fKeyControl->TextView()->SetExplicitMinSize(BSize(240, B_SIZE_UNSET));

	fKeyStatusView = new (std::nothrow) BStringView("keyStatus", "");
	fRemoveButton = new (std::nothrow) BButton("removeKey",
		B_TRANSLATE("Remove Key"), new (std::nothrow) BMessage(kMsgRemoveKey));

	BStringView* endpointsLabel = new (std::nothrow) BStringView(
		"endpointsLabel", B_TRANSLATE("OpenAI-compatible endpoints:"));
	fEndpointList = new (std::nothrow) BListView("endpoints");
	fEndpointList->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgEndpointSelected));
	fEndpointList->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgEditEndpoint));
	fEndpointList->SetTarget(this);
	BScrollView* endpointScroll = new (std::nothrow) BScrollView(
		"endpointScroll", fEndpointList, 0, false, true);
	endpointScroll->SetExplicitMinSize(BSize(280, 90));
	BButton* addEndpointButton = new (std::nothrow) BButton("addEndpoint",
		B_TRANSLATE("Add" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgAddEndpoint));
	fEditEndpointButton = new (std::nothrow) BButton("editEndpoint",
		B_TRANSLATE("Edit" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgEditEndpoint));
	fRemoveEndpointButton = new (std::nothrow) BButton("removeEndpoint",
		B_TRANSLATE("Remove"), new (std::nothrow) BMessage(
			kMsgRemoveEndpoint));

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
		.Add(endpointsLabel)
		.AddGroup(B_HORIZONTAL)
			.Add(endpointScroll, 1.0f)
			.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
				.Add(addEndpointButton)
				.Add(fEditEndpointButton)
				.Add(fRemoveEndpointButton)
				.AddGlue()
			.End()
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(okButton)
		.End();

	_UpdateKeyStatus();
	_UpdateEndpointList();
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
			_CloseEditor();
			Quit();
			break;

		case kMsgSettingsCancel:
			_CloseEditor();
			Quit();
			break;

		case kMsgEndpointSelected:
			_UpdateEndpointButtons();
			break;

		case kMsgAddEndpoint:
			_EditEndpoint(-1);
			break;

		case kMsgEditEndpoint:
			if (fEndpointList->CurrentSelection() >= 0)
				_EditEndpoint(fEndpointList->CurrentSelection());
			break;

		case kMsgRemoveEndpoint:
			_RemoveEndpoint();
			break;

		case kMsgChatEndpointEdited:
			_EndpointEdited(message);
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


bool
ChatSettingsWindow::QuitRequested()
{
	_CloseEditor();
	return true;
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


// The Anthropic models, then the models of each endpoint, with the model
// chosen marked; when it is gone, with its endpoint or from it, the
// default model is.
void
ChatSettingsWindow::_BuildModelMenu()
{
	BMenuItem* marked = fModelMenu->FindMarked();
	if (marked != NULL && marked->Message() != NULL) {
		fModel = marked->Message()->GetString("id", "");
		fEndpointId = marked->Message()->GetString("endpoint", "");
	}
	while (BMenuItem* item = fModelMenu->RemoveItem((int32)0))
		delete item;

	// The product names and model ids are not translated.
	BMenuItem* markedItem = NULL;
	for (const HaikuCode::ChatModelInfo& info : HaikuCode::ChatModels()) {
		BMenuItem* item = ModelItem(info.label, info.id, "");
		if (item == NULL)
			continue;
		if (fEndpointId.empty() && fModel == info.id)
			markedItem = item;
		fModelMenu->AddItem(item);
	}
	// An id from the settings file that the chat does not list stays
	// selectable as it is.
	if (fEndpointId.empty() && markedItem == NULL && !fModel.empty()) {
		markedItem = ModelItem(fModel.c_str(), fModel.c_str(), "");
		if (markedItem != NULL)
			fModelMenu->AddItem(markedItem);
	}

	for (const HaikuCode::ChatEndpoint& endpoint : fEndpoints) {
		if (!endpoint.models.empty())
			fModelMenu->AddItem(new (std::nothrow) BSeparatorItem());
		for (const std::string& model : endpoint.models) {
			BString label(model.c_str());
			label << " \xE2\x80\x94 " << endpoint.name.c_str();
			BMenuItem* item = ModelItem(label.String(), model.c_str(),
				endpoint.id.c_str());
			if (item == NULL)
				continue;
			if (fEndpointId == endpoint.id && fModel == model)
				markedItem = item;
			fModelMenu->AddItem(item);
		}
	}

	if (markedItem == NULL) {
		fEndpointId.clear();
		fModel = HaikuCode::kDefaultChatModel;
		markedItem = fModelMenu->ItemAt(0);
	}
	if (markedItem != NULL)
		markedItem->SetMarked(true);
}


void
ChatSettingsWindow::_UpdateEndpointList()
{
	const int32 selection = fEndpointList->CurrentSelection();
	while (BListItem* item = fEndpointList->RemoveItem((int32)0))
		delete item;
	for (const HaikuCode::ChatEndpoint& endpoint : fEndpoints) {
		BString label(endpoint.name.c_str());
		label << " \xE2\x80\x94 " << endpoint.baseUrl.c_str();
		fEndpointList->AddItem(new (std::nothrow) BStringItem(
			label.String()));
	}
	if (selection >= 0 && selection < fEndpointList->CountItems())
		fEndpointList->Select(selection);
	_UpdateEndpointButtons();
}


void
ChatSettingsWindow::_UpdateEndpointButtons()
{
	const bool selected = fEndpointList->CurrentSelection() >= 0;
	fEditEndpointButton->SetEnabled(selected);
	fRemoveEndpointButton->SetEnabled(selected);
}


// One editor at a time: a second request brings it to the front. index is
// -1 for a new endpoint.
void
ChatSettingsWindow::_EditEndpoint(int32 index)
{
	if (fEditor.LockTarget()) {
		BLooper* looper = NULL;
		fEditor.Target(&looper);
		BWindow* window = dynamic_cast<BWindow*>(looper);
		if (window != NULL)
			window->Activate();
		looper->Unlock();
		return;
	}

	const bool isNew = index < 0;
	if (!isNew && index >= (int32)fEndpoints.size())
		return;
	HaikuCode::ChatEndpoint endpoint;
	BString pendingKey;
	if (!isNew) {
		endpoint = fEndpoints[index];
		auto key = fEndpointKeys.find(endpoint.id);
		if (key != fEndpointKeys.end())
			pendingKey = key->second;
	}

	ChatEndpointWindow* window = new (std::nothrow) ChatEndpointWindow(
		BMessenger(this), fMainWindow, Frame(), endpoint, isNew,
		pendingKey);
	if (window == NULL)
		return;
	fEditor = BMessenger(window);
	window->Show();
}


// A new endpoint gets its id here, from its name; an edited one keeps its
// id, and with it its stored key.
void
ChatSettingsWindow::_EndpointEdited(BMessage* message)
{
	std::vector<HaikuCode::ChatEndpoint> read;
	std::string error;
	if (!HaikuCode::ChatEndpointsFromJson(message->GetString("endpoint", ""),
			read, error) || read.size() != 1) {
		return;
	}

	HaikuCode::ChatEndpoint endpoint = read[0];
	const std::string original = message->GetString("original", "");
	int32 index = -1;
	for (size_t i = 0; i < fEndpoints.size() && !original.empty(); i++) {
		if (fEndpoints[i].id == original)
			index = (int32)i;
	}
	if (index >= 0) {
		endpoint.id = original;
		fEndpoints[index] = endpoint;
	} else {
		endpoint.id = HaikuCode::NewChatEndpointId(endpoint.name, fEndpoints);
		fEndpoints.push_back(endpoint);
		index = (int32)fEndpoints.size() - 1;
	}

	const char* key;
	if (endpoint.auth == HaikuCode::ChatEndpointAuth::None)
		fEndpointKeys.erase(endpoint.id);
	else if (message->FindString("key", &key) == B_OK && key[0] != '\0')
		fEndpointKeys[endpoint.id] = key;

	_BuildModelMenu();
	_UpdateEndpointList();
	fEndpointList->Select(index);
}


// The endpoint's stored key is removed by the main window with OK.
void
ChatSettingsWindow::_RemoveEndpoint()
{
	const int32 index = fEndpointList->CurrentSelection();
	if (index < 0 || index >= (int32)fEndpoints.size())
		return;
	fEndpointKeys.erase(fEndpoints[index].id);
	fEndpoints.erase(fEndpoints.begin() + index);
	_BuildModelMenu();
	_UpdateEndpointList();
}


void
ChatSettingsWindow::_CloseEditor()
{
	if (fEditor.IsValid())
		fEditor.SendMessage(B_QUIT_REQUESTED);
	fEditor = BMessenger();
}


void
ChatSettingsWindow::_SendSettings()
{
	// The model chosen last, as the menu marks it.
	_BuildModelMenu();

	BMessage settings(kMsgChatSettingsChanged);
	settings.AddString("model", fModel.c_str());
	settings.AddString("endpoint", fEndpointId.c_str());
	settings.AddString("endpoints",
		HaikuCode::ChatEndpointsToJson(fEndpoints).c_str());
	for (const auto& entry : fEndpointKeys) {
		if (HaikuCode::FindChatEndpoint(fEndpoints, entry.first) == NULL)
			continue;
		settings.AddString("endpoint_key_id", entry.first.c_str());
		settings.AddString("endpoint_key", entry.second.String());
	}
	if (fKeyControl->Text()[0] != '\0')
		settings.AddString("key", fKeyControl->Text());
	fMainWindow.SendMessage(&settings);
}
