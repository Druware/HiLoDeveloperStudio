/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SchemeEditorWindow.h"

#include <Alert.h>
#include <Button.h>
#include <CardLayout.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageFilter.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <new>
#include <string>
#include <string.h>
#include <vector>

#include "Messages.h"
#include "SchemeEdit.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SchemeEditorWindow"


enum {
	kMsgEditorOK				= 'seOK',
	kMsgEditorCancel			= 'seCn',
	kMsgActionSelected			= 'seAc',
	kMsgConfigurationChosen		= 'seCf',
		// int32 "action" (a SchemeAction), string "name" (empty: same as
		// Build)
	kMsgTargetChosen			= 'seTg'
		// string "name"
};


// Enter and Escape in the one-line fields. The window has no default
// button: Enter in the Arguments and Environment views starts a new line.
static filter_result
FieldKeyFilter(BMessage* message, BHandler** target, BMessageFilter*)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK)
		return B_DISPATCH_MESSAGE;

	uint32 what;
	if (bytes[0] == B_ENTER)
		what = kMsgEditorOK;
	else if (bytes[0] == B_ESCAPE)
		what = kMsgEditorCancel;
	else
		return B_DISPATCH_MESSAGE;

	BLooper* looper = (*target)->Looper();
	if (looper != NULL)
		looper->PostMessage(what);
	return B_SKIP_MESSAGE;
}


static BStringView*
NoteView(const char* name, const char* text)
{
	BStringView* view = new (std::nothrow) BStringView(name, text);
	if (view != NULL) {
		BFont font;
		view->GetFont(&font);
		font.SetSize(font.Size() * 0.9f);
		view->SetFont(&font, B_FONT_SIZE);
	}
	return view;
}


static BTextView*
ListTextView(const char* name, const std::string& text)
{
	BTextView* view = new (std::nothrow) BTextView(name);
	if (view != NULL) {
		view->SetText(text.c_str());
		view->SetWordWrap(false);
		view->SetExplicitMinSize(BSize(320, 60));
	}
	return view;
}


// The name in the marked item's message.
static std::string
MarkedName(BPopUpMenu* menu)
{
	BMenuItem* item = menu->FindMarked();
	if (item == NULL || item->Message() == NULL)
		return std::string();
	return item->Message()->GetString("name", "");
}


static void
MarkItemNamed(BPopUpMenu* menu, const char* name)
{
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		if (item->Message() != NULL
			&& strcmp(item->Message()->GetString("name", ""), name) == 0) {
			item->SetMarked(true);
			return;
		}
	}
}


SchemeEditorWindow::SchemeEditorWindow(BMessenger mainWindow,
	BRect mainFrame, const HaikuCode::Project& project,
	const HaikuCode::Scheme& scheme, const char* originalName, bool stored)
	:
	BWindow(BRect(200, 200, 760, 600),
		originalName[0] != '\0'
			? B_TRANSLATE("Edit Scheme") : B_TRANSLATE("New Scheme"),
		B_TITLED_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS | B_ASYNCHRONOUS_CONTROLS),
	fMainWindow(mainWindow),
	fProject(project),
	fOriginalName(originalName)
{
	fNameControl = new (std::nothrow) BTextControl("name",
		B_TRANSLATE("Name:"), scheme.name.c_str(), NULL);
	fNameControl->TextView()->AddFilter(new (std::nothrow) BMessageFilter(
		B_KEY_DOWN, &FieldKeyFilter));

	fTargetMenu = new (std::nothrow) BPopUpMenu("target");
	for (const HaikuCode::Target& target : project.targets) {
		BMessage* message = new (std::nothrow) BMessage(kMsgTargetChosen);
		if (message != NULL)
			message->AddString("name", target.name.c_str());
		fTargetMenu->AddItem(new (std::nothrow) BMenuItem(target.name.c_str(),
			message));
	}
	MarkItemNamed(fTargetMenu, scheme.targetName.c_str());
	BMenuField* targetField = new (std::nothrow) BMenuField("target",
		B_TRANSLATE("Target:"), fTargetMenu);

	// A default scheme is listed but not stored yet; the note is hidden
	// for the others, so that it takes no room.
	BStringView* defaultNote = NoteView("defaultNote", B_TRANSLATE("This "
		"scheme is made automatically for its target; OK saves it to the "
		"project file."));
	if (stored || fOriginalName.IsEmpty())
		defaultNote->Hide();

	fActionList = new (std::nothrow) BListView("actions");
	fActionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE_COMMENT("Build", "Scheme action")));
	fActionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE_COMMENT("Run", "Scheme action")));
	fActionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE_COMMENT("Debug", "Scheme action")));
	fActionList->AddItem(new (std::nothrow) BStringItem(
		B_TRANSLATE_COMMENT("Test", "Scheme action")));
	fActionList->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgActionSelected));
	BScrollView* actionScroll = new (std::nothrow) BScrollView(
		"actionScroll", fActionList, 0, false, false);
	actionScroll->SetExplicitMinSize(BSize(110, B_SIZE_UNSET));
	actionScroll->SetExplicitMaxSize(BSize(130, B_SIZE_UNLIMITED));

	fArgumentsView = ListTextView("arguments",
		HaikuCode::ArgumentsToText(scheme.arguments));
	fEnvironmentView = ListTextView("environment",
		HaikuCode::EnvironmentToText(scheme.environment));
	fWorkingDirectoryControl = new (std::nothrow) BTextControl(
		"workingDirectory", B_TRANSLATE("Working directory:"),
		scheme.workingDirectory.c_str(), NULL);
	fWorkingDirectoryControl->TextView()->AddFilter(
		new (std::nothrow) BMessageFilter(B_KEY_DOWN, &FieldKeyFilter));

	BGroupView* buildCard = new (std::nothrow) BGroupView("buildCard",
		B_VERTICAL);
	BLayoutBuilder::Group<>(buildCard)
		.Add(_ConfigurationField("buildConfiguration",
			(int32)HaikuCode::SchemeAction::Build, false,
			scheme.configurationName))
		.Add(NoteView("buildNote",
			B_TRANSLATE("Build and Clean use this configuration.")))
		.AddGlue();

	BGroupView* runCard = new (std::nothrow) BGroupView("runCard",
		B_VERTICAL);
	BLayoutBuilder::Group<>(runCard)
		.Add(_ConfigurationField("runConfiguration",
			(int32)HaikuCode::SchemeAction::Run, true,
			scheme.runConfigurationName))
		.Add(new (std::nothrow) BStringView("argumentsLabel",
			B_TRANSLATE("Arguments, one per line:")))
		.Add(new (std::nothrow) BScrollView("argumentsScroll",
			fArgumentsView, 0, false, true))
		.Add(new (std::nothrow) BStringView("environmentLabel",
			B_TRANSLATE("Environment, one NAME=value per line:")))
		.Add(new (std::nothrow) BScrollView("environmentScroll",
			fEnvironmentView, 0, false, true))
		.Add(fWorkingDirectoryControl)
		.Add(NoteView("workingDirectoryNote", B_TRANSLATE("Empty for the "
			"project directory; a relative path starts there.")));

	BGroupView* debugCard = new (std::nothrow) BGroupView("debugCard",
		B_VERTICAL);
	BLayoutBuilder::Group<>(debugCard)
		.Add(_ConfigurationField("debugConfiguration",
			(int32)HaikuCode::SchemeAction::Debug, true,
			scheme.debugConfigurationName))
		.Add(NoteView("debugNote", B_TRANSLATE("Debug uses the arguments, "
			"environment and working directory of Run.")))
		.AddGlue();

	BGroupView* testCard = new (std::nothrow) BGroupView("testCard",
		B_VERTICAL);
	BLayoutBuilder::Group<>(testCard)
		.Add(_ConfigurationField("testConfiguration",
			(int32)HaikuCode::SchemeAction::Test, true,
			scheme.testConfigurationName))
		.Add(NoteView("testNote", B_TRANSLATE("Product > Test builds every "
			"unit-test target with this configuration.")))
		.AddGlue();

	fCards = new (std::nothrow) BCardLayout();
	BView* cardView = new (std::nothrow) BView("cards", 0, fCards);
	fCards->AddView(buildCard);
	fCards->AddView(runCard);
	fCards->AddView(debugCard);
	fCards->AddView(testCard);

	BButton* cancelButton = new (std::nothrow) BButton("cancel",
		B_TRANSLATE("Cancel"), new (std::nothrow) BMessage(kMsgEditorCancel));
	BButton* okButton = new (std::nothrow) BButton("ok", B_TRANSLATE("OK"),
		new (std::nothrow) BMessage(kMsgEditorOK));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGrid()
			.AddTextControl(fNameControl, 0, 0)
			.AddMenuField(targetField, 0, 1)
			.SetColumnWeight(1, 1.0f)
		.End()
		.Add(defaultNote)
		.AddGroup(B_HORIZONTAL)
			.Add(actionScroll)
			.Add(cardView)
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(okButton)
		.End();

	// Run first, as Xcode opens on it.
	fActionList->Select((int32)HaikuCode::SchemeAction::Run);
	fCards->SetVisibleItem((int32)HaikuCode::SchemeAction::Run);
	CenterIn(mainFrame);
	fNameControl->MakeFocus(true);
}


void
SchemeEditorWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgActionSelected:
		{
			const int32 index = fActionList->CurrentSelection();
			if (index >= 0 && index < kActionCount)
				fCards->SetVisibleItem(index);
			break;
		}

		case kMsgConfigurationChosen:
			// Marked again here as well, so that a scripted message shows in
			// the pop-up like a chosen item.
			_MarkConfiguration(message->GetInt32("action", -1),
				message->GetString("name", ""));
			break;

		case kMsgTargetChosen:
			_MarkTarget(message->GetString("name", ""));
			break;

		case kMsgEditorOK:
			_Save();
			break;

		case kMsgEditorCancel:
			Quit();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
SchemeEditorWindow::AddScheme(BMessage& message,
	const HaikuCode::Scheme& scheme)
{
	message.AddString("name", scheme.name.c_str());
	message.AddString("target", scheme.targetName.c_str());
	message.AddString("configuration", scheme.configurationName.c_str());
	message.AddString("run_configuration",
		scheme.runConfigurationName.c_str());
	message.AddString("debug_configuration",
		scheme.debugConfigurationName.c_str());
	message.AddString("test_configuration",
		scheme.testConfigurationName.c_str());
	for (const std::string& argument : scheme.arguments)
		message.AddString("argument", argument.c_str());
	for (const HaikuCode::EnvironmentVariable& variable : scheme.environment) {
		message.AddString("environment_name", variable.name.c_str());
		message.AddString("environment_value", variable.value.c_str());
	}
	message.AddString("working_directory", scheme.workingDirectory.c_str());
}


void
SchemeEditorWindow::FindScheme(const BMessage& message,
	HaikuCode::Scheme& scheme)
{
	scheme = HaikuCode::Scheme();
	scheme.name = message.GetString("name", "");
	scheme.targetName = message.GetString("target", "");
	scheme.configurationName = message.GetString("configuration", "");
	scheme.runConfigurationName = message.GetString("run_configuration", "");
	scheme.debugConfigurationName
		= message.GetString("debug_configuration", "");
	scheme.testConfigurationName
		= message.GetString("test_configuration", "");
	const char* text;
	for (int32 i = 0; message.FindString("argument", i, &text) == B_OK; i++)
		scheme.arguments.push_back(text);
	const char* value;
	for (int32 i = 0; message.FindString("environment_name", i, &text) == B_OK
			&& message.FindString("environment_value", i, &value) == B_OK;
			i++) {
		scheme.environment.push_back({ text, value });
	}
	scheme.workingDirectory = message.GetString("working_directory", "");
}


// A Configuration pop-up; the optional ones start with "Same as Build",
// which stands for an empty name.
BView*
SchemeEditorWindow::_ConfigurationField(const char* name, int32 action,
	bool sameAsBuild, const std::string& selected)
{
	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu(name);
	fConfigurationMenus[action] = menu;

	std::vector<std::string> names;
	if (sameAsBuild)
		names.push_back(std::string());
	for (const HaikuCode::Configuration& configuration
			: fProject.configurations) {
		names.push_back(configuration.name);
	}
	for (const std::string& configurationName : names) {
		BMessage* message = new (std::nothrow) BMessage(
			kMsgConfigurationChosen);
		if (message != NULL) {
			message->AddInt32("action", action);
			message->AddString("name", configurationName.c_str());
		}
		const char* label = configurationName.empty()
			? B_TRANSLATE("Same as Build") : configurationName.c_str();
		menu->AddItem(new (std::nothrow) BMenuItem(label, message));
	}
	MarkItemNamed(menu, selected.c_str());

	return new (std::nothrow) BMenuField(name, B_TRANSLATE("Configuration:"),
		menu);
}


void
SchemeEditorWindow::_MarkConfiguration(int32 action, const char* name)
{
	if (action >= 0 && action < kActionCount)
		MarkItemNamed(fConfigurationMenus[action], name);
}


void
SchemeEditorWindow::_MarkTarget(const char* name)
{
	MarkItemNamed(fTargetMenu, name);
}


void
SchemeEditorWindow::_Save()
{
	HaikuCode::Scheme scheme;
	scheme.name = fNameControl->Text();
	scheme.targetName = MarkedName(fTargetMenu);
	scheme.configurationName = MarkedName(
		fConfigurationMenus[(int32)HaikuCode::SchemeAction::Build]);
	scheme.runConfigurationName = MarkedName(
		fConfigurationMenus[(int32)HaikuCode::SchemeAction::Run]);
	scheme.debugConfigurationName = MarkedName(
		fConfigurationMenus[(int32)HaikuCode::SchemeAction::Debug]);
	scheme.testConfigurationName = MarkedName(
		fConfigurationMenus[(int32)HaikuCode::SchemeAction::Test]);
	scheme.arguments = HaikuCode::ArgumentsFromText(fArgumentsView->Text());
	scheme.workingDirectory = fWorkingDirectoryControl->Text();

	std::string error;
	BString text;
	if (!HaikuCode::EnvironmentFromText(fEnvironmentView->Text(),
			scheme.environment, error)) {
		text = B_TRANSLATE("The environment cannot be read: %error%");
	} else if (!HaikuCode::ValidateScheme(fProject, scheme,
			fOriginalName.String(), error)) {
		text = B_TRANSLATE("The scheme cannot be saved: %error%");
	}
	if (!text.IsEmpty()) {
		text.ReplaceFirst("%error%", error.c_str());
		BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("Scheme"),
			text.String(), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT);
		if (alert != NULL)
			alert->Go(NULL);
		return;
	}

	BMessage save(kMsgSaveScheme);
	save.AddString("original", fOriginalName.String());
	AddScheme(save, scheme);
	if (fMainWindow.SendMessage(&save) == B_OK)
		Quit();
}
