/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "App.h"

#include <Alert.h>
#include <Catalog.h>
#include <Entry.h>
#include <Path.h>
#include <new>
#include <stdio.h>
#include <string.h>

#include "MainWindow.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


App::App()
	:
	BApplication(kApplicationSignature),
	fWindowCreated(false),
	fOpenedFiles(false)
{
	status_t status = fSettings.Load();
	if (status != B_OK && status != B_ENTRY_NOT_FOUND) {
		fprintf(stderr, "HaikuCode: could not load settings: %s\n",
			strerror(status));
	}
}


void
App::ReadyToRun()
{
	// Like Xcode, reopen the last project unless the launch opened files.
	BMessage message(kMsgOpenRef);
	BEntry entry(fSettings.LastProject());
	entry_ref ref;
	const bool reopen = !fOpenedFiles && fSettings.LastProject()[0] != '\0'
		&& entry.IsFile() && entry.GetRef(&ref) == B_OK
		&& message.AddRef("refs", &ref) == B_OK;

	if (_ShowWindow() != B_OK) {
		PostMessage(B_QUIT_REQUESTED);
		return;
	}
	if (reopen)
		_PostToWindow(&message);
}


void
App::ArgvReceived(int32 argc, char** argv)
{
	const char* cwd = NULL;
	BMessage* current = CurrentMessage();
	if (current != NULL)
		current->FindString("cwd", &cwd);

	BMessage message(kMsgOpenRef);
	for (int32 i = 1; i < argc; i++) {
		BPath path;
		status_t status;
		if (argv[i][0] == '/' || cwd == NULL)
			status = path.SetTo(argv[i]);
		else
			status = path.SetTo(cwd, argv[i]);

		entry_ref ref;
		if (status == B_OK)
			status = get_ref_for_path(path.Path(), &ref);
		if (status == B_OK)
			status = message.AddRef("refs", &ref);
		if (status != B_OK) {
			fprintf(stderr, "HaikuCode: %s: %s\n", argv[i],
				strerror(status));
		}
	}

	if (message.HasRef("refs"))
		_PostToWindow(&message);
}


void
App::RefsReceived(BMessage* message)
{
	BMessage forward(*message);
	forward.what = kMsgOpenRef;
	_PostToWindow(&forward);
}


void
App::AboutRequested()
{
	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("About HaikuCode"),
		B_TRANSLATE("HaikuCode\n\n"
			"An Xcode-style IDE for Haiku.\n\n"
			"Copyright 2026, HaikuCode contributors.\n"
			"Distributed under the terms of the MIT License."),
		B_TRANSLATE("OK"));
	if (alert == NULL)
		return;

	alert->SetFlags(alert->Flags() | B_CLOSE_ON_ESCAPE);
	alert->Go(NULL);
}


bool
App::QuitRequested()
{
	if (!BApplication::QuitRequested())
		return false;

	status_t status = fSettings.Save();
	if (status != B_OK) {
		fprintf(stderr, "HaikuCode: could not save settings: %s\n",
			strerror(status));
	}
	return true;
}


status_t
App::_ShowWindow()
{
	if (fWindowCreated)
		return B_OK;

	MainWindow* window = new (std::nothrow) MainWindow(&fSettings);
	if (window == NULL) {
		fprintf(stderr, "HaikuCode: could not create the main window\n");
		return B_NO_MEMORY;
	}

	fWindowCreated = true;
	fWindowMessenger = BMessenger(window);
	window->Show();
	return B_OK;
}


// The window may already be gone while the application is quitting, so it is
// only ever addressed through a messenger.
status_t
App::_PostToWindow(BMessage* message)
{
	fOpenedFiles = true;
	status_t status = _ShowWindow();
	if (status == B_OK)
		status = fWindowMessenger.SendMessage(message);
	if (status != B_OK) {
		fprintf(stderr, "HaikuCode: could not open the requested files: %s\n",
			strerror(status));
	}
	return status;
}
