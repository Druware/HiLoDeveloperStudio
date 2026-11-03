/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatMode.h"


namespace HaikuCode {


// The tools Plan mode offers, as the notes and the refusal name them.
static const char* const kReadOnlyToolList = "list_files, read_file, "
	"search_project, build_issues and build_output";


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
			return true;
		case ChatTool::Build:
		case ChatTool::RunTests:
		case ChatTool::ProposeChange:
		case ChatTool::Unknown:
			return false;
	}
	return false;
}


ChatCallAction
ChatCallActionFor(ChatMode mode, ChatTool tool)
{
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


std::string
ChatModeNote(ChatMode mode)
{
	const std::string prefix = "[HaikuCode] The chat is now in ";
	const std::string suffix = " This holds until another note from "
		"HaikuCode says otherwise.";
	switch (mode) {
		case ChatMode::Plan:
			return prefix + "Plan mode: only the read-only tools run ("
				+ kReadOnlyToolList + "); build, run_tests and "
				"propose_change are refused. Investigate and answer with a "
				"plan; change nothing." + suffix;
		case ChatMode::Ask:
			return prefix + "Ask mode: the user must approve each build and "
				"test run before it starts, and reviews each proposed "
				"change." + suffix;
		case ChatMode::Allow:
			return prefix + "Allow mode: builds and test runs start "
				"without asking, and the user reviews each proposed "
				"change." + suffix;
		case ChatMode::Auto:
			return prefix + "Auto mode: builds and test runs start without "
				"asking, and each proposed change is applied at once, "
				"without the user's review." + suffix;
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
	if (action == "clean")
		return "The user denied this clean.";
	return "The user denied this build.";
}


} // namespace HaikuCode
