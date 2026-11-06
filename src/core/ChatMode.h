/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_MODE_H
#define CHAT_MODE_H


#include <string>

#include "ChatTools.h"


namespace HiLo {


// How much the chat lets Claude do without asking, in rising autonomy:
// Plan offers only the read-only tools and asks for a plan; Ask has the
// user approve every build and test run and review every change; Allow
// runs builds and tests at once and has the user review every change; Auto
// asks nothing and applies a proposed change as if Apply had been pressed.
//
// The tool definitions and the system prompt are the same in every mode,
// as a change of either in a conversation would invalidate the thinking
// blocks already in it (the API checks them against the tools and the
// system prompt they were made with) and the prompt cache. The mode
// reaches the model as a note in a user message (ChatModeNote) and through
// the results of the calls it refuses (ChatModeRefusal). So does the rule
// for reading outside the project directory, which every mode but Auto
// asks the user about (ChatModeAsksToReadOutside): through the note, which
// says that it replaces what the read_file description says about such
// paths, and through the result of a denied read (ChatReadDeniedResult).
enum class ChatMode {
	Plan,
	Ask,
	Allow,
	Auto
};


static const ChatMode kDefaultChatMode = ChatMode::Allow;


// What the chat does with a call in a mode.
enum class ChatCallAction {
	Run,
		// Runs it at once.
	AskFirst,
		// The user approves or denies it before it runs.
	Review,
		// propose_change: the user applies or rejects the change.
	Apply,
		// propose_change: the change is applied as if Apply had been
		// pressed.
	Refuse
		// The mode does not offer the tool: the call is answered with
		// ChatModeRefusal() as an error and not run.
};


// "plan", "ask", "allow" or "auto", as the settings keep it.
const char*		ChatModeName(ChatMode mode);
// The mode of that name; false, and mode left as it was, for any other
// name.
bool			ChatModeForName(const std::string& name, ChatMode& mode);

// list_files, read_file, search_project, build_issues and build_output:
// the tools that neither build nor change anything.
bool			IsReadOnlyChatTool(ChatTool tool);

// The read-only tools run in every mode, and so does Unknown, which the
// input check refuses. build and run_tests: Refuse in Plan, AskFirst in
// Ask, Run in Allow and Auto. propose_change: Refuse in Plan, Review in Ask
// and Allow, Apply in Auto, for files outside the project too.
// run_command: AskFirst in Plan, Ask and Allow, Run in Auto.
ChatCallAction	ChatCallActionFor(ChatMode mode, ChatTool tool);

// Whether read_file asks the user before it reads a file outside the
// project directory that the project does not list: in every mode but
// Auto, which reads it without asking.
bool			ChatModeAsksToReadOutside(ChatMode mode);

// The note for the model that the chat adds to a user message, before the
// user's text, when the mode differs from the one last noted in the
// conversation: it names the mode, says what it allows and how read_file
// treats a file outside the project directory.
std::string		ChatModeNote(ChatMode mode);

// The error result of a call that Plan mode refuses: the tool was not
// run, which tools Plan offers, and that the answer is a plan.
std::string		ChatModeRefusal(ChatTool tool);

// The result of a call the user denied: "The user denied this build.",
// "... this clean." for the build action "clean", "... this test run."
// for run_tests and "... this command." for run_command.
std::string		ChatDeniedResult(ChatTool tool, const std::string& action);

// The result of a read_file call of a file outside the project directory
// that the user denied; path is the file's physical path.
std::string		ChatReadDeniedResult(const std::string& path);


} // namespace HiLo


#endif // CHAT_MODE_H
