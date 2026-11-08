/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SETTINGS_VIEW_H
#define CHAT_SETTINGS_VIEW_H


#include <GroupView.h>
#include <Messenger.h>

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


// The Chat section of View > Settings...: the model of new conversations,
// the Anthropic API key and the OpenAI-compatible endpoints. The Model menu
// lists the Anthropic models, then the models of each endpoint. The key is
// never shown: the field starts empty and hides what is typed, and a line
// says where the key in use comes from. Remove Key sends kMsgChatRemoveKey and
// is disabled until the main window says what the key store holds
// afterwards (kMsgChatKeyStatus), which sets the line and the button, as
// the key store may refuse. Add... and Edit... open a ChatEndpointWindow,
// which sends the endpoint back (kMsgChatEndpointEdited), with the key
// typed for it; Remove takes an endpoint off the list. The endpoints and
// their keys change only with the Settings window's OK, which calls
// Apply(): it sends kMsgChatSettingsChanged to the main window with the
// model and its endpoint, the endpoints and the keys typed, the Anthropic
// one only when one was typed.
class ChatSettingsView : public BGroupView {
public:
								ChatSettingsView(BMessenger mainWindow,
									const char* model,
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

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				Apply();
									// Sends the settings to the main
									// window.
			void				CloseEditor();
									// Closes the endpoint editor, if one
									// is open; before the window closes.
			void				MakeKeyFocus();
									// Focuses the key field.

private:
			void				_UpdateKeyStatus();
			void				_BuildModelMenu();
			void				_UpdateEndpointList();
			void				_UpdateEndpointButtons();
			void				_EditEndpoint(int32 index);
			void				_EndpointEdited(BMessage* message);
			void				_RemoveEndpoint();

			BMessenger			fMainWindow;
			BPopUpMenu*			fModelMenu;
			BTextControl*		fKeyControl;
			BStringView*		fKeyStatusView;
			BButton*			fRemoveButton;
			BListView*			fEndpointList;
			BButton*			fAddEndpointButton;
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


#endif	// CHAT_SETTINGS_VIEW_H
