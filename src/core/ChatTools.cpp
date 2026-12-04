/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatTools.h"

#include <algorithm>
#include <cmath>

#include "ProjectEdit.h"
#include "TextDiff.h"


namespace HiLo {


struct ToolName {
	ChatTool		tool;
	const char*		name;
};


static const ToolName kToolNames[] = {
	{ ChatTool::ListFiles, "list_files" },
	{ ChatTool::ReadFile, "read_file" },
	{ ChatTool::SearchProject, "search_project" },
	{ ChatTool::BuildIssues, "build_issues" },
	{ ChatTool::BuildOutput, "build_output" },
	{ ChatTool::Build, "build" },
	{ ChatTool::RunTests, "run_tests" },
	{ ChatTool::ProposeChange, "propose_change" },
	{ ChatTool::RunCommand, "run_command" },
	{ ChatTool::UseSkill, "use_skill" }
};


// The descriptions are written for the model: what each tool returns and
// when to call it. They are not translated.

static const char* kListFilesDescription =
	"Lists every file of the project, one project-relative path per line, "
	"each followed by the names of the build targets it belongs to in "
	"parentheses when it belongs to any. Call it when you need to know "
	"which files the project has or where something might be; the paths "
	"it prints are the ones the other tools take.";

static const char* kReadFileDescription =
	"Returns the text of a project file without line numbers, or only the "
	"lines from start_line to end_line. The text is the editor's current "
	"text, unsaved edits included. Call it before answering any question "
	"about a file's contents and before proposing a change to it. A text "
	"longer than 200 KB is cut and ends with a note saying so; read the "
	"rest by line range. The path must be inside the project directory, "
	"or else exactly one of the paths list_files prints: a file the "
	"project lists outside its directory, such as a library source "
	"compiled in from a sibling directory "
	"(../../libs/issueskit/src/IssueModel.cpp), is read by that listed "
	"path and by no other spelling. Every other path with \"..\" "
	"components and every absolute path is refused, so that the chat "
	"reads nothing outside the project directory except the files the "
	"user's project lists.";

static const char* kSearchProjectDescription =
	"Searches the project's files for plain text (no regular expressions) "
	"and returns each match as \"path:line: text of the line\", at most "
	"200 of them. Open files are searched with their unsaved edits. Call "
	"it to find where a name, string or message occurs before reading or "
	"changing files.";

static const char* kBuildIssuesDescription =
	"Returns the errors, warnings and notes of the last build, one per "
	"line as \"file:line:column: severity: message\", or \"No issues.\". "
	"They are the compiler's diagnostics, the linker's errors (undefined "
	"references, a library or file it cannot find) and make's own errors; "
	"an error of make or of the linker that names no file is listed as "
	"\"error: message\". Call it after a build, and when the user asks "
	"about build errors or warnings, before reading the files they "
	"point to.";

static const char* kBuildOutputDescription =
	"Returns the end of the Console's text, where HiLo shows the "
	"output of builds, test runs and the running program. Call it when "
	"build_issues does not explain a failure, such as a command that "
	"failed without a diagnostic or a failing test, or when the user asks "
	"about that output.";

static const char* kBuildDescription =
	"Builds the project's current target with make, or cleans its build "
	"directory, and returns the outcome with the number of errors and "
	"warnings; build_issues then lists them. Call it to check that a "
	"change the user applied compiles. A build can take a while.";

static const char* kRunTestsDescription =
	"Builds and runs every unit-test target of the project and returns "
	"how many tests passed and failed; build_output then shows which "
	"tests failed and why. Call it to check a change the user applied.";

static const char* kProposeChangeDescription =
	"Proposes a change to one project file, or a new file. The user "
	"reviews the description and a diff of the change and then applies or "
	"rejects it; nothing is written before the user applies it. The tool "
	"result says what happened: whether the change was applied, rejected "
	"or invalid. Never claim that a change was made unless the result "
	"says it was applied. Each edit replaces its old_text, which must "
	"occur exactly once in the file as it is after the earlier edits, by "
	"its new_text; include enough of the surrounding text to make "
	"old_text unique, and keep the edits minimal. To create a file that "
	"does not exist yet, or to fill an empty one, give a single edit with "
	"an empty old_text and the whole content as new_text. The path is "
	"checked as for read_file: inside the project directory, or exactly a "
	"path list_files prints. Read the file with read_file first.";

static const char* kRunCommandDescription =
	"Runs a program in the project directory and returns its exit code "
	"and its output, standard output and standard error together, at most "
	"the last 200 KB. The command is an argument vector run without a "
	"shell: the first element is the program, looked up on the PATH, and "
	"the others are its arguments, so there are no pipes, redirections, "
	"wildcards or variables; for those, run [\"sh\", \"-c\", \"...\"]. "
	"The program's standard input is empty, and it is stopped after "
	"timeout_seconds (60 by default, at most 600). The user approves each "
	"command before it runs unless the chat is in Auto mode; the result "
	"says when the user denied it. Prefer read_file, search_project, build "
	"and run_tests where they do the job, and do not run commands that "
	"wait for input or run for ever. Git over SSH (push, pull, fetch, "
	"clone) cannot unlock a passphrase-protected key here and fails with "
	"\"Permission denied (publickey)\": do not retry it, tell the user to "
	"run it from the Source Control navigator.";

static const char* kUseSkillDescription =
	"Returns the instructions of one of the skills the user gave you, "
	"which the system prompt lists with their descriptions, and the files "
	"of the skill's directory. Call it before you start on a request that "
	"fits a skill's description, then follow the instructions; read the "
	"files they refer to with read_file when you need them. It changes "
	"nothing and runs in every mode.";


static JsonValue
Property(const char* type, const char* description)
{
	JsonValue property = JsonValue::Object();
	property.Set("type", JsonValue::String(type));
	property.Set("description", JsonValue::String(description));
	return property;
}


// An object schema with the given properties and required names that
// allows no other members.
static JsonValue
ObjectSchema(const JsonValue& properties,
	const std::vector<const char*>& required)
{
	JsonValue names = JsonValue::Array();
	for (const char* name : required)
		names.Append(JsonValue::String(name));

	JsonValue schema = JsonValue::Object();
	schema.Set("type", JsonValue::String("object"));
	schema.Set("properties", properties);
	schema.Set("required", names);
	schema.Set("additionalProperties", JsonValue::Bool(false));
	return schema;
}


static JsonValue
ToolDefinition(ChatTool tool, const char* description,
	const JsonValue& inputSchema)
{
	JsonValue definition = JsonValue::Object();
	definition.Set("name", JsonValue::String(ChatToolName(tool)));
	definition.Set("description", JsonValue::String(description));
	definition.Set("input_schema", inputSchema);
	return definition;
}


static JsonValue
NoInputSchema()
{
	return ObjectSchema(JsonValue::Object(), {});
}


static JsonValue
ReadFileSchema()
{
	JsonValue properties = JsonValue::Object();
	properties.Set("path", Property("string",
		"The file's path relative to the project directory, as list_files "
		"prints it, such as \"src/main.cpp\"; a file outside the project "
		"directory only by the exact path list_files prints."));
	properties.Set("start_line", Property("integer",
		"The first line to return, 1-based. Defaults to the first line."));
	properties.Set("end_line", Property("integer",
		"The last line to return, inclusive. Defaults to the last line."));
	return ObjectSchema(properties, { "path" });
}


static JsonValue
SearchProjectSchema()
{
	JsonValue properties = JsonValue::Object();
	properties.Set("query", Property("string",
		"The text to look for, on one line."));
	properties.Set("match_case", Property("boolean",
		"Whether the letter case must match. Defaults to false."));
	return ObjectSchema(properties, { "query" });
}


static JsonValue
BuildSchema()
{
	JsonValue action = Property("string",
		"\"build\" to compile and link the target, \"clean\" to remove its "
		"build products.");
	JsonValue values = JsonValue::Array();
	values.Append(JsonValue::String("build"));
	values.Append(JsonValue::String("clean"));
	action.Set("enum", values);

	JsonValue properties = JsonValue::Object();
	properties.Set("action", action);
	return ObjectSchema(properties, { "action" });
}


static JsonValue
RunCommandSchema()
{
	JsonValue command = Property("array",
		"The program and its arguments, such as [\"grep\", \"-rn\", "
		"\"BMessage\", \"src\"]; the program is looked up on the PATH.");
	JsonValue item = JsonValue::Object();
	item.Set("type", JsonValue::String("string"));
	command.Set("items", item);
	command.Set("minItems", JsonValue::Number(1));

	JsonValue properties = JsonValue::Object();
	properties.Set("command", command);
	properties.Set("timeout_seconds", Property("integer",
		"How long the command may run before it is stopped, from 1 to 600 "
		"seconds. Defaults to 60."));
	return ObjectSchema(properties, { "command" });
}


static JsonValue
UseSkillSchema()
{
	JsonValue properties = JsonValue::Object();
	properties.Set("name", Property("string",
		"The skill's name, as the system prompt lists it."));
	return ObjectSchema(properties, { "name" });
}


static JsonValue
ProposeChangeSchema()
{
	JsonValue editProperties = JsonValue::Object();
	editProperties.Set("old_text", Property("string",
		"The text to replace, exactly as it is in the file, whitespace "
		"included; empty only to create a new file or fill an empty one."));
	editProperties.Set("new_text", Property("string",
		"The text that takes its place."));

	JsonValue edits = Property("array",
		"The replacements, applied in order.");
	edits.Set("items", ObjectSchema(editProperties,
		{ "old_text", "new_text" }));
	edits.Set("minItems", JsonValue::Number(1));

	JsonValue properties = JsonValue::Object();
	properties.Set("path", Property("string",
		"The path of the file to change or create, relative to the "
		"project directory; a file outside it only by the exact path "
		"list_files prints."));
	properties.Set("description", Property("string",
		"One sentence for the user saying what the change does."));
	properties.Set("edits", edits);
	return ObjectSchema(properties, { "path", "description", "edits" });
}


ChatTool
ChatToolForName(const std::string& name)
{
	for (const ToolName& entry : kToolNames) {
		if (name == entry.name)
			return entry.tool;
	}
	return ChatTool::Unknown;
}


const char*
ChatToolName(ChatTool tool)
{
	for (const ToolName& entry : kToolNames) {
		if (tool == entry.tool)
			return entry.name;
	}
	return "";
}


JsonValue
ChatToolDefinitions(bool skills)
{
	JsonValue tools = JsonValue::Array();
	tools.Append(ToolDefinition(ChatTool::ListFiles, kListFilesDescription,
		NoInputSchema()));
	tools.Append(ToolDefinition(ChatTool::ReadFile, kReadFileDescription,
		ReadFileSchema()));
	tools.Append(ToolDefinition(ChatTool::SearchProject,
		kSearchProjectDescription, SearchProjectSchema()));
	tools.Append(ToolDefinition(ChatTool::BuildIssues,
		kBuildIssuesDescription, NoInputSchema()));
	tools.Append(ToolDefinition(ChatTool::BuildOutput,
		kBuildOutputDescription, NoInputSchema()));
	tools.Append(ToolDefinition(ChatTool::Build, kBuildDescription,
		BuildSchema()));
	tools.Append(ToolDefinition(ChatTool::RunTests, kRunTestsDescription,
		NoInputSchema()));
	tools.Append(ToolDefinition(ChatTool::ProposeChange,
		kProposeChangeDescription, ProposeChangeSchema()));
	tools.Append(ToolDefinition(ChatTool::RunCommand,
		kRunCommandDescription, RunCommandSchema()));
	if (skills) {
		tools.Append(ToolDefinition(ChatTool::UseSkill,
			kUseSkillDescription, UseSkillSchema()));
	}
	return tools;
}


std::string
ChatSystemPrompt(const std::string& projectName,
	const std::string& projectDirectory, const std::string& assistant)
{
	return "You are " + assistant + ", working inside HiLo Developer "
		"Studio, a native IDE for Haiku OS. The user has the project \""
		+ projectName + "\" open, in the directory " + projectDirectory
		+ ". Paths in the tools are relative to that directory.\n"
		"\n"
		"Look at files with the tools before you answer questions about "
		"them. You cannot change files yourself: propose each change with "
		"propose_change. The user reviews it as a diff and applies or "
		"rejects it, and the tool result says which; a change is made only "
		"once the user approved it, unless the mode says otherwise. Keep "
		"edits minimal and in the file's own style: when the file follows "
		"the Haiku coding guidelines "
		"(tabs for indentation, at most 80 columns, fMember names for "
		"member variables), so does your change. To check a change after "
		"it was applied, you may build the project and run its tests with "
		"the tools.\n"
		"\n"
		"The user sets how much you may do without asking with the chat's "
		"mode (Plan, Ask, Allow or Auto). A note from HiLo in a user "
		"message says which mode holds from then on and what it allows; a "
		"tool result says when the mode refused a call or the user denied "
		"it.\n"
		"\n"
		"Answer briefly, in Markdown.";
}


// What ValidateToolInput checks a member for.
enum class MemberKind {
	String,
	Integer,
	Boolean,
	Edits,
	Strings
};


struct MemberRule {
	const char*		name;
	MemberKind		kind;
	bool			required;
};


static std::vector<MemberRule>
MemberRules(ChatTool tool)
{
	switch (tool) {
		case ChatTool::ReadFile:
			return {
				{ "path", MemberKind::String, true },
				{ "start_line", MemberKind::Integer, false },
				{ "end_line", MemberKind::Integer, false }
			};
		case ChatTool::SearchProject:
			return {
				{ "query", MemberKind::String, true },
				{ "match_case", MemberKind::Boolean, false }
			};
		case ChatTool::Build:
			return { { "action", MemberKind::String, true } };
		case ChatTool::ProposeChange:
			return {
				{ "path", MemberKind::String, true },
				{ "description", MemberKind::String, true },
				{ "edits", MemberKind::Edits, true }
			};
		case ChatTool::RunCommand:
			return {
				{ "command", MemberKind::Strings, true },
				{ "timeout_seconds", MemberKind::Integer, false }
			};
		case ChatTool::UseSkill:
			return { { "name", MemberKind::String, true } };
		default:
			return {};
	}
}


static std::string
Quoted(const std::string& text)
{
	return "\"" + text + "\"";
}


// Whether value is a number without a fraction that fits in an int32_t.
static bool
IsInteger(const JsonValue& value)
{
	if (!value.IsNumber())
		return false;
	double number = value.AsNumber();
	return std::isfinite(number) && std::trunc(number) == number
		&& std::fabs(number) <= 2147483647.0;
}


// Checks that object has the members of rules, of their kinds, and no
// others; prefix starts each error message.
static bool
CheckMembers(const JsonValue& object, const std::vector<MemberRule>& rules,
	const std::string& prefix, std::string& error)
{
	for (const JsonMember& member : object.Members()) {
		bool known = false;
		for (const MemberRule& rule : rules) {
			if (member.key == rule.name)
				known = true;
		}
		if (!known) {
			error = prefix + "unknown member " + Quoted(member.key);
			return false;
		}
	}

	for (const MemberRule& rule : rules) {
		const JsonValue* value = object.Find(rule.name);
		if (value == nullptr) {
			if (!rule.required)
				continue;
			error = prefix + "the required member " + Quoted(rule.name)
				+ " is missing";
			return false;
		}

		const char* expected = nullptr;
		switch (rule.kind) {
			case MemberKind::String:
				if (!value->IsString())
					expected = "a string";
				break;
			case MemberKind::Integer:
				if (!IsInteger(*value))
					expected = "an integer";
				break;
			case MemberKind::Boolean:
				if (!value->IsBool())
					expected = "a boolean";
				break;
			case MemberKind::Edits:
				if (!value->IsArray())
					expected = "an array of edits";
				break;
			case MemberKind::Strings:
			{
				bool strings = value->IsArray();
				for (size_t i = 0; strings && i < value->Size(); i++)
					strings = value->At(i).IsString();
				if (!strings)
					expected = "an array of strings";
				break;
			}
		}
		if (expected != nullptr) {
			error = prefix + Quoted(rule.name) + " must be " + expected;
			return false;
		}
	}
	return true;
}


bool
ValidateToolInput(ChatTool tool, const JsonValue& input, std::string& error)
{
	if (tool == ChatTool::Unknown) {
		error = "unknown tool";
		return false;
	}
	if (!input.IsObject()) {
		error = "the input must be a JSON object";
		return false;
	}
	if (!CheckMembers(input, MemberRules(tool), "", error))
		return false;

	if (tool == ChatTool::Build) {
		std::string action = input.StringAt("action");
		if (action != "build" && action != "clean") {
			error = "\"action\" must be \"build\" or \"clean\", not "
				+ Quoted(action);
			return false;
		}
	}

	if (tool == ChatTool::RunCommand) {
		const JsonValue& command = *input.Find("command");
		if (command.Size() == 0 || command.At(0).AsString().empty()) {
			error = "\"command\" must start with the program to run";
			return false;
		}
		for (size_t i = 0; i < command.Size(); i++) {
			if (command.At(i).AsString().find('\0') != std::string::npos) {
				error = "argument " + std::to_string(i + 1) + " of "
					"\"command\" contains a NUL character";
				return false;
			}
		}
		const JsonValue* timeout = input.Find("timeout_seconds");
		if (timeout != nullptr && (timeout->AsNumber() < 1
				|| timeout->AsNumber() > kMaxCommandSeconds)) {
			error = "\"timeout_seconds\" must be from 1 to "
				+ std::to_string(kMaxCommandSeconds);
			return false;
		}
	}

	if (tool == ChatTool::ProposeChange) {
		const JsonValue& edits = *input.Find("edits");
		if (edits.Size() == 0) {
			error = "\"edits\" must hold at least one edit";
			return false;
		}
		static const std::vector<MemberRule> kEditRules = {
			{ "old_text", MemberKind::String, true },
			{ "new_text", MemberKind::String, true }
		};
		for (size_t i = 0; i < edits.Size(); i++) {
			std::string prefix = "edit " + std::to_string(i + 1) + ": ";
			if (!edits.At(i).IsObject()) {
				error = prefix + "an edit must be an object with "
					"\"old_text\" and \"new_text\"";
				return false;
			}
			if (!CheckMembers(edits.At(i), kEditRules, prefix, error))
				return false;
		}
	}
	return true;
}


bool
IsSafeProjectPath(const std::string& path)
{
	if (path.empty() || path[0] == '/')
		return false;
	for (char character : path) {
		if ((unsigned char)character < 0x20 || character == 0x7f
			|| character == '\\')
			return false;
	}

	size_t start = 0;
	while (start <= path.size()) {
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		std::string component = path.substr(start, end - start);
		if (component.empty() || component == "." || component == "..")
			return false;
		start = end + 1;
	}
	return true;
}


bool
IsAllowedToolPath(const Project& project, const std::string& path)
{
	if (IsSafeProjectPath(path))
		return true;
	if (path.empty() || path[0] == '/')
		return false;

	std::vector<std::string> files = AllFiles(project);
	return std::find(files.begin(), files.end(), path) != files.end();
}


std::string
ListFilesResult(const Project& project)
{
	std::vector<std::string> files = AllFiles(project);
	if (files.empty())
		return "No files.";

	std::string result;
	for (const std::string& file : files) {
		result += file;
		std::vector<std::string> targets = TargetsContaining(project, file);
		for (size_t i = 0; i < targets.size(); i++)
			result += (i == 0 ? " (" : ", ") + targets[i];
		if (!targets.empty())
			result += ")";
		result += "\n";
	}
	return result;
}


// The optional line number member key of input in line; false with an
// error when it is there but no integer.
static bool
OptionalLine(const JsonValue& input, const char* key, int64_t& line,
	std::string& error)
{
	const JsonValue* value = input.Find(key);
	if (value == nullptr)
		return true;
	if (!IsInteger(*value)) {
		error = Quoted(key) + " must be an integer";
		return false;
	}
	line = (int64_t)value->AsNumber();
	return true;
}


// The offset of the UTF-8 character boundary at or before offset.
static size_t
CharacterStart(const std::string& text, size_t offset)
{
	while (offset > 0 && offset < text.size()
		&& ((unsigned char)text[offset] & 0xc0) == 0x80)
		offset--;
	return offset;
}


bool
ReadFileResult(const std::string& text, const JsonValue& input,
	std::string& result, std::string& error)
{
	// The offset at which each line starts; a last line without a line end
	// counts, an empty text has no lines.
	std::vector<size_t> lineStarts;
	for (size_t start = 0; start < text.size();) {
		lineStarts.push_back(start);
		size_t newline = text.find('\n', start);
		if (newline == std::string::npos)
			break;
		start = newline + 1;
	}
	int64_t lineCount = (int64_t)lineStarts.size();

	int64_t startLine = 1;
	int64_t endLine = lineCount;
	if (!OptionalLine(input, "start_line", startLine, error)
		|| !OptionalLine(input, "end_line", endLine, error))
		return false;
	if (startLine < 1) {
		error = "\"start_line\" must be at least 1";
		return false;
	}
	if (startLine > std::max(lineCount, (int64_t)1)) {
		error = "\"start_line\" " + std::to_string(startLine)
			+ " is past the end of the file, which has "
			+ std::to_string(lineCount)
			+ (lineCount == 1 ? " line" : " lines");
		return false;
	}
	if (endLine < startLine && input.Find("end_line") != nullptr) {
		error = "\"end_line\" " + std::to_string(endLine)
			+ " is before \"start_line\" " + std::to_string(startLine);
		return false;
	}
	endLine = std::min(endLine, lineCount);

	std::string lines;
	if (lineCount > 0) {
		size_t from = lineStarts[startLine - 1];
		size_t to = endLine < lineCount ? lineStarts[endLine] : text.size();
		lines = text.substr(from, to - from);
	}

	if (lines.size() > kMaxToolResultBytes) {
		size_t cut = lines.rfind('\n', kMaxToolResultBytes - 1);
		if (cut == std::string::npos)
			cut = CharacterStart(lines, kMaxToolResultBytes);
		else
			cut++;
		lines.resize(cut);
		if (!lines.empty() && lines.back() != '\n')
			lines += "\n";
		lines += "[... truncated after " + std::to_string(cut)
			+ " bytes ...]\n";
	}
	result = lines;
	return true;
}


static std::string
Count(int64_t count, const char* singular, const char* plural)
{
	return std::to_string(count) + " " + (count == 1 ? singular : plural);
}


std::string
SearchResultText(const std::vector<SearchMatch>& matches)
{
	if (matches.empty())
		return "No matches.";

	std::string result;
	size_t shown = std::min(matches.size(), kMaxSearchMatches);
	for (size_t i = 0; i < shown; i++) {
		const SearchMatch& match = matches[i];
		result += match.path + ":" + std::to_string(match.line) + ": "
			+ match.lineText + "\n";
	}
	if (matches.size() > shown) {
		result += "[... " + Count(matches.size() - shown, "more match",
			"more matches") + " ...]\n";
	}
	return result;
}


static const char*
SeverityName(Severity severity)
{
	switch (severity) {
		case Severity::Note:
			return "note";
		case Severity::Warning:
			return "warning";
		case Severity::Error:
			return "error";
	}
	return "error";
}


std::string
IssuesResultText(const std::vector<Diagnostic>& issues)
{
	if (issues.empty())
		return "No issues.";

	std::string result;
	for (const Diagnostic& issue : issues) {
		if (!issue.file.empty()) {
			result += issue.file;
			if (issue.line > 0) {
				result += ":" + std::to_string(issue.line);
				if (issue.column > 0)
					result += ":" + std::to_string(issue.column);
			}
			result += ": ";
		}
		result += std::string(SeverityName(issue.severity)) + ": "
			+ issue.message + "\n";
	}
	return result;
}


std::string
TailText(const std::string& text, size_t maxBytes)
{
	if (text.size() <= maxBytes)
		return text;

	size_t start = text.size() - maxBytes;
	if (text[start - 1] != '\n') {
		size_t newline = text.find('\n', start);
		if (newline != std::string::npos && newline + 1 < text.size())
			start = newline + 1;
		else {
			// The last line alone is longer than maxBytes.
			while (start < text.size()
				&& ((unsigned char)text[start] & 0xc0) == 0x80)
				start++;
		}
	}
	return "[... earlier output omitted ...]\n" + text.substr(start);
}


std::string
BuildOutcomeText(const std::string& action, int32_t exitCode,
	int32_t errors, int32_t warnings)
{
	std::string exit = "exit code " + std::to_string(exitCode);
	if (action == "clean") {
		if (exitCode == 0)
			return "Clean succeeded.";
		return "Clean failed (" + exit + ").";
	}

	std::string counts = Count(errors, "error", "errors") + ", "
		+ Count(warnings, "warning", "warnings");
	if (exitCode == 0)
		return "Build succeeded (" + counts + ").";
	return "Build failed (" + exit + ", " + counts + ").";
}


std::string
TestOutcomeText(int32_t exitCode, int32_t passed, int32_t failed,
	int32_t errors)
{
	std::string exit = "exit code " + std::to_string(exitCode);
	if (passed < 0)
		return "The test run ended without a summary (" + exit + ").";
	return "Tests: " + std::to_string(passed) + " passed, "
		+ std::to_string(failed) + " failed, "
		+ Count(errors, "error", "errors") + " (" + exit + ").";
}


std::vector<std::string>
CommandArguments(const JsonValue& input)
{
	std::vector<std::string> arguments;
	const JsonValue* command = input.Find("command");
	for (size_t i = 0; command != nullptr && i < command->Size(); i++)
		arguments.push_back(command->At(i).AsString());
	return arguments;
}


int32_t
CommandTimeout(const JsonValue& input)
{
	const JsonValue* timeout = input.Find("timeout_seconds");
	if (timeout == nullptr || !IsInteger(*timeout))
		return kDefaultCommandSeconds;
	return std::min(std::max((int32_t)timeout->AsNumber(), (int32_t)1),
		kMaxCommandSeconds);
}


std::string
CommandLineText(const std::vector<std::string>& arguments)
{
	static const char* const kPlain = "abcdefghijklmnopqrstuvwxyz"
		"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_@%+=:,./-";
	std::string line;
	for (const std::string& argument : arguments) {
		if (!line.empty())
			line += " ";
		if (!argument.empty()
			&& argument.find_first_not_of(kPlain) == std::string::npos) {
			line += argument;
			continue;
		}
		line += "'";
		for (char character : argument) {
			if (character == '\'')
				line += "'\\''";
			else
				line += character;
		}
		line += "'";
	}
	return line;
}


std::string
CommandOutcomeText(int32_t exitCode, bool timedOut, int32_t timeoutSeconds,
	const std::string& output)
{
	std::string result;
	if (timedOut) {
		result = "The command was stopped after "
			+ Count(timeoutSeconds, "second", "seconds")
			+ ", its time limit.";
	} else if (exitCode == 127) {
		result = "Exit code 127: the program may not exist or could not be "
			"run.";
	} else
		result = "Exit code " + std::to_string(exitCode) + ".";

	// The key's passphrase is out of reach of a command run like this.
	if (exitCode != 0 && output.find("Permission denied (publickey")
			!= std::string::npos) {
		result += "\nssh could not log in: it cannot unlock a "
			"passphrase-protected key from here. Do not retry or change the "
			"SSH setup; tell the user to run this git command from the Source "
			"Control navigator (Repository > Push or Pull).";
	}

	if (output.empty())
		return result + "\nThe command printed nothing.";
	return result + "\nOutput:\n" + TailText(output, kMaxToolResultBytes);
}


bool
MakeChangeProposal(const Project& project, const JsonValue& input,
	bool fileExists, const std::string& currentText,
	ChangeProposal& proposal, std::string& error,
	const std::string& outsidePath)
{
	if (!ValidateToolInput(ChatTool::ProposeChange, input, error))
		return false;

	const bool outside = !outsidePath.empty();
	std::string path = outside ? outsidePath : input.StringAt("path");
	if (!outside && !IsAllowedToolPath(project, path)) {
		error = Quoted(path) + " is not a safe project-relative path: give "
			"the path relative to the project directory, without \".\" or "
			"\"..\" components";
		return false;
	}
	if (!fileExists && !currentText.empty()) {
		error = "there is no file " + path + ", but a text was given for it";
		return false;
	}

	std::vector<TextEdit> edits;
	const JsonValue& editValues = *input.Find("edits");
	for (size_t i = 0; i < editValues.Size(); i++) {
		TextEdit edit;
		edit.oldText = editValues.At(i).StringAt("old_text");
		edit.newText = editValues.At(i).StringAt("new_text");
		std::string prefix = "edit " + std::to_string(i + 1) + ": ";
		if (!fileExists && !edit.oldText.empty()) {
			error = prefix + "there is no file " + path + "; to create it, "
				"give one edit with an empty old_text";
			return false;
		}
		if (fileExists && edit.oldText.empty() && !currentText.empty()) {
			error = prefix + "cannot create " + path + ", a file that "
				"exists; give the text to replace as old_text";
			return false;
		}
		edits.push_back(edit);
	}

	std::string newText;
	if (!ApplyTextEdits(currentText, edits, newText, error))
		return false;
	if (fileExists && newText == currentText) {
		error = "the edits leave " + path + " as it is";
		return false;
	}

	proposal.path = path;
	proposal.outside = outside;
	proposal.description = input.StringAt("description");
	proposal.isNew = !fileExists;
	proposal.oldText = currentText;
	proposal.newText = newText;
	// An absolute path brings its own slash.
	const std::string separator = outside ? "" : "/";
	proposal.diff = UnifiedDiff(currentText, newText, "a" + separator + path,
		"b" + separator + path);
	CountDiffLines(proposal.diff, proposal.added, proposal.removed);
	return true;
}


} // namespace HiLo
