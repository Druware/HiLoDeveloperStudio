/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_TOOLS_H
#define CHAT_TOOLS_H


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Diagnostic.h"
#include "Json.h"
#include "Project.h"
#include "ProjectSearch.h"


namespace HiLo {


// The tools the chat offers the model, and the portable half of running
// them: the definitions and the system prompt sent with each request, the
// checks of a tool call's input, and the texts that go back to the model as
// tool results. The UI supplies what only it has (the project, the open
// editors' text, the build and test runners) and applies a proposed change
// after the user approved it.


enum class ChatTool {
	ListFiles,
	ReadFile,
	SearchProject,
	BuildIssues,
	BuildOutput,
	Build,
	RunTests,
	ProposeChange,
	RunCommand,
	UseSkill,
	Unknown
};


// The most a tool result holds of a file, and the most search matches it
// lists.
static const size_t kMaxToolResultBytes = 200 * 1024;
static const size_t kMaxSearchMatches = 200;

// The time limit of run_command when the call gives none, and the most a
// call may give, in seconds.
static const int32_t kDefaultCommandSeconds = 60;
static const int32_t kMaxCommandSeconds = 600;


// The tool called name, or Unknown.
ChatTool		ChatToolForName(const std::string& name);
// "list_files", "read_file", "search_project", "build_issues",
// "build_output", "build", "run_tests", "propose_change",
// "run_command" or "use_skill"; "" for Unknown.
const char*		ChatToolName(ChatTool tool);

// The tools as the Messages API takes them: an array of objects with the
// members "name", "description" and "input_schema" and no others.
// use_skill comes last, and only with skills, when the user has any
// (ChatSkills.h).
JsonValue		ChatToolDefinitions(bool skills = false);

// The system prompt for a chat about the project of that name in that
// directory; it begins "You are <assistant>, working inside HiLo", so
// that a model of another maker is not told it is Claude.
std::string		ChatSystemPrompt(const std::string& projectName,
					const std::string& projectDirectory,
					const std::string& assistant = "Claude");

// Checks the input of a call of tool against the tool's schema: an object
// with the required members, every member of the type the schema gives and
// none that it does not name, the build action "build" or "clean", at
// least one edit, each with a string "old_text" and "new_text", and for
// run_command a command of strings without NUL characters whose first one,
// the program, is not empty, with a time limit from 1 to
// kMaxCommandSeconds. False, with an error for the model that names the
// member, when the input does not fit; always false for Unknown.
bool			ValidateToolInput(ChatTool tool, const JsonValue& input,
					std::string& error);

// Whether path is a safe project-relative path: not empty, not absolute,
// without "." or ".." components or empty ones (as in "a//b" or "a/"),
// without backslashes and without control characters.
bool			IsSafeProjectPath(const std::string& path);

// Whether a tool may read or change the file at path: a safe
// project-relative path (IsSafeProjectPath), or else exactly one of the
// project's listed files (AllFiles), which may lie outside the project
// directory through ".." components, as File > Import keeps the sources of
// a library compiled in from a sibling directory, but may not be absolute.
// The listed files are the user's own project file, which the model cannot
// change except through a proposal the user applies, so every other path
// with ".." components and every absolute path is refused.
bool			IsAllowedToolPath(const Project& project,
					const std::string& path);

// Every file of the project, one per line, each followed by the names of
// the targets it belongs to in parentheses when there are any, as in
// "src/main.cpp (App, Tests)"; "No files." when the project has none.
std::string		ListFilesResult(const Project& project);

// The read_file result for a file of that text: the lines from the input's
// "start_line" to its "end_line" (1-based, inclusive; the first and the
// last line by default; an end past the last line stands for the last
// line), without line numbers. A result longer than kMaxToolResultBytes is
// cut after the last whole line that fits and ends with the line
// "[... truncated after N bytes ...]". False with an error for a range
// that is not an integer, starts before line 1 or after the last line, or
// ends before it starts.
bool			ReadFileResult(const std::string& text,
					const JsonValue& input, std::string& result,
					std::string& error);

// "path:line: lineText" per match, at most kMaxSearchMatches of them and
// then "[... N more matches ...]"; "No matches." when there are none.
std::string		SearchResultText(const std::vector<SearchMatch>& matches);

// "file:line:column: error|warning|note: message" per diagnostic, without
// the column or line when it is 0; "No issues." when there are none.
std::string		IssuesResultText(const std::vector<Diagnostic>& issues);

// The last maxBytes of text, starting after a line end, preceded by the
// line "[... earlier output omitted ...]" when the text was cut. A last
// line longer than maxBytes is cut at a UTF-8 character boundary instead.
std::string		TailText(const std::string& text, size_t maxBytes);

// The outcome of a build or clean (action "build" or "clean") for the
// model: "Build succeeded (0 errors, 2 warnings).", "Build failed (exit
// code 2, 3 errors, 0 warnings).", "Clean succeeded." or "Clean failed
// (exit code 2).".
std::string		BuildOutcomeText(const std::string& action, int32_t exitCode,
					int32_t errors, int32_t warnings);
// "Tests: 12 passed, 1 failed, 0 errors (exit code 1).", or "The test run
// ended without a summary (exit code N)." when passed is negative.
std::string		TestOutcomeText(int32_t exitCode, int32_t passed,
					int32_t failed, int32_t errors);

// The argument vector of a checked run_command call, and its time limit
// in seconds (kDefaultCommandSeconds when the call gives none).
std::vector<std::string> CommandArguments(const JsonValue& input);
int32_t			CommandTimeout(const JsonValue& input);

// The arguments as one line for the user, each quoted as a POSIX shell
// would need it: "grep -n 'a b' src/main.cpp".
std::string		CommandLineText(const std::vector<std::string>& arguments);

// The run_command result: "Exit code N.", or that the command was stopped
// at its time limit, then "Output:" and the end of the output
// (TailText(output, kMaxToolResultBytes)), or that it printed nothing.
std::string		CommandOutcomeText(int32_t exitCode, bool timedOut,
					int32_t timeoutSeconds, const std::string& output);


// A change the model proposed with propose_change, for the user to review.
struct ChangeProposal {
	std::string		path;
		// Project-relative, as the model gave it; for a file outside the
		// project, its physical absolute path.
	bool			outside = false;
		// The file is outside the project: path is absolute, and a new
		// file does not join the project.
	std::string		description;
	bool			isNew = false;
		// The file does not exist yet.
	std::string		oldText;
		// The file's text before the change; empty for a new file.
	std::string		newText;
	std::string		diff;
		// UnifiedDiff(oldText, newText, "a/" + path, "b/" + path).
	int32_t			added = 0;
	int32_t			removed = 0;
		// The diff's added and removed lines (CountDiffLines).
};


// Makes the proposal of a propose_change call: checks the input
// (ValidateToolInput, IsAllowedToolPath, so that a file the project lists
// outside its directory may be changed by its listed path), applies its
// edits with ApplyTextEdits to currentText, the file's text when fileExists
// (and empty otherwise), and builds the diff. False, with an error for the
// model and proposal left as it was, for an invalid input or a path that
// IsAllowedToolPath refuses, for an edit with a non-empty old_text when the
// file does not exist, for one with an empty old_text when the file exists
// and is not empty (an empty existing file is filled like a new one, but
// isNew stays false), for edits that ApplyTextEdits rejects (its error is
// passed through) and for edits that leave an existing file as it was.
// With an outsidePath, the physical absolute path the caller resolved the
// input's path to and allows to be changed, the proposal is for that file
// (outside set) and IsAllowedToolPath is not asked.
bool			MakeChangeProposal(const Project& project,
					const JsonValue& input, bool fileExists,
					const std::string& currentText,
					ChangeProposal& proposal, std::string& error,
					const std::string& outsidePath = std::string());


} // namespace HiLo


#endif // CHAT_TOOLS_H
