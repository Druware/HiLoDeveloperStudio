/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_HISTORY_H
#define CHAT_HISTORY_H


#include <cstdint>
#include <string>
#include <vector>

#include "ChatSession.h"


namespace HiLo {


// The chat's saved conversations: one JSON file per conversation in a
// directory of the user's settings, {"version": 1, "project": the project
// directory, "title": ChatSession::Title(), "updated": seconds since the
// epoch, "conversation": ChatSession::ToJson()}. Each project sees its own.


struct SavedConversation {
	std::string		path;
	std::string		title;
	int64_t			updated = 0;
};


// Writes the session to path, through a temporary file renamed over it,
// so that a failed write leaves the old file; false with the reason.
bool			SaveConversation(const std::string& path,
					const std::string& projectDirectory,
					const ChatSession& session, int64_t updated,
					std::string& error);

// Restores the conversation of the file into session
// (ChatSession::FromJson()); false with the reason, the session
// unchanged.
bool			LoadConversation(const std::string& path,
					ChatSession& session, std::string& error);

// The conversations saved in directory for the project, newest first;
// files that are not saved conversations, or are another project's, are
// left out.
std::vector<SavedConversation> ListConversations(
					const std::string& directory,
					const std::string& projectDirectory);

// A path in directory for a new conversation, "chat-<now>.json", or with
// "-2", "-3" and so on before the extension when that file exists.
std::string		NewConversationPath(const std::string& directory,
					int64_t now);


} // namespace HiLo


#endif // CHAT_HISTORY_H
