/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_ENDPOINT_WINDOW_H
#define CHAT_ENDPOINT_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include <string>
#include <vector>

#include "ChatEndpoint.h"
#include "ChatTransport.h"


class BButton;
class BCheckBox;
class BPopUpMenu;
class BStringView;
class BTextControl;
class BTextView;
class BuildRunner;


enum {
	kMsgChatEndpointEdited		= 'ceEd'
		// To the ChatSettingsView: string "endpoint" (the endpoint,
		// as HiLo::ChatEndpointsToJson() writes a list of one),
		// string "original" (its id; empty for a new endpoint) and
		// optional string "key" (a key typed for it)
};


// Settings > Chat > Add... or Edit...: one OpenAI-compatible endpoint. A new
// endpoint starts from a preset (HiLo::ChatEndpointPresets()). The
// key is never shown: the field starts empty and hides what is typed, and
// a line says where the key in use comes from; a typed key goes to the
// Chat section, which stores it when the Settings window's OK is clicked.
// Remove Key
// asks the main window at once (kMsgChatRemoveKey), whose reply sets the
// line. Fetch Models asks the endpoint for its models (GET <base
// URL>/models, by curl on the window's own runner) with the typed key, or
// else the one in use, and puts them in the model list. OK checks the
// endpoint (HiLo::ValidateChatEndpoint()), shows why it cannot be
// saved in an alert, or sends it with kMsgChatEndpointEdited.
class ChatEndpointWindow : public BWindow {
public:
								ChatEndpointWindow(BMessenger target,
									BMessenger mainWindow, BRect frame,
									const HiLo::ChatEndpoint& endpoint,
									bool isNew, const BString& pendingKey);
									// pendingKey: a key typed for the
									// endpoint before, not stored yet.
	virtual						~ChatEndpointWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_SetFields(
									const HiLo::ChatEndpoint& endpoint);
			bool				_ReadFields(HiLo::ChatEndpoint& endpoint,
									std::string& error) const;
			void				_SetAuth(HiLo::ChatEndpointAuth auth);
			void				_UpdateKeyStatus();
			void				_FetchModels();
			void				_FetchFinished(int32 exitCode);
			void				_EndFetch();
			void				_Save();

			BMessenger			fTarget;
			BMessenger			fMainWindow;
			HiLo::ChatEndpoint fOriginal;
			bool				fIsNew;
			BTextControl*		fNameControl;
			BTextControl*		fUrlControl;
			BPopUpMenu*			fAuthMenu;
			BTextControl*		fHeaderControl;
			BTextControl*		fKeyControl;
			BTextControl*		fVariableControl;
			BStringView*		fKeyStatusView;
			BButton*			fRemoveKeyButton;
			BTextView*			fModelsView;
			BButton*			fFetchButton;
			BStringView*		fFetchStatusView;
			BTextView*			fHeadersView;
			BTextControl*		fQueryControl;
			BTextControl*		fMaxTokensControl;
			BTextControl*		fContextControl;
			BCheckBox*			fCompletionTokensBox;
			HiLo::ChatEndpointAuth fAuth;
			bool				fKeyStored;
									// The key store holds a key for the
									// endpoint's id.
			BString				fPendingKey;
			BuildRunner*		fRunner;
			bool				fFetching;
			HiLo::ChatRequestFiles fFetchFiles;
			std::vector<std::string> fFetchLines;
			int32				fFetchStatus;
};


#endif	// CHAT_ENDPOINT_WINDOW_H
