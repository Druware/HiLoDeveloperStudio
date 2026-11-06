/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatHistory.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <sys/stat.h>


namespace HiLo {


static const char* const kPrefix = "chat-";
static const char* const kExtension = ".json";


static bool
ReadWholeFile(const std::string& path, std::string& text)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
		return false;
	std::ostringstream stream;
	stream << file.rdbuf();
	text = stream.str();
	return true;
}


static bool
ReadSaved(const std::string& path, JsonValue& json, std::string& error)
{
	std::string text;
	if (!ReadWholeFile(path, text)) {
		error = "cannot read " + path + ": " + strerror(errno);
		return false;
	}
	if (!ParseJson(text, json, error))
		return false;
	if (!json.IsObject() || json.NumberAt("version") != 1
		|| json.Find("conversation") == nullptr) {
		error = path + " is not a saved conversation";
		return false;
	}
	return true;
}


static bool
Exists(const std::string& path)
{
	struct stat info;
	return stat(path.c_str(), &info) == 0;
}


bool
SaveConversation(const std::string& path,
	const std::string& projectDirectory, const ChatSession& session,
	int64_t updated, std::string& error)
{
	JsonValue json = JsonValue::Object();
	json.Set("version", JsonValue::Number(1));
	json.Set("project", JsonValue::String(projectDirectory));
	json.Set("title", JsonValue::String(session.Title()));
	json.Set("updated", JsonValue::Number((double)updated));
	json.Set("conversation", session.ToJson());

	const std::string temporary = path + ".tmp";
	{
		std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
		file << json.Serialize();
		file.close();
		if (!file) {
			error = "cannot write " + temporary + ": " + strerror(errno);
			remove(temporary.c_str());
			return false;
		}
	}
	if (rename(temporary.c_str(), path.c_str()) != 0) {
		error = "cannot rename " + temporary + ": " + strerror(errno);
		remove(temporary.c_str());
		return false;
	}
	return true;
}


bool
LoadConversation(const std::string& path, ChatSession& session,
	std::string& error)
{
	JsonValue json;
	if (!ReadSaved(path, json, error))
		return false;
	return session.FromJson(*json.Find("conversation"), error);
}


std::vector<SavedConversation>
ListConversations(const std::string& directory,
	const std::string& projectDirectory)
{
	std::vector<SavedConversation> conversations;
	DIR* dir = opendir(directory.c_str());
	if (dir == nullptr)
		return conversations;

	while (dirent* entry = readdir(dir)) {
		const std::string name = entry->d_name;
		const size_t extension = strlen(kExtension);
		if (name.compare(0, strlen(kPrefix), kPrefix) != 0
			|| name.size() <= extension
			|| name.compare(name.size() - extension, extension, kExtension)
				!= 0) {
			continue;
		}
		SavedConversation conversation;
		conversation.path = directory + "/" + name;
		JsonValue json;
		std::string error;
		if (!ReadSaved(conversation.path, json, error)
			|| json.StringAt("project") != projectDirectory) {
			continue;
		}
		conversation.title = json.StringAt("title");
		conversation.updated = (int64_t)json.NumberAt("updated");
		conversations.push_back(conversation);
	}
	closedir(dir);

	std::sort(conversations.begin(), conversations.end(),
		[](const SavedConversation& a, const SavedConversation& b) {
			if (a.updated != b.updated)
				return a.updated > b.updated;
			return a.path > b.path;
		});
	return conversations;
}


std::string
NewConversationPath(const std::string& directory, int64_t now)
{
	const std::string base = directory + "/" + kPrefix + std::to_string(now);
	std::string path = base + kExtension;
	for (int n = 2; Exists(path); n++)
		path = base + "-" + std::to_string(n) + kExtension;
	return path;
}


} // namespace HiLo
