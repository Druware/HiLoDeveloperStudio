/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NewProjectWindow.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <Entry.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Path.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <TextControl.h>
#include <new>
#include <string.h>
#include <string>

#include "Messages.h"
#include "ProjectTemplates.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NewProjectWindow"


enum {
	kMsgTemplateSelected	= 'npTm',
	kMsgNameChanged			= 'npNm',
	kMsgFieldChanged		= 'npFd',
	kMsgChooseLocation		= 'npCh',
	kMsgLocationChosen		= 'npLc',
	kMsgCreate				= 'npCr',
	kMsgCancel				= 'npCn'
};

// In list order.
static const HaikuCode::TemplateKind kTemplateKinds[] = {
	HaikuCode::TemplateKind::Application,
	HaikuCode::TemplateKind::CommandLineTool,
	HaikuCode::TemplateKind::SharedLibrary,
	HaikuCode::TemplateKind::StaticLibrary
};

static const int32 kTemplateCount
	= sizeof(kTemplateKinds) / sizeof(kTemplateKinds[0]);


// The template's name in the user's language.
static const char*
TemplateLabel(HaikuCode::TemplateKind kind)
{
	switch (kind) {
		case HaikuCode::TemplateKind::Application:
			return B_TRANSLATE("Haiku Application");
		case HaikuCode::TemplateKind::CommandLineTool:
			return B_TRANSLATE("Command-Line Tool");
		case HaikuCode::TemplateKind::SharedLibrary:
			return B_TRANSLATE("Shared Library");
		case HaikuCode::TemplateKind::StaticLibrary:
			return B_TRANSLATE("Static Library");
	}
	return HaikuCode::TemplateKindName(kind);
}


NewProjectWindow::NewProjectWindow(BMessenger mainWindow)
	:
	BWindow(BRect(150, 150, 650, 500), B_TRANSLATE("New Project"),
		B_TITLED_WINDOW, B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS
			| B_NOT_ZOOMABLE),
	fMainWindow(mainWindow),
	fLocationPanel(NULL)
{
	fTemplateList = new (std::nothrow) BListView("templates");
	for (int32 i = 0; i < kTemplateCount; i++) {
		fTemplateList->AddItem(new (std::nothrow) BStringItem(
			TemplateLabel(kTemplateKinds[i])));
	}
	fTemplateList->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgTemplateSelected));
	fTemplateList->SetExplicitMinSize(BSize(200, 80));
	BScrollView* templateScroll = new (std::nothrow) BScrollView(
		"templateScroll", fTemplateList, 0, false, true);

	fNameControl = new (std::nothrow) BTextControl("name",
		B_TRANSLATE("Name:"), "", NULL);
	fNameControl->SetModificationMessage(
		new (std::nothrow) BMessage(kMsgNameChanged));
	fSignatureControl = new (std::nothrow) BTextControl("signature",
		B_TRANSLATE("Signature:"), "", NULL);

	BPath home;
	if (find_directory(B_USER_DIRECTORY, &home) != B_OK)
		home.SetTo("/boot/home");
	fLocationControl = new (std::nothrow) BTextControl("location",
		B_TRANSLATE("Location:"), home.Path(), NULL);
	fLocationControl->SetModificationMessage(
		new (std::nothrow) BMessage(kMsgFieldChanged));
	BButton* chooseButton = new (std::nothrow) BButton("choose",
		B_TRANSLATE("Choose" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgChooseLocation));

	BButton* cancelButton = new (std::nothrow) BButton("cancel",
		B_TRANSLATE("Cancel"), new (std::nothrow) BMessage(kMsgCancel));
	fCreateButton = new (std::nothrow) BButton("create",
		B_TRANSLATE("Create"), new (std::nothrow) BMessage(kMsgCreate));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(templateScroll)
		.AddGrid()
			.AddTextControl(fNameControl, 0, 0)
			.AddTextControl(fSignatureControl, 0, 1)
			.AddTextControl(fLocationControl, 0, 2)
			.Add(chooseButton, 2, 2)
			.SetColumnWeight(1, 1.0f)
		.End()
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(fCreateButton)
		.End();

	SetDefaultButton(fCreateButton);
	fTemplateList->Select(0);
	_TemplateChanged();
	_UpdateCreateButton();
	CenterOnScreen();
	fNameControl->MakeFocus(true);
}


NewProjectWindow::~NewProjectWindow()
{
	delete fLocationPanel;
}


void
NewProjectWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTemplateSelected:
			_TemplateChanged();
			_UpdateCreateButton();
			break;

		case kMsgNameChanged:
			_NameChanged();
			_UpdateCreateButton();
			break;

		case kMsgFieldChanged:
			_UpdateCreateButton();
			break;

		case kMsgChooseLocation:
			_ChooseLocation();
			break;

		case kMsgLocationChosen:
		{
			entry_ref ref;
			BPath path;
			if (message->FindRef("refs", &ref) == B_OK
				&& path.SetTo(&ref) == B_OK) {
				fLocationControl->SetText(path.Path());
			}
			break;
		}

		case kMsgCreate:
			_Create();
			break;

		case kMsgCancel:
			Quit();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


// Only applications have a signature.
void
NewProjectWindow::_TemplateChanged()
{
	fSignatureControl->SetEnabled(fTemplateList->CurrentSelection() == 0);
}


// The signature follows the name until the user edits it: it is updated
// only while it still holds the value this window last put there.
void
NewProjectWindow::_NameChanged()
{
	if (strcmp(fSignatureControl->Text(), fAutomaticSignature.String())
			!= 0) {
		return;
	}

	fAutomaticSignature = "application/x-vnd.";
	fAutomaticSignature << fNameControl->Text();
	fSignatureControl->SetText(fAutomaticSignature.String());
}


void
NewProjectWindow::_UpdateCreateButton()
{
	fCreateButton->SetEnabled(fNameControl->Text()[0] != '\0'
		&& fLocationControl->Text()[0] != '\0'
		&& fTemplateList->CurrentSelection() >= 0);
}


void
NewProjectWindow::_ChooseLocation()
{
	if (fLocationPanel == NULL) {
		BMessenger target(this);
		BMessage message(kMsgLocationChosen);
		fLocationPanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL,
			&target, NULL, B_DIRECTORY_NODE, false, &message);
		if (fLocationPanel == NULL)
			return;
		BWindow* window = fLocationPanel->Window();
		if (window != NULL && window->Lock()) {
			window->SetTitle(B_TRANSLATE("Choose Project Location"));
			window->Unlock();
		}
	}
	fLocationPanel->SetPanelDirectory(fLocationControl->Text());
	fLocationPanel->Show();
}


void
NewProjectWindow::_Create()
{
	const int32 selection = fTemplateList->CurrentSelection();
	if (selection < 0 || selection >= kTemplateCount)
		return;

	const HaikuCode::TemplateKind kind = kTemplateKinds[selection];
	HaikuCode::TemplateOptions options;
	options.name = fNameControl->Text();
	options.directory = fLocationControl->Text();
	if (kind == HaikuCode::TemplateKind::Application)
		options.signature = fSignatureControl->Text();

	std::string projectFilePath;
	std::string error;
	entry_ref ref;
	status_t status = B_OK;
	if (!HaikuCode::CreateProjectFromTemplate(kind, options, projectFilePath,
			error)) {
		status = B_ERROR;
	} else {
		status = get_ref_for_path(projectFilePath.c_str(), &ref);
		if (status != B_OK)
			error = strerror(status);
	}

	if (status != B_OK) {
		BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("New Project"),
			error.c_str(), B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT);
		if (alert != NULL)
			alert->Go(NULL);
		return;
	}

	BMessage open(kMsgOpenRef);
	open.AddRef("refs", &ref);
	fMainWindow.SendMessage(&open);
	Quit();
}
