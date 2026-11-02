/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Settings.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>


static const char* const kSettingsDirectory = "HaikuCode";
static const char* const kSettingsFile = "settings";

static const char* const kFieldWindowFrame = "window_frame";
static const char* const kFieldNavigatorVisible = "navigator_visible";
static const char* const kFieldInspectorVisible = "inspector_visible";
static const char* const kFieldDebugAreaVisible = "debug_area_visible";
static const char* const kFieldMarkdownPreviewVisible
	= "markdown_preview_visible";
static const char* const kFieldLastProject = "last_project";
static const char* const kFieldLastScheme = "last_scheme";
static const char* const kFieldBreakpoints = "breakpoints";


Settings::Settings()
	:
	fWindowFrame(DefaultWindowFrame()),
	fNavigatorVisible(true),
	fInspectorVisible(true),
	fDebugAreaVisible(true),
	fMarkdownPreviewVisible(true)
{
}


status_t
Settings::Load()
{
	BPath path;
	status_t status = _SettingsPath(path, false);
	if (status != B_OK)
		return status;

	BFile file(path.Path(), B_READ_ONLY);
	status = file.InitCheck();
	if (status != B_OK)
		return status;

	BMessage archive;
	status = archive.Unflatten(&file);
	if (status != B_OK)
		return status;

	fWindowFrame = archive.GetRect(kFieldWindowFrame, fWindowFrame);
	fNavigatorVisible = archive.GetBool(kFieldNavigatorVisible,
		fNavigatorVisible);
	fInspectorVisible = archive.GetBool(kFieldInspectorVisible,
		fInspectorVisible);
	fDebugAreaVisible = archive.GetBool(kFieldDebugAreaVisible,
		fDebugAreaVisible);
	fMarkdownPreviewVisible = archive.GetBool(kFieldMarkdownPreviewVisible,
		fMarkdownPreviewVisible);
	fLastProject = archive.GetString(kFieldLastProject, fLastProject.String());
	fLastScheme = archive.GetString(kFieldLastScheme, fLastScheme.String());
	BMessage breakpoints;
	if (archive.FindMessage(kFieldBreakpoints, &breakpoints) == B_OK)
		fBreakpoints = breakpoints;
	return B_OK;
}


status_t
Settings::Save() const
{
	BPath path;
	status_t status = _SettingsPath(path, true);
	if (status != B_OK)
		return status;

	BMessage archive;
	status = archive.AddRect(kFieldWindowFrame, fWindowFrame);
	if (status == B_OK)
		status = archive.AddBool(kFieldNavigatorVisible, fNavigatorVisible);
	if (status == B_OK)
		status = archive.AddBool(kFieldInspectorVisible, fInspectorVisible);
	if (status == B_OK)
		status = archive.AddBool(kFieldDebugAreaVisible, fDebugAreaVisible);
	if (status == B_OK) {
		status = archive.AddBool(kFieldMarkdownPreviewVisible,
			fMarkdownPreviewVisible);
	}
	if (status == B_OK)
		status = archive.AddString(kFieldLastProject, fLastProject);
	if (status == B_OK)
		status = archive.AddString(kFieldLastScheme, fLastScheme);
	if (status == B_OK)
		status = archive.AddMessage(kFieldBreakpoints, &fBreakpoints);
	if (status != B_OK)
		return status;

	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status = file.InitCheck();
	if (status != B_OK)
		return status;

	return archive.Flatten(&file);
}


BRect
Settings::WindowFrame() const
{
	return fWindowFrame;
}


void
Settings::SetWindowFrame(BRect frame)
{
	fWindowFrame = frame;
}


bool
Settings::NavigatorVisible() const
{
	return fNavigatorVisible;
}


void
Settings::SetNavigatorVisible(bool visible)
{
	fNavigatorVisible = visible;
}


bool
Settings::InspectorVisible() const
{
	return fInspectorVisible;
}


void
Settings::SetInspectorVisible(bool visible)
{
	fInspectorVisible = visible;
}


bool
Settings::DebugAreaVisible() const
{
	return fDebugAreaVisible;
}


void
Settings::SetDebugAreaVisible(bool visible)
{
	fDebugAreaVisible = visible;
}


bool
Settings::MarkdownPreviewVisible() const
{
	return fMarkdownPreviewVisible;
}


void
Settings::SetMarkdownPreviewVisible(bool visible)
{
	fMarkdownPreviewVisible = visible;
}


const char*
Settings::LastProject() const
{
	return fLastProject.String();
}


void
Settings::SetLastProject(const char* path)
{
	fLastProject = path;
}


const char*
Settings::LastScheme() const
{
	return fLastScheme.String();
}


void
Settings::SetLastScheme(const char* name)
{
	fLastScheme = name;
}


const BMessage&
Settings::Breakpoints() const
{
	return fBreakpoints;
}


void
Settings::SetBreakpoints(const BMessage& breakpoints)
{
	fBreakpoints = breakpoints;
}


/*static*/ BRect
Settings::DefaultWindowFrame()
{
	return BRect(50, 50, 1049, 699);
}


/*static*/ status_t
Settings::_SettingsPath(BPath& path, bool createParent)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path,
		createParent);
	if (status == B_OK)
		status = path.Append(kSettingsDirectory);
	if (status == B_OK && createParent)
		status = create_directory(path.Path(), 0755);
	if (status == B_OK)
		status = path.Append(kSettingsFile);
	return status;
}
