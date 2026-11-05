/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_H
#define SETTINGS_H


#include <Message.h>
#include <Rect.h>
#include <String.h>
#include <SupportDefs.h>
#include <map>
#include <string>
#include <vector>

#include "ChatMode.h"
#include "MarkdownLayout.h"


class BPath;


// Persistent application settings, stored as a flattened BMessage in
// B_USER_SETTINGS_DIRECTORY/HaikuCode/settings.
class Settings {
public:
								Settings();

			status_t			Load();
			status_t			Save() const;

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

			const char*			LastProject() const;
			void				SetLastProject(const char* path);
			const std::vector<std::string>& RecentPaths() const;
			void				SetRecentPaths(
									const std::vector<std::string>& paths);
									// File > Open Recent, most recent
									// first.
			const char*			LastScheme() const;
			void				SetLastScheme(const char* name);
			const BMessage&		Breakpoints() const;
			void				SetBreakpoints(const BMessage& breakpoints);
			std::vector<std::vector<std::string>> CollapsedGroups(
									const char* projectFile) const;
			void				SetCollapsedGroups(const char* projectFile,
									const std::vector<std::vector<std::string>>&
										groups);
									// The groups the Project navigator shows
									// collapsed, by group path (empty for
									// the root), for each project file.
			const char*			ChatModel() const;
			void				SetChatModel(const char* model);
									// The model id of new chat
									// conversations; an id the chat does
									// not list is kept as it is.
			HaikuCode::ChatMode	ChatMode() const;
			void				SetChatMode(HaikuCode::ChatMode mode);
									// What the chat lets Claude do without
									// asking; Allow unless set.

	static	BRect				DefaultWindowFrame();

private:
	static	MarkdownLayout		_MarkdownLayoutFrom(const BMessage& archive,
									MarkdownLayout defaultLayout);
	static	status_t			_SettingsPath(BPath& path, bool createParent);

			BRect				fWindowFrame;
			bool				fNavigatorVisible;
			bool				fInspectorVisible;
			bool				fDebugAreaVisible;
			MarkdownLayout		fMarkdownPaneLayout;
			MarkdownLayout		fJsonPaneLayout;
			BString				fLastProject;
			std::vector<std::string> fRecentPaths;
			BString				fLastScheme;
			BMessage			fBreakpoints;
			std::map<std::string, std::vector<std::vector<std::string>>>
								fCollapsedGroups;
			BString				fChatModel;
			HaikuCode::ChatMode	fChatMode;
};


#endif	// SETTINGS_H
