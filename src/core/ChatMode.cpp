/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatMode.h"


namespace HiLo {


// The tools Plan mode offers, as the notes and the refusal name them.
static const char* const kReadOnlyToolList = "list_files, read_file, "
	"search_project, build_issues and build_output";

// How read_file treats a file outside the project directory, as the notes
// say it. Each replaces the sentence of the read_file description that
// refuses such paths, as the tool definitions stay the same in every mode.
static const char* const kOutsideAskClause = " read_file can also read a "
	"file outside the project directory, named by an absolute path or by a "
	"path with \"..\" components, but the user is asked first and may deny "
	"it; a denied read comes back as a tool result, so do not ask for that "
	"file again unless the user says you may. propose_change can also "
	"change or create such a file, which the user reviews like any other "
	"change (Plan mode refuses it). list_files and search_project stay "
	"inside the project. This replaces what the read_file description and "
	"the propose_change description say about absolute and \"..\" paths "
	"being refused.";
static const char* const kOutsideAutoClause = " read_file can also read any "
	"file outside the project directory that the user's account can read, "
	"named by an absolute path or by a path with \"..\" components, without "
	"asking, and propose_change can change or create such a file, which is "
	"applied at once like any other change. list_files and search_project "
	"stay inside the project. This replaces what the read_file description "
	"and the propose_change description say about absolute and \"..\" "
	"paths being refused.";


const char*
ChatModeName(ChatMode mode)
{
	switch (mode) {
		case ChatMode::Plan:
			return "plan";
		case ChatMode::Ask:
			return "ask";
		case ChatMode::Allow:
			return "allow";
		case ChatMode::Auto:
			return "auto";
	}
	return "allow";
}


bool
ChatModeForName(const std::string& name, ChatMode& mode)
{
	for (ChatMode candidate : { ChatMode::Plan, ChatMode::Ask,
			ChatMode::Allow, ChatMode::Auto }) {
		if (name == ChatModeName(candidate)) {
			mode = candidate;
			return true;
		}
	}
	return false;
}


bool
IsReadOnlyChatTool(ChatTool tool)
{
	switch (tool) {
		case ChatTool::ListFiles:
		case ChatTool::ReadFile:
		case ChatTool::SearchProject:
		case ChatTool::BuildIssues:
		case ChatTool::BuildOutput:
		case ChatTool::UseSkill:
			return true;
		case ChatTool::Build:
		case ChatTool::RunTests:
		case ChatTool::ProposeChange:
		case ChatTool::RunCommand:
		case ChatTool::Unknown:
			return false;
	}
	return false;
}


ChatCallAction
ChatCallActionFor(ChatMode mode, ChatTool tool)
{
	// A command can do anything the user's account can: it is approved
	// first in every mode but Auto, Plan included, where it serves to
	// investigate.
	if (tool == ChatTool::RunCommand) {
		return mode == ChatMode::Auto
			? ChatCallAction::Run : ChatCallAction::AskFirst;
	}
	if (tool != ChatTool::Build && tool != ChatTool::RunTests
		&& tool != ChatTool::ProposeChange) {
		return ChatCallAction::Run;
	}

	const bool change = tool == ChatTool::ProposeChange;
	switch (mode) {
		case ChatMode::Plan:
			return ChatCallAction::Refuse;
		case ChatMode::Ask:
			return change ? ChatCallAction::Review : ChatCallAction::AskFirst;
		case ChatMode::Allow:
			return change ? ChatCallAction::Review : ChatCallAction::Run;
		case ChatMode::Auto:
			return change ? ChatCallAction::Apply : ChatCallAction::Run;
	}
	return ChatCallAction::Refuse;
}


bool
ChatModeAsksToReadOutside(ChatMode mode)
{
	return mode != ChatMode::Auto;
}


std::string
ChatModeNote(ChatMode mode)
{
	const std::string prefix = "[HiLo] The chat is now in ";
	const std::string suffix = " This holds until another note from "
		"HiLo says otherwise.";
	switch (mode) {
		case ChatMode::Plan:
			return prefix + "Plan mode: only the read-only tools run ("
				+ kReadOnlyToolList + "); build, run_tests and "
				"propose_change are refused, and the user must approve each "
				"run_command before it runs. Investigate and answer with a "
				"plan; change nothing." + kOutsideAskClause + suffix;
		case ChatMode::Ask:
			return prefix + "Ask mode: the user must approve each build, "
				"test run and command (run_command) before it starts, and "
				"reviews each proposed change." + kOutsideAskClause + suffix;
		case ChatMode::Allow:
			return prefix + "Allow mode: builds and test runs start "
				"without asking, the user must approve each command "
				"(run_command) before it runs, and reviews each proposed "
				"change." + kOutsideAskClause + suffix;
		case ChatMode::Auto:
			return prefix + "Auto mode: builds, test runs and commands "
				"(run_command) start without asking, and each proposed "
				"change is applied at once, without the user's review."
				+ kOutsideAutoClause + suffix;
	}
	return std::string();
}


std::string
ChatModeRefusal(ChatTool tool)
{
	return std::string(ChatToolName(tool)) + " was not run: the chat is in "
		"Plan mode, which offers only " + kReadOnlyToolList + ". "
		"Investigate with those and answer with a plan; the user can "
		"switch the mode to let you build or change files.";
}


std::string
ChatDeniedResult(ChatTool tool, const std::string& action)
{
	if (tool == ChatTool::RunTests)
		return "The user denied this test run.";
	if (tool == ChatTool::RunCommand)
		return "The user denied this command.";
	if (action == "clean")
		return "The user denied this clean.";
	return "The user denied this build.";
}


std::string
ChatReadDeniedResult(const std::string& path)
{
	return "The user denied reading " + path + ", which is outside the "
		"project directory. Do not ask for it again unless the user says you "
		"may; continue with the project's files or ask the user.";
}


} // namespace HiLo
