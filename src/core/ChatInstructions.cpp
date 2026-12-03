/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatInstructions.h"

#include <fstream>
#include <iterator>
#include <sys/stat.h>


namespace HiLo {


static std::string
Trimmed(const std::string& text)
{
	size_t start = text.find_first_not_of(" \t\r\n");
	if (start == std::string::npos)
		return std::string();
	size_t end = text.find_last_not_of(" \t\r\n");
	return text.substr(start, end - start + 1);
}


// Adds the AGENTS.md of directory to instructions when it has one.
static void
LoadFile(const std::string& directory, const char* scope,
	std::vector<ChatInstructions>& instructions,
	std::vector<std::string>& problems)
{
	if (directory.empty())
		return;
	const std::string path = directory + "/" + kAgentsFileName;
	struct stat status;
	if (stat(path.c_str(), &status) != 0)
		return;

	const std::string where = std::string("The ") + scope + " instructions "
		+ path;
	if (!S_ISREG(status.st_mode)) {
		problems.push_back(where + " were left out: it is not a file.");
		return;
	}
	std::ifstream stream(path, std::ios::binary);
	if (!stream) {
		problems.push_back(where + " were left out: the file cannot be "
			"read.");
		return;
	}
	std::string text((std::istreambuf_iterator<char>(stream)),
		std::istreambuf_iterator<char>());
	if (text.compare(0, 3, "\xEF\xBB\xBF") == 0)
		text.erase(0, 3);

	ChatInstructions file;
	file.path = path;
	file.scope = scope;
	if (text.size() > kMaxInstructionsBytes) {
		size_t cut = text.rfind('\n', kMaxInstructionsBytes - 1);
		if (cut == std::string::npos)
			cut = kMaxInstructionsBytes;
		while (cut > 0 && cut < text.size()
			&& ((unsigned char)text[cut] & 0xc0) == 0x80)
			cut--;
		text.resize(cut);
		file.truncated = true;
		problems.push_back(where + " were cut after "
			+ std::to_string(kMaxInstructionsBytes / 1024) + " KB.");
	}
	file.text = Trimmed(text);
	if (!file.text.empty())
		instructions.push_back(file);
}


std::vector<ChatInstructions>
LoadChatInstructions(const std::string& userDirectory,
	const std::string& projectDirectory, std::vector<std::string>& problems)
{
	std::vector<ChatInstructions> instructions;
	LoadFile(userDirectory, "user", instructions, problems);
	LoadFile(projectDirectory, "project", instructions, problems);
	return instructions;
}


std::string
ChatInstructionsPrompt(const std::vector<ChatInstructions>& instructions)
{
	if (instructions.empty())
		return std::string();

	std::string prompt = "\n\nThe user keeps standing instructions for "
		"coding agents in AGENTS.md files; they follow. Follow them as you "
		"would the user's own words: the project's instructions over the "
		"user's general ones where they differ, and the user's messages "
		"over both. The mode's limits still hold.\n";
	for (const ChatInstructions& file : instructions) {
		prompt += "\n<instructions scope=\"" + file.scope + "\" file=\""
			+ file.path + "\">\n" + file.text + "\n";
		if (file.truncated) {
			prompt += "[... cut after "
				+ std::to_string(kMaxInstructionsBytes / 1024)
				+ " KB; read the file for the rest ...]\n";
		}
		prompt += "</instructions>\n";
	}
	return prompt;
}


} // namespace HiLo
