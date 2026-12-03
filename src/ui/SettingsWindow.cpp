/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SettingsWindow.h"

#include <Button.h>
#include <CardLayout.h>
#include <Catalog.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <new>

#include "ChatSettingsView.h"
#include "EditorSettingsView.h"
#include "LanguageServerCatalog.h"
#include "Messages.h"
#include "Settings.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SettingsWindow"


enum {
	kMsgSectionSelected		= 'swSc',
	kMsgSettingsOK			= 'swOK',
	kMsgSettingsCancel		= 'swCn'
};


SettingsWindow::SettingsWindow(BMessenger mainWindow, BRect mainFrame,
	const HiLo::EditorPreferences& editor, const HiLo::KeyMap& keyMap,
	const std::vector<KeyCommandLabel>& commands, const char* chatModel,
	const char* chatEndpointId,
	const std::vector<HiLo::ChatEndpoint>& chatEndpoints,
	ApiKeySource keySource, bool environmentKey, const char* languageServers)
	:
	BWindow(BRect(200, 200, 760, 520), B_TRANSLATE("Settings"),
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_ASYNCHRONOUS_CONTROLS),
	fMainWindow(mainWindow)
{
	// In the order of Section.
	fSectionList = new (std::nothrow) BListView("sections");
	fSectionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE("Editor")));
	fSectionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE("Key Bindings")));
	fSectionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE("Chat")));
	fSectionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE("Language Servers")));
	fSectionList->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgSectionSelected));
	BScrollView* sectionScroll = new (std::nothrow) BScrollView(
		"sectionScroll", fSectionList, 0, false, false);
	sectionScroll->SetExplicitMinSize(BSize(
		be_plain_font->StringWidth("M") * 10, B_SIZE_UNSET));
	sectionScroll->SetExplicitMaxSize(BSize(
		be_plain_font->StringWidth("M") * 10, B_SIZE_UNLIMITED));

	fEditorView = new (std::nothrow) EditorSettingsView(editor);
	fKeyBindingsView = new (std::nothrow) KeyBindingsView(keyMap, commands);
	fChatView = new (std::nothrow) ChatSettingsView(mainWindow, chatModel,
		chatEndpointId, chatEndpoints, keySource, environmentKey);

	// In the order of HiLo::LanguageServerChoices().
	const char* serverLabels[] = {
		B_TRANSLATE("C and C++:"),
		B_TRANSLATE("Python:"),
		B_TRANSLATE("JavaScript and TypeScript:"),
		B_TRANSLATE("Swift:")
	};
	const std::vector<HiLo::LanguageServerChoice>& choices
		= HiLo::LanguageServerChoices();
	const std::map<std::string, std::string> serverCommands
		= HiLo::ParseLanguageServerCommands(languageServers);
	BGridView* serverGrid = new (std::nothrow) BGridView("serverGrid");
	for (size_t i = 0; i < choices.size()
			&& i < sizeof(serverLabels) / sizeof(serverLabels[0]); i++) {
		std::map<std::string, std::string>::const_iterator command
			= serverCommands.find(choices[i].key);
		BTextControl* field = new (std::nothrow) BTextControl(
			choices[i].key.c_str(), serverLabels[i],
			command != serverCommands.end() ? command->second.c_str() : "",
			NULL);
		serverGrid->GridLayout()->AddItem(field->CreateLabelLayoutItem(), 0,
			i);
		serverGrid->GridLayout()->AddItem(field->CreateTextViewLayoutItem(),
			1, i);
		fServerFields.push_back(field);
	}
	BGroupView* serversView = new (std::nothrow) BGroupView(B_VERTICAL);
	BLayoutBuilder::Group<>(serversView)
		.Add(new (std::nothrow) BStringView("serverNote",
			B_TRANSLATE("The command that starts each language's server; "
				"empty for the one HiLo finds.")))
		.Add(serverGrid)
		.AddGlue();

	BButton* cancelButton = new (std::nothrow) BButton("cancel",
		B_TRANSLATE("Cancel"), new (std::nothrow) BMessage(kMsgSettingsCancel));
	BButton* okButton = new (std::nothrow) BButton("ok", B_TRANSLATE("OK"),
		new (std::nothrow) BMessage(kMsgSettingsOK));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL)
			.Add(sectionScroll)
			.AddCards()
				.GetLayout(&fCards)
				.Add(fEditorView)
				.Add(fKeyBindingsView)
				.Add(fChatView)
				.Add(serversView)
			.End()
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(okButton)
		.End();

	SetDefaultButton(okButton);
	ShowSection(kEditorSection);
	CenterIn(mainFrame);
}


void
SettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSectionSelected:
		{
			const int32 index = fSectionList->CurrentSelection();
			if (index >= 0)
				ShowSection((Section)index);
			break;
		}

		case kMsgSettingsOK:
			_SendEditorSettings();
			_SendKeyBindings();
			_SendLanguageServers();
			fChatView->Apply();
			fChatView->CloseEditor();
			Quit();
			break;

		case kMsgSettingsCancel:
			fChatView->CloseEditor();
			Quit();
			break;

		case kMsgChatKeyStatus:
			fChatView->MessageReceived(message);
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


bool
SettingsWindow::QuitRequested()
{
	fChatView->CloseEditor();
	return true;
}


// The list's selection message comes back here, and then changes nothing.
void
SettingsWindow::ShowSection(Section section)
{
	if (fSectionList->CurrentSelection() != (int32)section)
		fSectionList->Select(section);
	fCards->SetVisibleItem((int32)section);
	if (section == kChatSection)
		fChatView->MakeKeyFocus();
}


// The main window keeps them when they differ from what it has.
void
SettingsWindow::_SendKeyBindings()
{
	BMessage message(kMsgKeyBindingsChanged);
	message.AddString("bindings",
		HiLo::KeyMapToText(fKeyBindingsView->Map(), false).c_str());
	fMainWindow.SendMessage(&message);
}


void
SettingsWindow::_SendLanguageServers()
{
	std::map<std::string, std::string> commands;
	const std::vector<HiLo::LanguageServerChoice>& choices
		= HiLo::LanguageServerChoices();
	for (size_t i = 0; i < fServerFields.size() && i < choices.size(); i++)
		commands[choices[i].key] = fServerFields[i]->Text();
	BMessage message(kMsgLanguageServerSettingsChanged);
	message.AddString("commands",
		HiLo::LanguageServerCommandsText(commands).c_str());
	fMainWindow.SendMessage(&message);
}


void
SettingsWindow::_SendEditorSettings()
{
	BMessage message(kMsgEditorSettingsChanged);
	if (Settings::AddEditorPreferences(message, fEditorView->Preferences())
			== B_OK) {
		fMainWindow.SendMessage(&message);
	}
}
