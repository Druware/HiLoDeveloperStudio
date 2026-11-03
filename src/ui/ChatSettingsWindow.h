/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SETTINGS_WINDOW_H
#define CHAT_SETTINGS_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "ApiKeyStore.h"


class BButton;
class BPopUpMenu;
class BStringView;
class BTextControl;


// View > Chat Settings...: the model of new conversations and the API key.
// The key is never shown: the field starts empty and hides what is typed,
// and a line says where the key in use comes from. OK sends
// kMsgChatSettingsChanged to the main window, with the key only when one
// was typed; Remove Key sends kMsgChatRemoveKey and is disabled until the
// main window says what the key store holds afterwards (kMsgChatKeyStatus),
// which sets the line and the button, as the key store may refuse.
class ChatSettingsWindow : public BWindow {
public:
								ChatSettingsWindow(BMessenger mainWindow,
									BRect mainFrame, const char* model,
									ApiKeySource source,
									bool environmentKey);
									// environmentKey: ANTHROPIC_API_KEY is
									// set, which is used once no key is
									// stored.

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_UpdateKeyStatus();
			void				_SendSettings();

			BMessenger			fMainWindow;
			BPopUpMenu*			fModelMenu;
			BTextControl*		fKeyControl;
			BStringView*		fKeyStatusView;
			BButton*			fRemoveButton;
			ApiKeySource		fSource;
			bool				fEnvironmentKey;
};


#endif	// CHAT_SETTINGS_WINDOW_H
