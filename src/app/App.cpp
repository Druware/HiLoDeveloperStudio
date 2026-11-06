/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "App.h"

#include <Alert.h>
#include <AppFileInfo.h>
#include <Catalog.h>
#include <Entry.h>
#include <File.h>
#include <Message.h>
#include <MimeType.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "MainWindow.h"
#include "Messages.h"
#include "ProjectFile.h"
#include "Version.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


static_assert(B_DEVELOPMENT_VERSION == 0 && B_FINAL_VERSION == 5,
	"HiLo::VersionVariety follows info_variety");


// The version in the app_version resource of the running executable, for
// display, or an empty string when it cannot be read.
static BString
ResourceVersion()
{
	app_info info;
	if (be_app->GetAppInfo(&info) != B_OK)
		return BString();

	BFile file(&info.ref, B_READ_ONLY);
	if (file.InitCheck() != B_OK)
		return BString();

	BAppFileInfo appInfo(&file);
	if (appInfo.InitCheck() != B_OK)
		return BString();
	appInfo.SetInfoLocation(B_USE_RESOURCES);

	version_info versionInfo;
	if (appInfo.GetVersionInfo(&versionInfo, B_APP_VERSION_KIND) != B_OK)
		return BString();

	HiLo::Version version = HiLo::VersionFromParts(
		(int)versionInfo.major, (int)versionInfo.middle,
		(int)versionInfo.minor, (int)versionInfo.variety,
		(int)versionInfo.internal);
	return BString(HiLo::DisplayVersion(version).c_str());
}


static void
ReportTypeError(const char* what, status_t status)
{
	if (status != B_OK) {
		fprintf(stderr, "HiLo: project file type %s: could not %s: "
			"%s\n", HiLo::kProjectFileMimeType, what, strerror(status));
	}
}


// Installs the project file type, or completes it: the registrar installs
// the types of the file_types resource itself when it enters HiLo into
// the MIME database (with HiLo as their preferred application), but
// without a description, an extension or a sniffer rule. Only what is
// missing is set, as the registrar does for the application's own entry, so
// that what the user changed in FileTypes stays. No icon is set on the type:
// Tracker shows the type's own icon when it has one (one the user chose) and
// otherwise the one its preferred application supplies for it, HiLo's
// (see UpdateProjectFileIcon()).
static void
CompleteProjectFileType()
{
	BMimeType type(HiLo::kProjectFileMimeType);
	if (type.InitCheck() != B_OK)
		return;

	status_t status;
	if (!type.IsInstalled()) {
		status = type.Install();
		if (status != B_OK) {
			ReportTypeError("install it", status);
			return;
		}
	}

	char text[B_MIME_TYPE_LENGTH];
	if (type.GetShortDescription(text) != B_OK) {
		ReportTypeError("set its short description",
			type.SetShortDescription(
				B_TRANSLATE("HiLo Developer Studio project")));
	}
	if (type.GetLongDescription(text) != B_OK) {
		ReportTypeError("set its long description",
			type.SetLongDescription(
				B_TRANSLATE("HiLo Developer Studio project file")));
	}

	BMessage extensions;
	if (type.GetFileExtensions(&extensions) != B_OK
		|| !extensions.HasString("extensions")) {
		extensions.MakeEmpty();
		status = extensions.AddString("extensions",
			HiLo::kProjectFileExtension);
		if (status == B_OK) {
			status = extensions.AddString("extensions",
				HiLo::kLegacyProjectFileExtension);
		}
		if (status == B_OK)
			status = type.SetFileExtensions(&extensions);
		ReportTypeError("set its extension", status);
	}

	BString rule;
	if (type.GetSnifferRule(&rule) != B_OK || rule.IsEmpty()) {
		ReportTypeError("set its sniffer rule",
			type.SetSnifferRule(HiLo::kProjectFileSnifferRule));
	}

	if (type.GetPreferredApp(text) != B_OK) {
		ReportTypeError("set its preferred application",
			type.SetPreferredApp(kApplicationSignature));
	}
}


// Makes HiLo the preferred application of the project file type of
// HaikuCode, HiLo's earlier name, while HaikuCode still is, so that the
// .hcproj files typed with it open in HiLo. A type the user gave another
// preferred application keeps it.
static void
AdoptLegacyProjectFileType()
{
	BMimeType type(HiLo::kLegacyProjectFileMimeType);
	char preferred[B_MIME_TYPE_LENGTH];
	if (type.InitCheck() != B_OK || !type.IsInstalled()
		|| type.GetPreferredApp(preferred) != B_OK
		|| strcasecmp(preferred, kLegacyApplicationSignature) != 0) {
		return;
	}

	status_t status = type.SetPreferredApp(kApplicationSignature);
	if (status != B_OK) {
		fprintf(stderr, "HiLo: project file type %s: could not set its "
			"preferred application: %s\n", HiLo::kLegacyProjectFileMimeType,
			strerror(status));
	}
}


// Gives HiLo's entry in the MIME database the project file icon from
// this executable's resources, unless it has it already. The registrar
// copies the icons of the file_types resource there too, but only when it
// first enters the application into the database, so an icon that a later
// version changes would not reach Tracker.
static void
UpdateProjectFileIcon()
{
	app_info info;
	if (be_app->GetAppInfo(&info) != B_OK)
		return;

	BFile file(&info.ref, B_READ_ONLY);
	BAppFileInfo appInfo(&file);
	if (appInfo.InitCheck() != B_OK)
		return;
	appInfo.SetInfoLocation(B_USE_RESOURCES);

	uint8* icon = NULL;
	size_t iconSize = 0;
	status_t status = appInfo.GetIconForType(HiLo::kProjectFileMimeType,
		&icon, &iconSize);
	if (status != B_OK) {
		ReportTypeError("read its icon from the resources", status);
		return;
	}

	BMimeType application(kApplicationSignature);
	uint8* current = NULL;
	size_t currentSize = 0;
	bool upToDate = application.GetIconForType(
			HiLo::kProjectFileMimeType, &current, &currentSize) == B_OK
		&& currentSize == iconSize && memcmp(current, icon, iconSize) == 0;
	// BMimeType allocates with new[], BAppFileInfo with malloc().
	delete[] current;

	if (!upToDate) {
		ReportTypeError("set HiLo's icon for it",
			application.SetIconForType(HiLo::kProjectFileMimeType, icon,
				iconSize));
	}
	free(icon);
}


App::App()
	:
	BApplication(kApplicationSignature),
	fWindowCreated(false),
	fOpenedFiles(false)
{
	status_t status = fSettings.Load();
	if (status != B_OK && status != B_ENTRY_NOT_FOUND) {
		fprintf(stderr, "HiLo: could not load settings: %s\n",
			strerror(status));
	}

	// Here rather than in ReadyToRun(): the files of the launch arrive
	// before ReadyToRun(), and opening a project file sets its type when
	// the type is installed.
	CompleteProjectFileType();
	AdoptLegacyProjectFileType();
	UpdateProjectFileIcon();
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
			fprintf(stderr, "HiLo: %s: %s\n", argv[i],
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
	BString text(B_TRANSLATE("HiLo Developer Studio. Ideas to "
		"Applications.\n\n"
		"%version%\n\n"
		"Copyright 2026, HiLo Developer Studio contributors.\n"
		"HiLo Developer Studio's own code is distributed under the terms of "
		"the MIT License. The Markdown preview includes code from Markedly, "
		"which is under its own licence (MIT or commercial); the binaries Druware "
		"Software Designs distributes include it under the commercial "
		"licence. See docs/licensing.md."));
	const BString version = ResourceVersion();
	if (version.IsEmpty())
		text.ReplaceFirst("%version%\n\n", "");
	text.ReplaceAll("%version%", version.String());

	BAlert* alert = new (std::nothrow) BAlert(B_TRANSLATE("About HiLo"),
		text.String(), B_TRANSLATE("OK"));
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
		fprintf(stderr, "HiLo: could not save settings: %s\n",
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
		fprintf(stderr, "HiLo: could not create the main window\n");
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
		fprintf(stderr, "HiLo: could not open the requested files: %s\n",
			strerror(status));
	}
	return status;
}
