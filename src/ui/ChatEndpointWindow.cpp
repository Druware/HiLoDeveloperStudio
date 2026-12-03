/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatEndpointWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "ApiKeyStore.h"
#include "BuildRunner.h"
#include "Messages.h"
#include "PluralText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ChatEndpointWindow"


enum {
	kMsgPresetChosen	= 'cePr',
		// int32 "index" in ChatEndpointPresets(), -1 for Custom
	kMsgAuthChosen		= 'ceAu',
		// int32 "auth", a HiLo::ChatEndpointAuth
	kMsgVariableChanged	= 'ceVa',
	kMsgRemoveKey		= 'ceRk',
	kMsgFetchModels		= 'ceFe',
	kMsgFetchOutput		= 'ceFo',
		// string "line"
	kMsgFetchFinished	= 'ceFf',
		// int32 "exit_code"
	kMsgEndpointOK		= 'ceOK',
	kMsgEndpointCancel	= 'ceCn'
};


static const int32 kExitNotExecutable = 127;
static const int32 kHttpOK = 200;


static BTextView*
ListTextView(const char* name, float minHeight)
{
	BTextView* view = new (std::nothrow) BTextView(name);
	if (view != NULL) {
		view->SetStylable(false);
		view->SetWordWrap(false);
		view->SetExplicitMinSize(BSize(320, minHeight));
	}
	return view;
}


// The lines of view's text with the blanks at their ends removed, without
// the empty ones.
static std::vector<std::string>
Lines(const BTextView* view)
{
	std::vector<std::string> lines;
	const std::string text(view->Text(), view->TextLength());
	size_t start = 0;
	while (start <= text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		BString line(text.substr(start, end - start).c_str());
		line.Trim();
		if (!line.IsEmpty())
			lines.push_back(line.String());
		start = end + 1;
	}
	return lines;
}


static std::string
Joined(const std::vector<std::string>& lines)
{
	std::string text;
	for (const std::string& line : lines) {
		if (!text.empty())
			text += "\n";
		text += line;
	}
	return text;
}


static std::string
TrimmedText(const BTextControl* control)
{
	BString text(control->Text());
	text.Trim();
	return text.String();
}


static BMenuItem*
IntItem(const char* label, uint32 what, const char* field, int32 value)
{
	BMessage* message = new (std::nothrow) BMessage(what);
	if (message != NULL)
		message->AddInt32(field, value);
	return new (std::nothrow) BMenuItem(label, message);
}


ChatEndpointWindow::ChatEndpointWindow(BMessenger target,
	BMessenger mainWindow, BRect frame,
	const HiLo::ChatEndpoint& endpoint, bool isNew,
	const BString& pendingKey)
	:
	BWindow(BRect(0, 0, 460, 520), isNew ? B_TRANSLATE("Add Endpoint")
			: B_TRANSLATE("Edit Endpoint"),
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target),
	fMainWindow(mainWindow),
	fOriginal(endpoint),
	fIsNew(isNew),
	fAuth(endpoint.auth),
	fKeyStored(false),
	fPendingKey(pendingKey),
	fRunner(NULL),
	fFetching(false),
	fFetchStatus(0)
{
	BMenuField* presetField = NULL;
	if (isNew) {
		BPopUpMenu* presetMenu = new (std::nothrow) BPopUpMenu("preset");
		BMenuItem* custom = IntItem(B_TRANSLATE_COMMENT("Custom",
			"Endpoint preset: start from empty fields"), kMsgPresetChosen,
			"index", -1);
		if (custom != NULL) {
			custom->SetMarked(true);
			presetMenu->AddItem(custom);
		}
		// The product names are not translated.
		const std::vector<HiLo::ChatEndpoint>& presets
			= HiLo::ChatEndpointPresets();
		for (size_t i = 0; i < presets.size(); i++) {
			BMenuItem* item = IntItem(presets[i].name.c_str(),
				kMsgPresetChosen, "index", (int32)i);
			if (item != NULL)
				presetMenu->AddItem(item);
		}
		presetField = new (std::nothrow) BMenuField("preset",
			B_TRANSLATE("Start from:"), presetMenu);
	}

	fNameControl = new (std::nothrow) BTextControl("name",
		B_TRANSLATE("Name:"), "", NULL);
	fUrlControl = new (std::nothrow) BTextControl("url",
		B_TRANSLATE("Base URL:"), "", NULL);
	fUrlControl->TextView()->SetExplicitMinSize(BSize(280, B_SIZE_UNSET));

	fAuthMenu = new (std::nothrow) BPopUpMenu("auth");
	fAuthMenu->AddItem(IntItem(B_TRANSLATE_COMMENT("Bearer token",
		"Endpoint key: sent as \"Authorization: Bearer <key>\""),
		kMsgAuthChosen, "auth", (int32)HiLo::ChatEndpointAuth::Bearer));
	fAuthMenu->AddItem(IntItem(B_TRANSLATE_COMMENT("Header of its own",
		"Endpoint key: sent in the header named below"), kMsgAuthChosen,
		"auth", (int32)HiLo::ChatEndpointAuth::Header));
	fAuthMenu->AddItem(IntItem(B_TRANSLATE_COMMENT("No key",
		"Endpoint key: none, as for a local server"), kMsgAuthChosen, "auth",
		(int32)HiLo::ChatEndpointAuth::None));
	BMenuField* authField = new (std::nothrow) BMenuField("auth",
		B_TRANSLATE("Key sent as:"), fAuthMenu);
	fHeaderControl = new (std::nothrow) BTextControl("header",
		B_TRANSLATE("Header:"), "", NULL);
	fKeyControl = new (std::nothrow) BTextControl("apiKey",
		B_TRANSLATE("API key:"), "", NULL);
	fKeyControl->TextView()->HideTyping(true);
	fVariableControl = new (std::nothrow) BTextControl("variable",
		B_TRANSLATE("Key variable:"), "",
		new (std::nothrow) BMessage(kMsgVariableChanged));
	fVariableControl->SetModificationMessage(
		new (std::nothrow) BMessage(kMsgVariableChanged));
	fVariableControl->SetToolTip(B_TRANSLATE("The environment variable "
		"whose value is the key when none is stored"));

	fKeyStatusView = new (std::nothrow) BStringView("keyStatus", "");
	fKeyStatusView->SetTruncation(B_TRUNCATE_END);
	fKeyStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fRemoveKeyButton = new (std::nothrow) BButton("removeKey",
		B_TRANSLATE("Remove Key"), new (std::nothrow) BMessage(kMsgRemoveKey));

	BStringView* modelsLabel = new (std::nothrow) BStringView("modelsLabel",
		B_TRANSLATE("Models, one per line:"));
	fModelsView = ListTextView("models", 90);
	fFetchButton = new (std::nothrow) BButton("fetch",
		B_TRANSLATE("Fetch Models"), new (std::nothrow) BMessage(
			kMsgFetchModels));
	fFetchButton->SetToolTip(B_TRANSLATE("Ask the endpoint which models it "
		"offers; they replace the list"));
	fFetchStatusView = new (std::nothrow) BStringView("fetchStatus", "");
	fFetchStatusView->SetTruncation(B_TRUNCATE_END);
	fFetchStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));

	BStringView* headersLabel = new (std::nothrow) BStringView(
		"headersLabel", B_TRANSLATE("More headers, one \"Name: value\" per "
			"line:"));
	fHeadersView = ListTextView("headers", 45);
	fQueryControl = new (std::nothrow) BTextControl("query",
		B_TRANSLATE("Query:"), "", NULL);
	fQueryControl->SetToolTip(B_TRANSLATE("Added to every URL after '?', "
		"such as api-version=2024-10-21"));
	fMaxTokensControl = new (std::nothrow) BTextControl("maxTokens",
		B_TRANSLATE("Token limit:"), "", NULL);
	fMaxTokensControl->SetToolTip(B_TRANSLATE("The most tokens of a reply; "
		"empty for the server's own limit"));
	fContextControl = new (std::nothrow) BTextControl("contextTokens",
		B_TRANSLATE("Context window:"), "", NULL);
	fContextControl->SetToolTip(B_TRANSLATE("The most tokens the models "
		"take in a request with its reply, as their documentation gives it; "
		"a conversation is compacted well before. Empty when not known"));
	fCompletionTokensBox = new (std::nothrow) BCheckBox("completionTokens",
		B_TRANSLATE("Send the limit as max_completion_tokens"), NULL);
	fCompletionTokensBox->SetToolTip(B_TRANSLATE("OpenAI's reasoning models "
		"need this; most other servers take max_tokens"));

	BButton* cancelButton = new (std::nothrow) BButton("cancel",
		B_TRANSLATE("Cancel"), new (std::nothrow) BMessage(
			kMsgEndpointCancel));
	BButton* okButton = new (std::nothrow) BButton("ok", B_TRANSLATE("OK"),
		new (std::nothrow) BMessage(kMsgEndpointOK));

	BLayoutBuilder::Group<> builder(this, B_VERTICAL);
	builder.SetInsets(B_USE_WINDOW_INSETS);
	BLayoutBuilder::Grid<BLayoutBuilder::Group<> > grid = builder.AddGrid();
	// The preset row comes first, for a new endpoint only.
	const int32 row = presetField != NULL ? 1 : 0;
	if (presetField != NULL)
		grid.AddMenuField(presetField, 0, 0);
	grid.AddTextControl(fNameControl, 0, row)
		.AddTextControl(fUrlControl, 0, row + 1)
		.AddMenuField(authField, 0, row + 2)
		.AddTextControl(fHeaderControl, 0, row + 3)
		.AddTextControl(fKeyControl, 0, row + 4)
		.AddTextControl(fVariableControl, 0, row + 5)
		.SetColumnWeight(1, 1.0f)
	.End()
	.AddGroup(B_HORIZONTAL)
		.Add(fKeyStatusView, 1.0f)
		.Add(fRemoveKeyButton)
	.End()
	.Add(modelsLabel)
	.Add(new (std::nothrow) BScrollView("modelsScroll", fModelsView, 0,
		false, true), 1.0f)
	.AddGroup(B_HORIZONTAL)
		.Add(fFetchButton)
		.Add(fFetchStatusView, 1.0f)
	.End()
	.Add(headersLabel)
	.Add(new (std::nothrow) BScrollView("headersScroll", fHeadersView, 0,
		false, true), 0.5f)
	.AddGrid()
		.AddTextControl(fQueryControl, 0, 0)
		.AddTextControl(fMaxTokensControl, 0, 1)
		.AddTextControl(fContextControl, 0, 2)
		.SetColumnWeight(1, 1.0f)
	.End()
	.Add(fCompletionTokensBox)
	.AddGroup(B_HORIZONTAL)
		.AddGlue()
		.Add(cancelButton)
		.Add(okButton)
	.End();

	fRunner = new (std::nothrow) BuildRunner(BMessenger(this));
	if (!isNew && endpoint.auth != HiLo::ChatEndpointAuth::None)
		fKeyStored = ApiKeyStore::HasStoredEndpointKey(endpoint.id.c_str());
	_SetFields(endpoint);
	SetDefaultButton(okButton);
	CenterIn(frame);
	fNameControl->MakeFocus(true);
}


ChatEndpointWindow::~ChatEndpointWindow()
{
	delete fRunner;
	HiLo::RemoveChatRequestFiles(fFetchFiles);
}


void
ChatEndpointWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPresetChosen:
		{
			const int32 index = message->GetInt32("index", -1);
			const std::vector<HiLo::ChatEndpoint>& presets
				= HiLo::ChatEndpointPresets();
			if (index >= 0 && index < (int32)presets.size())
				_SetFields(presets[index]);
			else
				_SetFields(HiLo::ChatEndpoint());
			break;
		}

		case kMsgAuthChosen:
			_SetAuth((HiLo::ChatEndpointAuth)message->GetInt32("auth",
				(int32)HiLo::ChatEndpointAuth::Bearer));
			break;

		case kMsgVariableChanged:
			_UpdateKeyStatus();
			break;

		case kMsgRemoveKey:
		{
			// The key store may refuse: the main window's reply says what
			// it holds afterwards, and until then the button stays
			// disabled.
			BMessage remove(kMsgChatRemoveKey);
			remove.AddString("endpoint", fOriginal.id.c_str());
			remove.AddString("variable", TrimmedText(fVariableControl).c_str());
			if (fMainWindow.SendMessage(&remove, this) == B_OK)
				fRemoveKeyButton->SetEnabled(false);
			break;
		}

		case kMsgChatKeyStatus:
			fKeyStored = message->GetBool("stored", false);
			_UpdateKeyStatus();
			break;

		case kMsgFetchModels:
			_FetchModels();
			break;

		case kMsgFetchOutput:
		{
			const char* line = message->GetString("line", "");
			int32_t status;
			if (HiLo::ParseChatStatusLine(line, status))
				fFetchStatus = status;
			else
				fFetchLines.push_back(line);
			break;
		}

		case kMsgFetchFinished:
			_FetchFinished(message->GetInt32("exit_code", -1));
			break;

		case kMsgEndpointOK:
			_Save();
			break;

		case kMsgEndpointCancel:
			Quit();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
ChatEndpointWindow::_SetFields(const HiLo::ChatEndpoint& endpoint)
{
	fNameControl->SetText(endpoint.name.c_str());
	fUrlControl->SetText(endpoint.baseUrl.c_str());
	fHeaderControl->SetText(endpoint.authHeader.c_str());
	fVariableControl->SetText(endpoint.keyVariable.c_str());
	const std::string models = Joined(endpoint.models);
	fModelsView->SetText(models.c_str(), (int32)models.size());
	const std::string headers = Joined(endpoint.headers);
	fHeadersView->SetText(headers.c_str(), (int32)headers.size());
	fQueryControl->SetText(endpoint.query.c_str());
	BString maxTokens;
	if (endpoint.maxTokens > 0)
		maxTokens << endpoint.maxTokens;
	fMaxTokensControl->SetText(maxTokens.String());
	BString contextTokens;
	if (endpoint.contextTokens > 0)
		contextTokens << endpoint.contextTokens;
	fContextControl->SetText(contextTokens.String());
	fCompletionTokensBox->SetValue(endpoint.maxCompletionTokens
		? B_CONTROL_ON : B_CONTROL_OFF);
	fFetchStatusView->SetText("");
	_SetAuth(endpoint.auth);
}


// The endpoint the fields describe, with the id it had; false only for a
// token limit or a context window that is not a whole number. The endpoint
// is not checked.
bool
ChatEndpointWindow::_ReadFields(HiLo::ChatEndpoint& endpoint,
	std::string& error) const
{
	endpoint = HiLo::ChatEndpoint();
	endpoint.id = fOriginal.id;
	endpoint.name = TrimmedText(fNameControl);
	endpoint.baseUrl = TrimmedText(fUrlControl);
	endpoint.auth = fAuth;
	if (fAuth == HiLo::ChatEndpointAuth::Header)
		endpoint.authHeader = TrimmedText(fHeaderControl);
	if (fAuth != HiLo::ChatEndpointAuth::None)
		endpoint.keyVariable = TrimmedText(fVariableControl);
	endpoint.models = Lines(fModelsView);
	endpoint.headers = Lines(fHeadersView);
	endpoint.query = TrimmedText(fQueryControl);
	endpoint.maxCompletionTokens
		= fCompletionTokensBox->Value() == B_CONTROL_ON;

	const std::string maxTokens = TrimmedText(fMaxTokensControl);
	if (!maxTokens.empty()) {
		char* end = NULL;
		const long value = strtol(maxTokens.c_str(), &end, 10);
		if (end == NULL || *end != '\0' || value < 0 || value > 10000000) {
			error = "the token limit is not a whole number up to 10000000";
			return false;
		}
		endpoint.maxTokens = (int32)value;
	}

	const std::string contextTokens = TrimmedText(fContextControl);
	if (!contextTokens.empty()) {
		char* end = NULL;
		const long long value = strtoll(contextTokens.c_str(), &end, 10);
		if (end == NULL || *end != '\0' || value < 0 || value > 100000000) {
			error = "the context window is not a whole number up to "
				"100000000";
			return false;
		}
		endpoint.contextTokens = value;
	}
	return true;
}


void
ChatEndpointWindow::_SetAuth(HiLo::ChatEndpointAuth auth)
{
	fAuth = auth;
	for (int32 i = 0; i < fAuthMenu->CountItems(); i++) {
		BMenuItem* item = fAuthMenu->ItemAt(i);
		if (item->Message() != NULL
			&& item->Message()->GetInt32("auth", -1) == (int32)auth) {
			item->SetMarked(true);
		}
	}
	fHeaderControl->SetEnabled(auth == HiLo::ChatEndpointAuth::Header);
	fKeyControl->SetEnabled(auth != HiLo::ChatEndpointAuth::None);
	fVariableControl->SetEnabled(auth != HiLo::ChatEndpointAuth::None);
	_UpdateKeyStatus();
}


void
ChatEndpointWindow::_UpdateKeyStatus()
{
	const std::string variable = TrimmedText(fVariableControl);
	BString text;
	if (fAuth == HiLo::ChatEndpointAuth::None)
		text = B_TRANSLATE("This endpoint needs no key.");
	else if (!fPendingKey.IsEmpty()) {
		text = B_TRANSLATE("The key you typed is stored when you click OK "
			"in Settings.");
	} else if (fKeyStored)
		text = B_TRANSLATE("A key is stored in the key store.");
	else if (ApiKeyStore::HasEnvironmentVariable(variable.c_str())) {
		text = B_TRANSLATE("%variable% from the environment is used.");
		text.ReplaceFirst("%variable%", variable.c_str());
	} else
		text = B_TRANSLATE("No key is configured.");
	fKeyStatusView->SetText(text.String());
	fKeyStatusView->SetToolTip(text.String());
	fRemoveKeyButton->SetEnabled(fKeyStored && !fIsNew
		&& fAuth != HiLo::ChatEndpointAuth::None);
}


// The key is the one typed, else the one typed before, else the one in
// use: the key store's (which may ask for access) or the environment's.
void
ChatEndpointWindow::_FetchModels()
{
	if (fFetching)
		return;

	HiLo::ChatEndpoint endpoint;
	std::string error;
	BString key(fKeyControl->Text());
	if (_ReadFields(endpoint, error)) {
		if (key.IsEmpty())
			key = fPendingKey;
		if (key.IsEmpty() && endpoint.auth
				!= HiLo::ChatEndpointAuth::None) {
			if (!fIsNew) {
				ApiKeyStore::LoadEndpointKey(endpoint.id.c_str(),
					endpoint.keyVariable.c_str(), key);
			} else if (ApiKeyStore::HasEnvironmentVariable(
					endpoint.keyVariable.c_str())) {
				key = getenv(endpoint.keyVariable.c_str());
			}
		}
		if (key.IsEmpty()
			&& endpoint.auth != HiLo::ChatEndpointAuth::None) {
			fFetchStatusView->SetText(B_TRANSLATE("There is no key to ask "
				"the endpoint with."));
			return;
		}

		BPath path;
		if (find_directory(B_SYSTEM_TEMP_DIRECTORY, &path) != B_OK)
			path.SetTo("/tmp");
		if (HiLo::WriteModelsRequestFiles(path.Path(), endpoint,
				key.String(), fFetchFiles, error)) {
			fFetchLines.clear();
			fFetchStatus = 0;
			status_t status = B_NO_MEMORY;
			if (fRunner != NULL) {
				status = fRunner->Start(HiLo::ChatCurlCommand(
					fFetchFiles), kMsgFetchFinished, error, false,
					kMsgFetchOutput);
			}
			if (status == B_OK) {
				fFetching = true;
				fFetchButton->SetEnabled(false);
				fFetchStatusView->SetText(B_TRANSLATE("Fetching the models"
					B_UTF8_ELLIPSIS));
				return;
			}
			HiLo::RemoveChatRequestFiles(fFetchFiles);
			fFetchFiles = HiLo::ChatRequestFiles();
			if (error.empty())
				error = strerror(status);
		}
	}

	BString text(B_TRANSLATE("Could not fetch the models: %error%"));
	text.ReplaceFirst("%error%", error.c_str());
	fFetchStatusView->SetText(text.String());
	fFetchStatusView->SetToolTip(text.String());
}


void
ChatEndpointWindow::_FetchFinished(int32 exitCode)
{
	_EndFetch();

	BString text;
	std::vector<std::string> models;
	std::string error;
	std::string body;
	for (const std::string& line : fFetchLines)
		body += line + "\n";
	if (exitCode == kExitNotExecutable) {
		text = B_TRANSLATE("curl could not be run. Install it with "
			"\"pkgman install curl\".");
	} else if (fFetchStatus == kHttpOK
		&& HiLo::ParseChatModelList(body, models, error)) {
		if (models.empty())
			text = B_TRANSLATE("The endpoint lists no models.");
		else {
			const std::string list = Joined(models);
			fModelsView->SetText(list.c_str(), (int32)list.size());
			text = PluralText(B_TRANSLATE("{0, plural, one{Found # model.} "
				"other{Found # models.}}"), (int32)models.size());
		}
	} else {
		if (fFetchStatus != kHttpOK)
			error = HiLo::ChatErrorText(fFetchStatus, fFetchLines);
		text = B_TRANSLATE("Could not fetch the models: %error%");
		text.ReplaceFirst("%error%", error.c_str());
	}
	fFetchLines.clear();
	fFetchStatusView->SetText(text.String());
	fFetchStatusView->SetToolTip(text.String());
}


void
ChatEndpointWindow::_EndFetch()
{
	HiLo::RemoveChatRequestFiles(fFetchFiles);
	fFetchFiles = HiLo::ChatRequestFiles();
	fFetching = false;
	fFetchButton->SetEnabled(true);
}


void
ChatEndpointWindow::_Save()
{
	HiLo::ChatEndpoint endpoint;
	std::string error;
	if (!_ReadFields(endpoint, error)
		|| !HiLo::ValidateChatEndpoint(endpoint, error)) {
		BString text(B_TRANSLATE("The endpoint cannot be saved: %error%."));
		text.ReplaceFirst("%error%", error.c_str());
		BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Endpoint"),
			text.String(), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT);
		if (alert != NULL) {
			alert->SetShortcut(0, B_ESCAPE);
			alert->Go(NULL);
		}
		return;
	}

	// The settings window gives a new endpoint its id; until then it has
	// one, as HiLo::ChatEndpointsFromJson() drops an entry without.
	if (fIsNew)
		endpoint.id = "new";
	BMessage edited(kMsgChatEndpointEdited);
	edited.AddString("endpoint", HiLo::ChatEndpointsToJson(
		std::vector<HiLo::ChatEndpoint>(1, endpoint)).c_str());
	edited.AddString("original", fIsNew ? "" : fOriginal.id.c_str());
	if (endpoint.auth != HiLo::ChatEndpointAuth::None
		&& fKeyControl->Text()[0] != '\0') {
		edited.AddString("key", fKeyControl->Text());
	}
	fTarget.SendMessage(&edited);
	Quit();
}
