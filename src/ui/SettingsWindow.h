/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_WINDOW_H
#define SETTINGS_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <vector>

#include "ApiKeyStore.h"
#include "ChatEndpoint.h"
#include "EditorPreferences.h"
#include "KeyBindingsView.h"


class BCardLayout;
class BListView;
class BTextControl;
class ChatSettingsView;
class EditorSettingsView;


// View > Settings...: the application's settings in sections, listed on the
// left, one shown at a time on the right. OK applies every section, Cancel
// none: the Editor section sends kMsgEditorSettingsChanged to the main
// window, the Key Bindings section kMsgKeyBindingsChanged, the Chat section
// kMsgChatSettingsChanged (ChatSettingsView), the Language Servers section
// kMsgLanguageServerSettingsChanged: a command per language of
// HiLo::LanguageServerChoices(), empty for the known servers. The main
// window's
// kMsgChatKeyStatus goes to the Chat section.
class SettingsWindow : public BWindow {
public:
			enum Section {
				kEditorSection = 0,
				kKeyBindingsSection,
				kChatSection,
				kLanguageServersSection
			};

								SettingsWindow(BMessenger mainWindow,
									BRect mainFrame,
									const HiLo::EditorPreferences& editor,
									const HiLo::KeyMap& keyMap,
									const std::vector<KeyCommandLabel>&
										commands,
									const char* chatModel,
									const char* chatEndpointId,
									const std::vector<HiLo::ChatEndpoint>&
										chatEndpoints,
									ApiKeySource keySource,
									bool environmentKey,
									const char* languageServers);
									// commands: the menus' bindable
									// commands, in their order. The chat
									// arguments as for ChatSettingsView.
									// languageServers: the chosen
									// commands as Settings keeps them.

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

			void				ShowSection(Section section);

private:
			void				_SendEditorSettings();
			void				_SendKeyBindings();
			void				_SendLanguageServers();

			BMessenger			fMainWindow;
			BListView*			fSectionList;
			BCardLayout*		fCards;
			EditorSettingsView*	fEditorView;
			KeyBindingsView*	fKeyBindingsView;
			ChatSettingsView*	fChatView;
			std::vector<BTextControl*> fServerFields;
				// In the order of HiLo::LanguageServerChoices().
};


#endif	// SETTINGS_WINDOW_H
