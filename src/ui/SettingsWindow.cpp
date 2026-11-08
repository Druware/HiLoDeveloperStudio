/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SettingsWindow.h"

#include <Button.h>
#include <CardLayout.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <new>

#include "ChatSettingsView.h"
#include "EditorSettingsView.h"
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
	ApiKeySource keySource, bool environmentKey)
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
SettingsWindow::_SendEditorSettings()
{
	BMessage message(kMsgEditorSettingsChanged);
	if (Settings::AddEditorPreferences(message, fEditorView->Preferences())
			== B_OK) {
		fMainWindow.SendMessage(&message);
	}
}
