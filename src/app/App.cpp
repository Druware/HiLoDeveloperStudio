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
#include <algorithm>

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


// Whether path names a file inside directory; never for an empty one.
static bool
IsInsideDirectory(const char* path, const BString& directory)
{
	if (directory.IsEmpty())
		return false;

	BString prefix(directory);
	if (!prefix.EndsWith("/"))
		prefix << '/';
	return strncmp(path, prefix.String(), prefix.Length()) == 0;
}


App::App()
	:
	BApplication(kApplicationSignature),
	fNextWindowOrder(0),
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
	// Like Xcode, reopen the projects that were open at the last quit,
	// each in its own window, unless the launch opened files. The most
	// recently active one opens last and so ends up in front.
	if (!fOpenedFiles) {
		BMessage message(kMsgOpenRef);
		const std::vector<std::string> projects = fSettings.OpenProjects();
		for (const std::string& path : projects) {
			BEntry entry(path.c_str());
			entry_ref ref;
			if (entry.IsFile() && entry.GetRef(&ref) == B_OK)
				message.AddRef("refs", &ref);
		}
		_OpenRefs(&message, BMessenger());
	}

	if (fWindows.empty() && _NewWindow() == NULL)
		PostMessage(B_QUIT_REQUESTED);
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

	_OpenRefs(&message, BMessenger());
}


// From Tracker and the like, and from a window that was asked to open a
// project file (messenger "window").
void
App::RefsReceived(BMessage* message)
{
	BMessenger requester;
	message->FindMessenger("window", &requester);
	_OpenRefs(message, requester);
}


void
App::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgWindowProjectChanged:
		{
			BMessenger messenger;
			if (message->FindMessenger("window", &messenger) != B_OK)
				break;
			WindowEntry* window = _FindWindow(messenger);
			if (window != NULL) {
				window->projectPath = message->GetString("path", "");
				window->projectDirectory
					= message->GetString("directory", "");
				window->title = message->GetString("title",
					window->title.String());
				_SendWindowList();
			}
			break;
		}

		case kMsgWindowActivated:
		{
			BMessenger messenger;
			if (message->FindMessenger("window", &messenger) != B_OK)
				break;
			for (size_t i = 1; i < fWindows.size(); i++) {
				if (fWindows[i].messenger == messenger) {
					const WindowEntry window = fWindows[i];
					fWindows.erase(fWindows.begin() + i);
					fWindows.insert(fWindows.begin(), window);
					break;
				}
			}
			break;
		}

		case kMsgWindowClosed:
			_WindowClosed(message);
			break;

		case kMsgChatSettingsApplied:
		case kMsgEditorSettingsApplied:
		case kMsgKeyBindingsApplied:
		{
			BMessenger sender;
			message->FindMessenger("window", &sender);
			for (const WindowEntry& window : fWindows) {
				if (window.messenger != sender)
					window.messenger.SendMessage(message);
			}
			break;
		}

		default:
			BApplication::MessageReceived(message);
			break;
	}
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
	// Taken before the windows close. Without windows the last one has
	// closed by itself and set them already (_WindowClosed()).
	const bool hadWindows = !fWindows.empty();
	const std::vector<std::string> projects = _OpenProjects();
	if (!BApplication::QuitRequested())
		return false;

	if (hadWindows)
		fSettings.SetOpenProjects(projects);
	status_t status = fSettings.Save();
	if (status != B_OK) {
		fprintf(stderr, "HiLo: could not save settings: %s\n",
			strerror(status));
	}
	return true;
}


// A new window comes in front of the others, offset from the saved frame
// by the number of windows open.
App::WindowEntry*
App::_NewWindow()
{
	MainWindow* window = new (std::nothrow) MainWindow(&fSettings,
		(int32)fWindows.size());
	if (window == NULL) {
		fprintf(stderr, "HiLo: could not create a project window\n");
		return NULL;
	}

	WindowEntry entry;
	entry.messenger = BMessenger(window);
	entry.title = window->Title();
	entry.order = fNextWindowOrder++;
	fWindows.insert(fWindows.begin(), entry);
	window->Show();
	_SendWindowList();
	return &fWindows.front();
}


App::WindowEntry*
App::_FindWindow(const BMessenger& messenger)
{
	for (WindowEntry& window : fWindows) {
		if (window.messenger == messenger)
			return &window;
	}
	return NULL;
}


// The windows may already be gone while the application is quitting, so
// they are only ever addressed through messengers. requester is the window
// that asked for the files, or invalid for files from elsewhere.
void
App::_OpenRefs(const BMessage* message, const BMessenger& requester)
{
	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
		fOpenedFiles = true;
		BPath path(&ref);
		status_t status = path.InitCheck();
		BMessenger window;
		if (status == B_OK) {
			window = HiLo::IsProjectFileName(path.Path())
				? _WindowForProject(path.Path(), requester)
				: _WindowForFile(path.Path());
			if (!window.IsValid())
				status = B_NO_MEMORY;
		}

		BMessage open(kMsgOpenRef);
		if (status == B_OK)
			status = open.AddRef("refs", &ref);
		if (status == B_OK)
			status = open.AddBool("routed", true);
		if (status == B_OK)
			status = window.SendMessage(&open);
		if (status != B_OK) {
			fprintf(stderr, "HiLo: could not open %s: %s\n", ref.name,
				strerror(status));
		}
	}
}


// The window that has the project open already, which comes to the front,
// else the requesting window while it has no project, or for a file from
// elsewhere the most recently active window without one, else a new one.
BMessenger
App::_WindowForProject(const char* path, const BMessenger& requester)
{
	for (const WindowEntry& window : fWindows) {
		if (window.projectPath == path)
			return window.messenger;
	}

	WindowEntry* chosen = NULL;
	for (WindowEntry& window : fWindows) {
		if (window.projectPath.IsEmpty()
			&& (!requester.IsValid() || window.messenger == requester)) {
			chosen = &window;
			break;
		}
	}
	if (chosen == NULL)
		chosen = _NewWindow();
	if (chosen == NULL)
		return BMessenger();

	// Taken at once, so that another project sent before the window
	// reports this one goes to another window.
	chosen->projectPath = path;
	return chosen->messenger;
}


// The most recently active window whose project directory holds the file,
// else the most recently active one, else a new one.
BMessenger
App::_WindowForFile(const char* path)
{
	for (const WindowEntry& window : fWindows) {
		if (IsInsideDirectory(path, window.projectDirectory))
			return window.messenger;
	}
	if (!fWindows.empty())
		return fWindows.front().messenger;

	WindowEntry* window = _NewWindow();
	return window != NULL ? window->messenger : BMessenger();
}


// The last window to close quits HiLo, and its project is the one reopened
// at the next launch.
void
App::_WindowClosed(BMessage* message)
{
	BMessenger messenger;
	if (message->FindMessenger("window", &messenger) != B_OK)
		return;
	for (auto window = fWindows.begin(); window != fWindows.end(); window++) {
		if (window->messenger == messenger) {
			fWindows.erase(window);
			break;
		}
	}
	if (!fWindows.empty()) {
		_SendWindowList();
		return;
	}

	std::vector<std::string> projects;
	const char* path = message->GetString("path", "");
	if (path[0] != '\0')
		projects.push_back(path);
	fSettings.SetOpenProjects(projects);
	PostMessage(B_QUIT_REQUESTED);
}


// The Window menu of each window lists them all, in the order they were
// opened, so that the items stay where they are as the windows take turns
// in front.
void
App::_SendWindowList()
{
	std::vector<const WindowEntry*> windows;
	for (const WindowEntry& window : fWindows)
		windows.push_back(&window);
	std::sort(windows.begin(), windows.end(),
		[](const WindowEntry* a, const WindowEntry* b) {
			return a->order < b->order;
		});

	BMessage list(kMsgWindowListChanged);
	for (const WindowEntry* window : windows) {
		if (list.AddMessenger("window", window->messenger) != B_OK
			|| list.AddString("title", window->title) != B_OK) {
			return;
		}
	}
	for (const WindowEntry* window : windows)
		window->messenger.SendMessage(&list);
}


// The projects of the windows, the most recently active last.
std::vector<std::string>
App::_OpenProjects() const
{
	std::vector<std::string> projects;
	for (auto window = fWindows.rbegin(); window != fWindows.rend();
			window++) {
		if (!window->projectPath.IsEmpty())
			projects.push_back(window->projectPath.String());
	}
	return projects;
}
