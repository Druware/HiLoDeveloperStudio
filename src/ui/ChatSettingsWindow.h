/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SETTINGS_WINDOW_H
#define CHAT_SETTINGS_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <map>
#include <string>
#include <vector>

#include "ApiKeyStore.h"
#include "ChatEndpoint.h"


class BButton;
class BListView;
class BPopUpMenu;
class BStringView;
class BTextControl;


// View > Chat Settings...: the model of new conversations, the Anthropic
// API key and the OpenAI-compatible endpoints. The Model menu lists the
// Anthropic models, then the models of each endpoint. The key is never
// shown: the field starts empty and hides what is typed, and a line says
// where the key in use comes from. Remove Key sends kMsgChatRemoveKey and
// is disabled until the main window says what the key store holds
// afterwards (kMsgChatKeyStatus), which sets the line and the button, as
// the key store may refuse. Add... and Edit... open a ChatEndpointWindow,
// which sends the endpoint back (kMsgChatEndpointEdited), with the key
// typed for it; Remove takes an endpoint off the list. The endpoints and
// their keys change only with OK, which sends kMsgChatSettingsChanged to
// the main window with the model and its endpoint, the endpoints and the
// keys typed, the Anthropic one only when one was typed.
class ChatSettingsWindow : public BWindow {
public:
								ChatSettingsWindow(BMessenger mainWindow,
									BRect mainFrame, const char* model,
									const char* endpointId,
									const std::vector<HiLo::ChatEndpoint>&
										endpoints,
									ApiKeySource source,
									bool environmentKey);
									// endpointId: the endpoint of model,
									// empty for the Anthropic API.
									// environmentKey: ANTHROPIC_API_KEY is
									// set, which is used once no key is
									// stored.

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			void				_UpdateKeyStatus();
			void				_BuildModelMenu();
			void				_UpdateEndpointList();
			void				_UpdateEndpointButtons();
			void				_EditEndpoint(int32 index);
			void				_EndpointEdited(BMessage* message);
			void				_RemoveEndpoint();
			void				_CloseEditor();
			void				_SendSettings();

			BMessenger			fMainWindow;
			BPopUpMenu*			fModelMenu;
			BTextControl*		fKeyControl;
			BStringView*		fKeyStatusView;
			BButton*			fRemoveButton;
			BListView*			fEndpointList;
			BButton*			fEditEndpointButton;
			BButton*			fRemoveEndpointButton;
			ApiKeySource		fSource;
			bool				fEnvironmentKey;
			std::string			fModel;
			std::string			fEndpointId;
									// The model chosen and its endpoint.
			std::vector<HiLo::ChatEndpoint> fEndpoints;
			std::map<std::string, BString> fEndpointKeys;
									// The keys typed for endpoints, by id,
									// stored with OK.
			BMessenger			fEditor;
									// The open ChatEndpointWindow.
};


#endif	// CHAT_SETTINGS_WINDOW_H
