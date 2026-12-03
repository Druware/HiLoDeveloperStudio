/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_H
#define SETTINGS_H


#include <Locker.h>
#include <Message.h>
#include <Rect.h>
#include <String.h>
#include <SupportDefs.h>
#include <map>
#include <string>
#include <vector>

#include "ChatEndpoint.h"
#include "ChatMode.h"
#include "EditorPreferences.h"
#include "KeyBindings.h"
#include "MarkdownLayout.h"


class BPath;


// Persistent application settings, stored as a flattened BMessage in
// B_USER_SETTINGS_DIRECTORY/HiLo/settings. Load() first copies the
// settings directory of HaikuCode, HiLo's earlier name, when there is no
// HiLo one yet (HiLo::MigrateSettingsDirectory()).
// Each project window uses the settings from its own thread, so every
// method locks them; Lock() and Unlock() hold them across a read and the
// write that depends on it. The getters return copies for the same reason.
class Settings {
public:
								Settings();

			bool				Lock();
			void				Unlock();

			status_t			Load();
									// Reads the settings file; on an error
									// the settings keep their defaults.
									// Unknown chat endpoints and modes
									// fall back to the defaults.
			status_t			Save() const;
									// Writes all of the settings, creating
									// the settings directory if needed.

			BRect				WindowFrame() const;
			void				SetWindowFrame(BRect frame);

			bool				NavigatorVisible() const;
			void				SetNavigatorVisible(bool visible);
			bool				InspectorVisible() const;
			void				SetInspectorVisible(bool visible);
			bool				DebugAreaVisible() const;
			void				SetDebugAreaVisible(bool visible);
			MarkdownLayout		MarkdownPaneLayout() const;
			void				SetMarkdownPaneLayout(MarkdownLayout layout);
									// What Markdown tabs opened later
									// show.
			MarkdownLayout		JsonPaneLayout() const;
			void				SetJsonPaneLayout(MarkdownLayout layout);
									// What JSON tabs opened later show.

			std::vector<std::string> OpenProjects() const;
			void				SetOpenProjects(
									const std::vector<std::string>& paths);
									// The project files open when HiLo
									// quit, the most recently active last;
									// reopened at the next launch.
			std::vector<std::string> RecentPaths() const;
			void				SetRecentPaths(
									const std::vector<std::string>& paths);
									// File > Open Recent, most recent
									// first.
			BString				LastScheme() const;
			void				SetLastScheme(const char* name);
									// The scheme last made active.
			BMessage			Breakpoints() const;
			void				SetBreakpoints(const BMessage& breakpoints);
									// As BreakpointStore::Save() writes
									// them.
			std::vector<std::vector<std::string>> CollapsedGroups(
									const char* projectFile) const;
			void				SetCollapsedGroups(const char* projectFile,
									const std::vector<std::vector<std::string>>&
										groups);
									// The groups the Project navigator shows
									// collapsed, by group path (empty for
									// the root), for each project file.
			std::vector<std::string> Watches(const char* projectFile) const;
			void				SetWatches(const char* projectFile,
									const std::vector<std::string>&
										expressions);
									// The watch expressions of the debug
									// area for each project file, in order.
			BString				ChatModel() const;
			void				SetChatModel(const char* model);
									// The model id of new chat
									// conversations; an id the chat does
									// not list is kept as it is.
			BString				ChatEndpointId() const;
			void				SetChatEndpointId(const char* id);
									// The endpoint of that model: the id
									// of one of ChatEndpoints(), or empty
									// for the Anthropic API. An id that
									// is no longer configured when the
									// settings are loaded falls back to
									// the Anthropic API's default model.
			std::vector<HiLo::ChatEndpoint> ChatEndpoints() const;
			void				SetChatEndpoints(
									const std::vector<HiLo::ChatEndpoint>&
										endpoints);
									// The OpenAI-compatible endpoints the
									// user configured, kept as JSON
									// (ChatEndpointsToJson()); never
									// their keys.
			HiLo::ChatMode		ChatMode() const;
			void				SetChatMode(HiLo::ChatMode mode);
									// What the chat lets Claude do without
									// asking; Allow unless set.
			HiLo::EditorPreferences EditorPreferences() const;
			void				SetEditorPreferences(
									const HiLo::EditorPreferences&
										preferences);
									// The source editor's font, column
									// marker and current-line highlight;
									// kept sanitized.
			HiLo::KeyMap		KeyBindings() const;
			void				SetKeyBindings(const HiLo::KeyMap& map);
									// Kept as the preset and what differs
									// from it (HiLo::KeyMapToText()), so
									// that new commands get the preset's
									// bindings; HiLo's preset unless set.
			BString				LanguageServers() const;
			void				SetLanguageServers(const char* commands);
									// The chosen server commands as
									// HiLo::LanguageServerCommandsText()
									// writes them; empty for the known
									// servers.

	static	BRect				DefaultWindowFrame();
									// The frame of a window without saved
									// settings.
	static	status_t			AddEditorPreferences(BMessage& message,
									const HiLo::EditorPreferences&
										preferences);
	static	HiLo::EditorPreferences EditorPreferencesFrom(
									const BMessage& message);
									// The fields the settings file uses,
									// also for kMsgEditorSettingsChanged;
									// missing ones keep their defaults, and
									// what is read is sanitized.
	static	status_t			Directory(BPath& path, const char* subdirectory,
									bool create);
									// B_USER_SETTINGS_DIRECTORY/HiLo, or
									// the subdirectory of it when not NULL;
									// create makes the directories.

private:
	static	MarkdownLayout		_MarkdownLayoutFrom(const BMessage& archive,
									MarkdownLayout defaultLayout);
	static	status_t			_SettingsPath(BPath& path, bool createParent);

	mutable	BLocker				fLock;
			BRect				fWindowFrame;
			bool				fNavigatorVisible;
			bool				fInspectorVisible;
			bool				fDebugAreaVisible;
			MarkdownLayout		fMarkdownPaneLayout;
			MarkdownLayout		fJsonPaneLayout;
			std::vector<std::string> fOpenProjects;
			std::vector<std::string> fRecentPaths;
			BString				fLastScheme;
			BMessage			fBreakpoints;
			std::map<std::string, std::vector<std::vector<std::string>>>
								fCollapsedGroups;
			std::map<std::string, std::vector<std::string>> fWatches;
			BString				fChatModel;
			BString				fChatEndpointId;
			std::vector<HiLo::ChatEndpoint> fChatEndpoints;
			HiLo::ChatMode		fChatMode;
			HiLo::EditorPreferences fEditorPreferences;
			BString				fKeyBindings;
			BString				fLanguageServers;
};


#endif	// SETTINGS_H
