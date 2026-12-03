/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Settings.h"

#include <Autolock.h>
#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Message.h>
#include <Path.h>
#include <stdio.h>

#include "ChatProtocol.h"
#include "RecentPaths.h"
#include "SettingsDirectory.h"


static const char* const kSettingsFile = "settings";

static const char* const kFieldWindowFrame = "window_frame";
static const char* const kFieldNavigatorVisible = "navigator_visible";
static const char* const kFieldInspectorVisible = "inspector_visible";
static const char* const kFieldDebugAreaVisible = "debug_area_visible";
static const char* const kFieldMarkdownLayout = "markdown_layout";
static const char* const kFieldMarkdownPreviewVisible
	= "markdown_preview_visible";
		// Read only: before "markdown_layout", true for Editor and Preview
		// and false for Editor Only.
static const char* const kFieldJsonLayout = "json_layout";
static const char* const kFieldLastProject = "last_project";
	// The most recently active of the open projects, for versions before
	// "open_projects"; read only when that is missing.
static const char* const kFieldOpenProjects = "open_projects";
static const char* const kFieldRecentPaths = "recent_paths";
static const char* const kFieldLastScheme = "last_scheme";
static const char* const kFieldBreakpoints = "breakpoints";
static const char* const kFieldCollapsedGroups = "collapsed_groups";
	// One message per project: its "project" file and one "group" message
	// per collapsed group, with the group path as repeated "name" strings.
static const char* const kFieldProject = "project";
static const char* const kFieldGroup = "group";
static const char* const kFieldName = "name";
static const char* const kFieldWatches = "watches";
	// One message per project: its "project" file and its watch
	// expressions as repeated "expression" strings, in order.
static const char* const kFieldExpression = "expression";
static const char* const kFieldChatModel = "chat_model";
static const char* const kFieldChatEndpoint = "chat_endpoint";
static const char* const kFieldChatEndpoints = "chat_endpoints";
	// A JSON array (HiLo::ChatEndpointsToJson()).
static const char* const kFieldChatMode = "chat_mode";
static const char* const kFieldEditorFontFamily = "editor_font_family";
static const char* const kFieldEditorFontStyle = "editor_font_style";
static const char* const kFieldEditorFontSize = "editor_font_size";
	// float; 0 for the system's fixed font size
static const char* const kFieldEditorColumnMarkerShown
	= "editor_column_marker_shown";
static const char* const kFieldEditorColumnMarker = "editor_column_marker";
static const char* const kFieldEditorHighlightCurrentLine
	= "editor_highlight_current_line";
static const char* const kFieldKeyBindings = "key_bindings";
	// HiLo::KeyMapToText() with only the changes.
static const char* const kFieldLanguageServers = "language_servers";
	// HiLo::LanguageServerCommandsText().


// The int32 field when it holds a known layout.
static bool
FindLayout(const BMessage& archive, const char* field, MarkdownLayout& layout)
{
	int32 value;
	if (archive.FindInt32(field, &value) != B_OK
		|| (value != kEditorOnly && value != kEditorAndPreview
			&& value != kPreviewOnly)) {
		return false;
	}

	layout = (MarkdownLayout)value;
	return true;
}


Settings::Settings()
	:
	fLock("HiLo settings"),
	fWindowFrame(DefaultWindowFrame()),
	fNavigatorVisible(true),
	fInspectorVisible(true),
	fDebugAreaVisible(true),
	fMarkdownPaneLayout(kEditorAndPreview),
	fJsonPaneLayout(kEditorAndPreview),
	fChatModel(HiLo::kDefaultChatModel),
	fChatMode(HiLo::kDefaultChatMode)
{
}


bool
Settings::Lock()
{
	return fLock.Lock();
}


void
Settings::Unlock()
{
	fLock.Unlock();
}


status_t
Settings::Load()
{
	BAutolock lock(fLock);

	BPath root;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &root) == B_OK) {
		bool migrated = false;
		std::string error;
		if (!HiLo::MigrateSettingsDirectory(root.Path(), migrated, error)) {
			fprintf(stderr, "HiLo: could not copy the settings of %s: %s\n",
				HiLo::kLegacySettingsDirectoryName, error.c_str());
		} else if (migrated) {
			fprintf(stderr, "HiLo: copied the settings of %s to %s/%s\n",
				HiLo::kLegacySettingsDirectoryName, root.Path(),
				HiLo::kSettingsDirectoryName);
		}
	}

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
	fMarkdownPaneLayout = _MarkdownLayoutFrom(archive, fMarkdownPaneLayout);
	// Left as it is without a known layout.
	FindLayout(archive, kFieldJsonLayout, fJsonPaneLayout);
	fOpenProjects.clear();
	const char* openProject;
	for (int32 i = 0; archive.FindString(kFieldOpenProjects, i, &openProject)
			== B_OK; i++) {
		if (openProject[0] != '\0')
			fOpenProjects.push_back(openProject);
	}
	if (!archive.HasString(kFieldOpenProjects)) {
		const char* lastProject = archive.GetString(kFieldLastProject, "");
		if (lastProject[0] != '\0')
			fOpenProjects.push_back(lastProject);
	}
	std::vector<std::string> recentPaths;
	const char* recentPath;
	for (int32 i = 0; archive.FindString(kFieldRecentPaths, i, &recentPath)
			== B_OK; i++) {
		recentPaths.push_back(recentPath);
	}
	fRecentPaths = HiLo::TidyRecentPaths(recentPaths);
	fLastScheme = archive.GetString(kFieldLastScheme, fLastScheme.String());
	BMessage breakpoints;
	if (archive.FindMessage(kFieldBreakpoints, &breakpoints) == B_OK)
		fBreakpoints = breakpoints;
	fCollapsedGroups.clear();
	BMessage project;
	for (int32 i = 0; archive.FindMessage(kFieldCollapsedGroups, i, &project)
			== B_OK; i++) {
		const char* projectFile = project.GetString(kFieldProject, "");
		if (projectFile[0] == '\0')
			continue;
		std::vector<std::vector<std::string>> groups;
		BMessage group;
		for (int32 j = 0; project.FindMessage(kFieldGroup, j, &group) == B_OK;
				j++) {
			std::vector<std::string> path;
			const char* name;
			for (int32 k = 0; group.FindString(kFieldName, k, &name) == B_OK;
					k++) {
				path.push_back(name);
			}
			groups.push_back(path);
		}
		if (!groups.empty())
			fCollapsedGroups[projectFile] = groups;
	}
	fWatches.clear();
	for (int32 i = 0; archive.FindMessage(kFieldWatches, i, &project)
			== B_OK; i++) {
		const char* projectFile = project.GetString(kFieldProject, "");
		if (projectFile[0] == '\0')
			continue;
		std::vector<std::string> expressions;
		const char* expression;
		for (int32 j = 0; project.FindString(kFieldExpression, j,
				&expression) == B_OK; j++) {
			if (expression[0] != '\0')
				expressions.push_back(expression);
		}
		if (!expressions.empty())
			fWatches[projectFile] = expressions;
	}
	const char* chatModel = archive.GetString(kFieldChatModel, "");
	if (chatModel[0] != '\0')
		fChatModel = chatModel;
	std::string endpointsError;
	HiLo::ChatEndpointsFromJson(
		archive.GetString(kFieldChatEndpoints, ""), fChatEndpoints,
		endpointsError);
	fChatEndpointId = archive.GetString(kFieldChatEndpoint, "");
	if (!fChatEndpointId.IsEmpty() && HiLo::FindChatEndpoint(
			fChatEndpoints, fChatEndpointId.String()) == NULL) {
		fChatEndpointId = "";
		fChatModel = HiLo::kDefaultChatModel;
	}
	// An unknown name leaves the default.
	HiLo::ChatModeForName(archive.GetString(kFieldChatMode, ""),
		fChatMode);
	fEditorPreferences = EditorPreferencesFrom(archive);
	fKeyBindings = archive.GetString(kFieldKeyBindings, "");
	fLanguageServers = archive.GetString(kFieldLanguageServers, "");
	return B_OK;
}


status_t
Settings::Save() const
{
	BAutolock lock(fLock);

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
	if (status == B_OK)
		status = archive.AddInt32(kFieldMarkdownLayout, fMarkdownPaneLayout);
	if (status == B_OK)
		status = archive.AddInt32(kFieldJsonLayout, fJsonPaneLayout);
	if (status == B_OK) {
		status = archive.AddString(kFieldLastProject,
			fOpenProjects.empty() ? "" : fOpenProjects.back().c_str());
	}
	for (size_t i = 0; status == B_OK && i < fOpenProjects.size(); i++) {
		status = archive.AddString(kFieldOpenProjects,
			fOpenProjects[i].c_str());
	}
	// Written even when empty, so that no open project is not read as
	// an older file's last project.
	if (status == B_OK && fOpenProjects.empty())
		status = archive.AddString(kFieldOpenProjects, "");
	for (size_t i = 0; status == B_OK && i < fRecentPaths.size(); i++)
		status = archive.AddString(kFieldRecentPaths, fRecentPaths[i].c_str());
	if (status == B_OK)
		status = archive.AddString(kFieldLastScheme, fLastScheme);
	if (status == B_OK)
		status = archive.AddMessage(kFieldBreakpoints, &fBreakpoints);
	for (auto project = fCollapsedGroups.begin(); status == B_OK
			&& project != fCollapsedGroups.end(); project++) {
		BMessage projectArchive;
		status = projectArchive.AddString(kFieldProject,
			project->first.c_str());
		for (size_t i = 0; status == B_OK && i < project->second.size();
				i++) {
			BMessage group;
			const std::vector<std::string>& path = project->second[i];
			for (size_t j = 0; status == B_OK && j < path.size(); j++)
				status = group.AddString(kFieldName, path[j].c_str());
			if (status == B_OK)
				status = projectArchive.AddMessage(kFieldGroup, &group);
		}
		if (status == B_OK) {
			status = archive.AddMessage(kFieldCollapsedGroups,
				&projectArchive);
		}
	}
	for (auto project = fWatches.begin(); status == B_OK
			&& project != fWatches.end(); project++) {
		BMessage projectArchive;
		status = projectArchive.AddString(kFieldProject,
			project->first.c_str());
		for (size_t i = 0; status == B_OK && i < project->second.size(); i++) {
			status = projectArchive.AddString(kFieldExpression,
				project->second[i].c_str());
		}
		if (status == B_OK)
			status = archive.AddMessage(kFieldWatches, &projectArchive);
	}
	if (status == B_OK)
		status = archive.AddString(kFieldChatModel, fChatModel);
	if (status == B_OK)
		status = archive.AddString(kFieldChatEndpoint, fChatEndpointId);
	if (status == B_OK) {
		status = archive.AddString(kFieldChatEndpoints,
			HiLo::ChatEndpointsToJson(fChatEndpoints).c_str());
	}
	if (status == B_OK) {
		status = archive.AddString(kFieldChatMode,
			HiLo::ChatModeName(fChatMode));
	}
	if (status == B_OK)
		status = AddEditorPreferences(archive, fEditorPreferences);
	if (status == B_OK)
		status = archive.AddString(kFieldKeyBindings, fKeyBindings);
	if (status == B_OK)
		status = archive.AddString(kFieldLanguageServers, fLanguageServers);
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
	BAutolock lock(fLock);
	return fWindowFrame;
}


void
Settings::SetWindowFrame(BRect frame)
{
	BAutolock lock(fLock);
	fWindowFrame = frame;
}


bool
Settings::NavigatorVisible() const
{
	BAutolock lock(fLock);
	return fNavigatorVisible;
}


void
Settings::SetNavigatorVisible(bool visible)
{
	BAutolock lock(fLock);
	fNavigatorVisible = visible;
}


bool
Settings::InspectorVisible() const
{
	BAutolock lock(fLock);
	return fInspectorVisible;
}


void
Settings::SetInspectorVisible(bool visible)
{
	BAutolock lock(fLock);
	fInspectorVisible = visible;
}


bool
Settings::DebugAreaVisible() const
{
	BAutolock lock(fLock);
	return fDebugAreaVisible;
}


void
Settings::SetDebugAreaVisible(bool visible)
{
	BAutolock lock(fLock);
	fDebugAreaVisible = visible;
}


MarkdownLayout
Settings::MarkdownPaneLayout() const
{
	BAutolock lock(fLock);
	return fMarkdownPaneLayout;
}


void
Settings::SetMarkdownPaneLayout(MarkdownLayout layout)
{
	BAutolock lock(fLock);
	fMarkdownPaneLayout = layout;
}


MarkdownLayout
Settings::JsonPaneLayout() const
{
	BAutolock lock(fLock);
	return fJsonPaneLayout;
}


void
Settings::SetJsonPaneLayout(MarkdownLayout layout)
{
	BAutolock lock(fLock);
	fJsonPaneLayout = layout;
}


std::vector<std::string>
Settings::OpenProjects() const
{
	BAutolock lock(fLock);
	return fOpenProjects;
}


void
Settings::SetOpenProjects(const std::vector<std::string>& paths)
{
	BAutolock lock(fLock);
	fOpenProjects = paths;
}


std::vector<std::string>
Settings::RecentPaths() const
{
	BAutolock lock(fLock);
	return fRecentPaths;
}


void
Settings::SetRecentPaths(const std::vector<std::string>& paths)
{
	BAutolock lock(fLock);
	fRecentPaths = paths;
}


BString
Settings::LastScheme() const
{
	BAutolock lock(fLock);
	return fLastScheme;
}


void
Settings::SetLastScheme(const char* name)
{
	BAutolock lock(fLock);
	fLastScheme = name;
}


BMessage
Settings::Breakpoints() const
{
	BAutolock lock(fLock);
	return fBreakpoints;
}


void
Settings::SetBreakpoints(const BMessage& breakpoints)
{
	BAutolock lock(fLock);
	fBreakpoints = breakpoints;
}


std::vector<std::vector<std::string>>
Settings::CollapsedGroups(const char* projectFile) const
{
	BAutolock lock(fLock);
	auto found = fCollapsedGroups.find(projectFile);
	return found != fCollapsedGroups.end() ? found->second
		: std::vector<std::vector<std::string>>();
}


// A project without collapsed groups is dropped, so that the settings do
// not keep projects that show everything expanded.
void
Settings::SetCollapsedGroups(const char* projectFile,
	const std::vector<std::vector<std::string>>& groups)
{
	if (projectFile == NULL || projectFile[0] == '\0')
		return;

	BAutolock lock(fLock);
	if (groups.empty())
		fCollapsedGroups.erase(projectFile);
	else
		fCollapsedGroups[projectFile] = groups;
}


std::vector<std::string>
Settings::Watches(const char* projectFile) const
{
	BAutolock lock(fLock);
	auto found = fWatches.find(projectFile != NULL ? projectFile : "");
	return found != fWatches.end() ? found->second
		: std::vector<std::string>();
}


// A project without watches is dropped, as for collapsed groups.
void
Settings::SetWatches(const char* projectFile,
	const std::vector<std::string>& expressions)
{
	if (projectFile == NULL || projectFile[0] == '\0')
		return;

	BAutolock lock(fLock);
	if (expressions.empty())
		fWatches.erase(projectFile);
	else
		fWatches[projectFile] = expressions;
}


BString
Settings::ChatModel() const
{
	BAutolock lock(fLock);
	return fChatModel;
}


void
Settings::SetChatModel(const char* model)
{
	BAutolock lock(fLock);
	if (model != NULL && model[0] != '\0')
		fChatModel = model;
}


BString
Settings::ChatEndpointId() const
{
	BAutolock lock(fLock);
	return fChatEndpointId;
}


void
Settings::SetChatEndpointId(const char* id)
{
	BAutolock lock(fLock);
	fChatEndpointId = id != NULL ? id : "";
}


std::vector<HiLo::ChatEndpoint>
Settings::ChatEndpoints() const
{
	BAutolock lock(fLock);
	return fChatEndpoints;
}


void
Settings::SetChatEndpoints(
	const std::vector<HiLo::ChatEndpoint>& endpoints)
{
	BAutolock lock(fLock);
	fChatEndpoints = endpoints;
}


HiLo::ChatMode
Settings::ChatMode() const
{
	BAutolock lock(fLock);
	return fChatMode;
}


void
Settings::SetChatMode(HiLo::ChatMode mode)
{
	BAutolock lock(fLock);
	fChatMode = mode;
}


HiLo::EditorPreferences
Settings::EditorPreferences() const
{
	BAutolock lock(fLock);
	return fEditorPreferences;
}


void
Settings::SetEditorPreferences(const HiLo::EditorPreferences& preferences)
{
	BAutolock lock(fLock);
	fEditorPreferences = HiLo::SanitizedEditorPreferences(preferences);
}


// What cannot be read is left out; the file was written by HiLo.
HiLo::KeyMap
Settings::KeyBindings() const
{
	BAutolock lock(fLock);
	std::vector<std::string> warnings;
	return HiLo::KeyMapFromText(fKeyBindings.String(), warnings);
}


void
Settings::SetKeyBindings(const HiLo::KeyMap& map)
{
	BAutolock lock(fLock);
	fKeyBindings = HiLo::KeyMapToText(map, true).c_str();
}


BString
Settings::LanguageServers() const
{
	BAutolock lock(fLock);
	return fLanguageServers;
}


void
Settings::SetLanguageServers(const char* commands)
{
	BAutolock lock(fLock);
	fLanguageServers = commands != NULL ? commands : "";
}


/*static*/ status_t
Settings::AddEditorPreferences(BMessage& message,
	const HiLo::EditorPreferences& preferences)
{
	status_t status = message.AddString(kFieldEditorFontFamily,
		preferences.fontFamily.c_str());
	if (status == B_OK) {
		status = message.AddString(kFieldEditorFontStyle,
			preferences.fontStyle.c_str());
	}
	if (status == B_OK)
		status = message.AddFloat(kFieldEditorFontSize, preferences.fontSize);
	if (status == B_OK) {
		status = message.AddBool(kFieldEditorColumnMarkerShown,
			preferences.showColumnMarker);
	}
	if (status == B_OK) {
		status = message.AddInt32(kFieldEditorColumnMarker,
			preferences.columnMarker);
	}
	if (status == B_OK) {
		status = message.AddBool(kFieldEditorHighlightCurrentLine,
			preferences.highlightCurrentLine);
	}
	return status;
}


/*static*/ HiLo::EditorPreferences
Settings::EditorPreferencesFrom(const BMessage& message)
{
	HiLo::EditorPreferences preferences;
	preferences.fontFamily = message.GetString(kFieldEditorFontFamily, "");
	preferences.fontStyle = message.GetString(kFieldEditorFontStyle, "");
	preferences.fontSize = message.GetFloat(kFieldEditorFontSize,
		preferences.fontSize);
	preferences.showColumnMarker = message.GetBool(
		kFieldEditorColumnMarkerShown, preferences.showColumnMarker);
	preferences.columnMarker = message.GetInt32(kFieldEditorColumnMarker,
		preferences.columnMarker);
	preferences.highlightCurrentLine = message.GetBool(
		kFieldEditorHighlightCurrentLine, preferences.highlightCurrentLine);
	return HiLo::SanitizedEditorPreferences(preferences);
}


/*static*/ BRect
Settings::DefaultWindowFrame()
{
	return BRect(50, 50, 1049, 699);
}


// The int32 "markdown_layout" when it holds a known layout, else the bool
// of older settings files, else the default.
/*static*/ MarkdownLayout
Settings::_MarkdownLayoutFrom(const BMessage& archive,
	MarkdownLayout defaultLayout)
{
	MarkdownLayout layout;
	if (FindLayout(archive, kFieldMarkdownLayout, layout))
		return layout;

	bool previewVisible;
	if (archive.FindBool(kFieldMarkdownPreviewVisible, &previewVisible)
			== B_OK)
		return previewVisible ? kEditorAndPreview : kEditorOnly;

	return defaultLayout;
}


/*static*/ status_t
Settings::Directory(BPath& path, const char* subdirectory, bool create)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path,
		create);
	if (status == B_OK)
		status = path.Append(HiLo::kSettingsDirectoryName);
	if (status == B_OK && subdirectory != NULL)
		status = path.Append(subdirectory);
	if (status == B_OK && create)
		status = create_directory(path.Path(), 0755);
	return status;
}


/*static*/ status_t
Settings::_SettingsPath(BPath& path, bool createParent)
{
	status_t status = Directory(path, NULL, createParent);
	if (status == B_OK)
		status = path.Append(kSettingsFile);
	return status;
}
