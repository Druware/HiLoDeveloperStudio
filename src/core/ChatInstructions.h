/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_INSTRUCTIONS_H
#define CHAT_INSTRUCTIONS_H


#include <cstddef>
#include <string>
#include <vector>


namespace HiLo {


// Standing instructions for the chat, in AGENTS.md files: the user's own,
// for every project, in the settings directory
// (B_USER_SETTINGS_DIRECTORY/HiLo/AGENTS.md), and the project's, in its
// directory. Unlike a skill (ChatSkills.h), which the model asks for when
// a task fits it, their text goes into the system prompt of every
// conversation, read when the conversation starts.


const char* const kAgentsFileName = "AGENTS.md";

// The most of a file that goes into the prompt.
static const size_t kMaxInstructionsBytes = 64 * 1024;


struct ChatInstructions {
	std::string		path;
		// The absolute path of the file.
	std::string		scope;
		// "user" or "project".
	std::string		text;
		// Without leading and trailing white space; cut after the last
		// whole line within kMaxInstructionsBytes.
	bool			truncated = false;
};


// The AGENTS.md of userDirectory (the user's) and of projectDirectory (the
// project's), in that order; a directory that is empty, a file that does
// not exist and one that holds only white space are skipped. A file that
// exists but cannot be read is skipped and gets a line in problems.
std::vector<ChatInstructions> LoadChatInstructions(
					const std::string& userDirectory,
					const std::string& projectDirectory,
					std::vector<std::string>& problems);

// The part of the system prompt that holds the instructions, each in an
// <instructions> element that names its file and scope; empty when there
// are none. It begins with a blank line, to be appended to the prompt.
std::string		ChatInstructionsPrompt(
					const std::vector<ChatInstructions>& instructions);


} // namespace HiLo


#endif // CHAT_INSTRUCTIONS_H
