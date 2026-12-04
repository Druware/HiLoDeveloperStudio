/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatToolsTest.h"

#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ChatTools.h"
#include "Json.h"
#include "TestUtilities.h"
#include "TextDiff.h"


using namespace HiLo;
using namespace HiLoTest;


static const std::vector<std::string> kToolNames = {
	"list_files",
	"read_file",
	"search_project",
	"build_issues",
	"build_output",
	"build",
	"run_tests",
	"propose_change",
	"run_command"
};


static JsonValue
Input(const std::string& text)
{
	JsonValue value;
	std::string error;
	bool parsed = ParseJson(text, value, error);
	CPPUNIT_ASSERT_MESSAGE(text + ": " + error, parsed);
	return value;
}


// A propose_change input for path with the given edits.
static JsonValue
ProposeInput(const std::string& path, const std::vector<TextEdit>& edits)
{
	JsonValue editValues = JsonValue::Array();
	for (const TextEdit& edit : edits) {
		JsonValue value = JsonValue::Object();
		value.Set("old_text", JsonValue::String(edit.oldText));
		value.Set("new_text", JsonValue::String(edit.newText));
		editValues.Append(value);
	}

	JsonValue input = JsonValue::Object();
	input.Set("path", JsonValue::String(path));
	input.Set("description", JsonValue::String("Fix the answer."));
	input.Set("edits", editValues);
	return input;
}


// The names in a schema's "required" array, joined with ','.
static std::string
RequiredNames(const JsonValue& schema)
{
	std::string names;
	const JsonValue* required = schema.Find("required");
	if (required == nullptr)
		return "(none)";
	for (size_t i = 0; i < required->Size(); i++) {
		if (i > 0)
			names += ",";
		names += required->At(i).AsString();
	}
	return names;
}


// Asserts that the call is rejected with an error that contains part.
static void
AssertRejected(ChatTool tool, const std::string& input,
	const std::string& part)
{
	std::string error;
	bool valid = ValidateToolInput(tool, Input(input), error);
	CPPUNIT_ASSERT_MESSAGE(input + " was accepted", !valid);
	CPPUNIT_ASSERT_MESSAGE(input + ": " + error, Contains(error, part));
}


static bool
ReadLines(const std::string& text, const std::string& input,
	std::string& result, std::string& error)
{
	return ReadFileResult(text, Input(input), result, error);
}


// A project in /boot/home/app that lists src/App.cpp and, as File > Import
// keeps a library compiled in from a sibling directory,
// ../lib/src/Alpha.cpp.
static Project
LibraryProject()
{
	Project project;
	project.name = "App";
	project.directory = "/boot/home/app";

	Group sources;
	sources.name = "src";
	sources.files = { "../lib/src/Alpha.cpp" };
	Group library;
	library.name = "lib";
	library.groups = { sources };
	project.rootGroup.files = { "src/App.cpp" };
	project.rootGroup.groups = { library };

	Target app;
	app.name = "App";
	app.sources = { "src/App.cpp", "../lib/src/Alpha.cpp" };
	project.targets = { app };
	return project;
}


ChatToolsTest::ChatToolsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ChatToolsTest::TestDefinitions()
{
	JsonValue tools = ChatToolDefinitions();
	CPPUNIT_ASSERT(tools.IsArray());
	CPPUNIT_ASSERT_EQUAL(kToolNames.size(), tools.Size());

	const JsonValue* proposeChange = nullptr;
	const JsonValue* build = nullptr;
	for (size_t i = 0; i < tools.Size(); i++) {
		const JsonValue& tool = tools.At(i);
		std::string name = tool.StringAt("name");
		CPPUNIT_ASSERT_EQUAL(kToolNames[i], name);
		CPPUNIT_ASSERT(ChatToolForName(name) == (ChatTool)i);
		CPPUNIT_ASSERT_EQUAL(name, std::string(ChatToolName((ChatTool)i)));

		// Only the three members the API takes.
		CPPUNIT_ASSERT_EQUAL((size_t)3, tool.Size());
		CPPUNIT_ASSERT_MESSAGE(name,
			tool.StringAt("description").size() > 100);

		const JsonValue* schema = tool.Find("input_schema");
		CPPUNIT_ASSERT_MESSAGE(name, schema != nullptr);
		CPPUNIT_ASSERT_EQUAL(std::string("object"),
			schema->StringAt("type"));
		const JsonValue* properties = schema->Find("properties");
		CPPUNIT_ASSERT_MESSAGE(name,
			properties != nullptr && properties->IsObject());
		const JsonValue* required = schema->Find("required");
		CPPUNIT_ASSERT_MESSAGE(name,
			required != nullptr && required->IsArray());
		for (size_t j = 0; j < required->Size(); j++) {
			CPPUNIT_ASSERT_MESSAGE(name,
				properties->Find(required->At(j).AsString()) != nullptr);
		}
		const JsonValue* additional = schema->Find("additionalProperties");
		CPPUNIT_ASSERT_MESSAGE(name, additional != nullptr
			&& additional->IsBool() && !additional->AsBool());

		if (name == "propose_change")
			proposeChange = schema;
		else if (name == "build")
			build = schema;
	}

	CPPUNIT_ASSERT(ChatToolForName("delete_files") == ChatTool::Unknown);
	CPPUNIT_ASSERT_EQUAL(std::string(),
		std::string(ChatToolName(ChatTool::Unknown)));

	CPPUNIT_ASSERT_EQUAL(std::string("path"),
		RequiredNames(*tools.At(1).Find("input_schema")));
	CPPUNIT_ASSERT_EQUAL(std::string("query"),
		RequiredNames(*tools.At(2).Find("input_schema")));
	CPPUNIT_ASSERT_EQUAL(std::string(""),
		RequiredNames(*tools.At(0).Find("input_schema")));
	CPPUNIT_ASSERT_EQUAL((size_t)0,
		tools.At(0).Find("input_schema")->Find("properties")->Size());

	CPPUNIT_ASSERT_EQUAL(std::string("action"), RequiredNames(*build));
	CPPUNIT_ASSERT_EQUAL(std::string("[\"build\",\"clean\"]"),
		build->Find("properties")->Find("action")->Find("enum")
			->Serialize());

	// The edits of propose_change: an array of at least one object with
	// the two strings and nothing else.
	CPPUNIT_ASSERT_EQUAL(std::string("path,description,edits"),
		RequiredNames(*proposeChange));
	const JsonValue* edits = proposeChange->Find("properties")
		->Find("edits");
	CPPUNIT_ASSERT(edits != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("array"), edits->StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(1.0, edits->NumberAt("minItems"));
	const JsonValue* item = edits->Find("items");
	CPPUNIT_ASSERT(item != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("object"), item->StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(std::string("old_text,new_text"),
		RequiredNames(*item));
	CPPUNIT_ASSERT_EQUAL(std::string("string"),
		item->Find("properties")->Find("old_text")->StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(std::string("string"),
		item->Find("properties")->Find("new_text")->StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(false, item->BoolAt("additionalProperties", true));

	// The descriptions tell the model when to call the tools and that a
	// proposed change is the user's to apply.
	CPPUNIT_ASSERT(Contains(tools.At(1).StringAt("description"),
		"unsaved edits included"));
	std::string proposeDescription = tools.At(7).StringAt("description");
	CPPUNIT_ASSERT(Contains(proposeDescription, "applies or rejects"));
	CPPUNIT_ASSERT(Contains(proposeDescription, "Never claim"));
	CPPUNIT_ASSERT(Contains(proposeDescription, "checked as for read_file"));

	// They state which paths read_file and propose_change take.
	std::string readDescription = tools.At(1).StringAt("description");
	CPPUNIT_ASSERT(Contains(readDescription, "list_files prints"));
	CPPUNIT_ASSERT(Contains(readDescription,
		"every absolute path is refused"));

	// The definitions survive a round trip through JSON text.
	JsonValue parsed = Input(tools.Serialize());
	CPPUNIT_ASSERT_EQUAL(tools.Serialize(), parsed.Serialize());
}


void
ChatToolsTest::TestSystemPrompt()
{
	std::string prompt = ChatSystemPrompt("Sample", "/boot/home/Sample");
	CPPUNIT_ASSERT(Contains(prompt, "\"Sample\""));
	CPPUNIT_ASSERT(Contains(prompt, "/boot/home/Sample"));
	CPPUNIT_ASSERT(Contains(prompt, "propose_change"));
	CPPUNIT_ASSERT(Contains(prompt, "HiLo"));
	CPPUNIT_ASSERT(Contains(prompt, "Haiku OS"));
	CPPUNIT_ASSERT(Contains(prompt, "Markdown"));
	// The same prompt in every mode: the mode comes as a note.
	CPPUNIT_ASSERT(Contains(prompt, "(Plan, Ask, Allow or Auto)"));
	CPPUNIT_ASSERT(Contains(prompt, "note from HiLo"));
	CPPUNIT_ASSERT(prompt.size() < 1800);
}


void
ChatToolsTest::TestValidateInput()
{
	std::string error;
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::ListFiles, Input("{}"),
		error));
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::ReadFile,
		Input("{\"path\":\"src/x.cpp\",\"start_line\":1,\"end_line\":20}"),
		error));
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::SearchProject,
		Input("{\"query\":\"BView\",\"match_case\":true}"), error));
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::Build,
		Input("{\"action\":\"clean\"}"), error));
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::RunTests, Input("{}"),
		error));
	CPPUNIT_ASSERT(ValidateToolInput(ChatTool::ProposeChange,
		ProposeInput("src/x.cpp", { { "a", "b" }, { "", "c" } }), error));

	// A missing member, one of the wrong type and one the schema does not
	// name.
	AssertRejected(ChatTool::ReadFile, "{}", "\"path\"");
	AssertRejected(ChatTool::ReadFile, "{\"path\":3}", "\"path\" must be");
	AssertRejected(ChatTool::ReadFile,
		"{\"path\":\"a\",\"start_line\":1.5}", "\"start_line\"");
	AssertRejected(ChatTool::ReadFile,
		"{\"path\":\"a\",\"end_line\":\"9\"}", "\"end_line\"");
	AssertRejected(ChatTool::SearchProject,
		"{\"query\":\"x\",\"match_case\":\"yes\"}", "\"match_case\"");
	AssertRejected(ChatTool::BuildIssues, "{\"verbose\":true}",
		"\"verbose\"");
	AssertRejected(ChatTool::ReadFile, "[\"src/x.cpp\"]", "object");

	// The build action.
	AssertRejected(ChatTool::Build, "{\"action\":\"install\"}",
		"\"action\"");
	AssertRejected(ChatTool::Build, "{\"action\":1}", "\"action\"");
	AssertRejected(ChatTool::Build, "{}", "\"action\"");

	// The edits.
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\",\"edits\":[]}", "\"edits\"");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\",\"edits\":{}}", "\"edits\"");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"edits\":[{\"old_text\":\"\",\"new_text\":\"\"}]}",
		"\"description\"");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\","
		"\"edits\":[{\"old_text\":\"a\"}]}", "edit 1: ");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\","
		"\"edits\":[{\"old_text\":\"a\"}]}", "\"new_text\"");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\",\"edits\":["
		"{\"old_text\":\"a\",\"new_text\":\"b\"},"
		"{\"old_text\":\"c\",\"new_text\":null}]}",
		"edit 2: \"new_text\" must be");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\",\"edits\":["
		"{\"old_text\":\"a\",\"new_text\":\"b\",\"line\":3}]}", "\"line\"");
	AssertRejected(ChatTool::ProposeChange,
		"{\"path\":\"a\",\"description\":\"d\",\"edits\":[\"a\"]}",
		"edit 1: ");

	CPPUNIT_ASSERT(!ValidateToolInput(ChatTool::Unknown, Input("{}"),
		error));
}


void
ChatToolsTest::TestSafePaths()
{
	const char* safe[] = { "src/x.cpp", "README.md", "a/b/c.h",
		".gitignore", "src/.hidden", "a..b", "..x", "x.." };
	for (const char* path : safe)
		CPPUNIT_ASSERT_MESSAGE(path, IsSafeProjectPath(path));

	const char* unsafe[] = { "", "/etc/passwd", "..", ".", "../x",
		"a/../b", "a/..", "./x", "a/./b", "a//b", "a/", "/", "a\\b",
		"..\\x", "a\nb", "a\tb", "a\x7f" };
	for (const char* path : unsafe)
		CPPUNIT_ASSERT_MESSAGE(path, !IsSafeProjectPath(path));
	CPPUNIT_ASSERT(!IsSafeProjectPath(std::string("a\0b", 3)));
}


void
ChatToolsTest::TestListFiles()
{
	Project project;
	project.name = "Sample";
	project.directory = "/boot/home/Sample";

	Target app;
	app.name = "App";
	app.sources = { "src/main.cpp", "src/util.cpp" };
	app.headers = { "src/util.h" };
	app.resources = { "resources/App.rdef" };
	Target tests;
	tests.name = "Tests";
	tests.type = TargetType::UnitTest;
	tests.sources = { "src/util.cpp", "tests/UtilTest.cpp" };
	project.targets = { app, tests };

	Group sources;
	sources.name = "Sources";
	sources.files = { "src/main.cpp", "src/util.cpp", "src/util.h" };
	Group resources;
	resources.name = "Resources";
	resources.files = { "resources/App.rdef" };
	Group testFiles;
	testFiles.name = "Tests";
	testFiles.files = { "tests/UtilTest.cpp" };
	project.rootGroup.files = { "README.md" };
	project.rootGroup.groups = { sources, resources, testFiles };

	CPPUNIT_ASSERT_EQUAL(std::string(
		"README.md\n"
		"src/main.cpp (App)\n"
		"src/util.cpp (App, Tests)\n"
		"src/util.h (App)\n"
		"resources/App.rdef (App)\n"
		"tests/UtilTest.cpp (Tests)\n"), ListFilesResult(project));

	CPPUNIT_ASSERT_EQUAL(std::string("No files."),
		ListFilesResult(Project()));
}


void
ChatToolsTest::TestReadFileRange()
{
	std::string text = "one\ntwo\nthree\nfour\n";
	std::string result;
	std::string error;

	CPPUNIT_ASSERT(ReadLines(text, "{\"path\":\"a\"}", result, error));
	CPPUNIT_ASSERT_EQUAL(text, result);
	CPPUNIT_ASSERT(ReadLines(text, "{\"start_line\":2,\"end_line\":3}",
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("two\nthree\n"), result);
	CPPUNIT_ASSERT(ReadLines(text, "{\"start_line\":3}", result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("three\nfour\n"), result);
	CPPUNIT_ASSERT(ReadLines(text, "{\"end_line\":1}", result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("one\n"), result);
	CPPUNIT_ASSERT(ReadLines(text, "{\"start_line\":4,\"end_line\":4}",
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("four\n"), result);

	// An end past the last line stands for the last line.
	CPPUNIT_ASSERT(ReadLines(text, "{\"start_line\":2,\"end_line\":99}",
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("two\nthree\nfour\n"), result);

	// A last line without a line end, and blank lines.
	CPPUNIT_ASSERT(ReadLines("a\n\nb", "{\"start_line\":2}", result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("\nb"), result);
	CPPUNIT_ASSERT(ReadLines("a\n\nb", "{\"start_line\":3}", result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("b"), result);

	// An empty file has no lines, but reading it from line 1 is fine.
	CPPUNIT_ASSERT(ReadLines("", "{}", result, error));
	CPPUNIT_ASSERT_EQUAL(std::string(), result);
	CPPUNIT_ASSERT(ReadLines("", "{\"start_line\":1}", result, error));
	CPPUNIT_ASSERT_EQUAL(std::string(), result);
}


void
ChatToolsTest::TestReadFileBadRange()
{
	std::string text = "one\ntwo\nthree\nfour\n";
	std::string result = "untouched";
	std::string error;

	CPPUNIT_ASSERT(!ReadLines(text, "{\"start_line\":0}", result, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "\"start_line\""));
	CPPUNIT_ASSERT(!ReadLines(text, "{\"start_line\":-2}", result, error));
	CPPUNIT_ASSERT(!ReadLines(text, "{\"start_line\":5}", result, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "4 lines"));
	CPPUNIT_ASSERT(!ReadLines(text, "{\"start_line\":3,\"end_line\":2}",
		result, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "\"end_line\" 2"));
	CPPUNIT_ASSERT(!ReadLines(text, "{\"start_line\":\"2\"}", result,
		error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "integer"));
	CPPUNIT_ASSERT(!ReadLines(text, "{\"end_line\":1.5}", result, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "\"end_line\""));
	CPPUNIT_ASSERT(!ReadLines(text, "{\"end_line\":0}", result, error));
	CPPUNIT_ASSERT(!ReadLines("", "{\"start_line\":2}", result, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "0 lines"));
	CPPUNIT_ASSERT_EQUAL(std::string("untouched"), result);
}


void
ChatToolsTest::TestReadFileTruncated()
{
	// Lines of 120 bytes: 1706 of them fit in 200 KB.
	std::string line = std::string(119, 'x') + "\n";
	std::string text;
	for (int32_t i = 0; i < 3000; i++)
		text += line;
	std::string result;
	std::string error;
	CPPUNIT_ASSERT(ReadLines(text, "{\"path\":\"big.txt\"}", result, error));
	size_t kept = 1706 * line.size();
	CPPUNIT_ASSERT(kept <= kMaxToolResultBytes
		&& kept + line.size() > kMaxToolResultBytes);
	std::string expected = text.substr(0, kept) + "[... truncated after "
		+ std::to_string(kept) + " bytes ...]\n";
	CPPUNIT_ASSERT_EQUAL(expected.size(), result.size());
	CPPUNIT_ASSERT(expected == result);

	// A range that fits is not cut.
	CPPUNIT_ASSERT(ReadLines(text, "{\"start_line\":2999}", result, error));
	CPPUNIT_ASSERT_EQUAL(line + line, result);

	// A single line longer than the limit is cut at a character boundary:
	// after "a" the two-byte characters start at odd offsets, so the limit
	// falls inside one.
	std::string wide = "a";
	for (int32_t i = 0; i < 150000; i++)
		wide += "\xC3\xA9";
	CPPUNIT_ASSERT(ReadLines(wide, "{}", result, error));
	expected = wide.substr(0, kMaxToolResultBytes - 1)
		+ "\n[... truncated after "
		+ std::to_string(kMaxToolResultBytes - 1) + " bytes ...]\n";
	CPPUNIT_ASSERT_EQUAL(expected.size(), result.size());
	CPPUNIT_ASSERT(expected == result);
}


void
ChatToolsTest::TestSearchResultText()
{
	CPPUNIT_ASSERT_EQUAL(std::string("No matches."),
		SearchResultText(std::vector<SearchMatch>()));

	std::vector<SearchMatch> matches = {
		{ "src/a.cpp", 3, 4, 1, "int x;" },
		{ "src/b.h", 10, 5, 1, "\tint x;" }
	};
	CPPUNIT_ASSERT_EQUAL(std::string(
		"src/a.cpp:3: int x;\n"
		"src/b.h:10: \tint x;\n"), SearchResultText(matches));

	// At most kMaxSearchMatches, then how many more there are.
	std::vector<SearchMatch> many;
	for (int32_t i = 1; i <= 205; i++)
		many.push_back({ "src/c.cpp", i, 0, 1, "x" });
	std::string text = SearchResultText(many);
	size_t lines = 0;
	for (char character : text) {
		if (character == '\n')
			lines++;
	}
	CPPUNIT_ASSERT_EQUAL(kMaxSearchMatches + 1, lines);
	CPPUNIT_ASSERT(Contains(text, "src/c.cpp:200: x\n"));
	CPPUNIT_ASSERT(!Contains(text, "src/c.cpp:201: x\n"));
	CPPUNIT_ASSERT(Contains(text, "\n[... 5 more matches ...]\n"));

	many.resize(201);
	CPPUNIT_ASSERT(Contains(SearchResultText(many),
		"\n[... 1 more match ...]\n"));
	many.resize(200);
	CPPUNIT_ASSERT(!Contains(SearchResultText(many), "[..."));
}


void
ChatToolsTest::TestIssuesText()
{
	CPPUNIT_ASSERT_EQUAL(std::string("No issues."),
		IssuesResultText(std::vector<Diagnostic>()));

	std::vector<Diagnostic> issues = {
		{ "src/a.cpp", 12, 5, Severity::Error, "expected ';'" },
		{ "src/b.cpp", 3, 0, Severity::Warning, "unused variable 'x'" },
		{ "main.o", 0, 0, Severity::Note, "in function 'main'" }
	};
	CPPUNIT_ASSERT_EQUAL(std::string(
		"src/a.cpp:12:5: error: expected ';'\n"
		"src/b.cpp:3: warning: unused variable 'x'\n"
		"main.o: note: in function 'main'\n"), IssuesResultText(issues));
}


void
ChatToolsTest::TestIssuesTextWithoutFile()
{
	std::vector<Diagnostic> issues = {
		{ "", 0, 0, Severity::Error, "No rule to make target "
			"'src/main.cpp', needed by 'objects/main.o'.  Stop." },
		{ "src/a.cpp", 7, 3, Severity::Error, "'x' was not declared" }
	};
	CPPUNIT_ASSERT_EQUAL(std::string(
		"error: No rule to make target 'src/main.cpp', needed by "
		"'objects/main.o'.  Stop.\n"
		"src/a.cpp:7:3: error: 'x' was not declared\n"),
		IssuesResultText(issues));
}


void
ChatToolsTest::TestTailText()
{
	std::string text = "first line\nsecond line\nthird\n";
	std::string omitted = "[... earlier output omitted ...]\n";
	CPPUNIT_ASSERT_EQUAL(text, TailText(text, 100));
	CPPUNIT_ASSERT_EQUAL(text, TailText(text, text.size()));

	// The cut moves forward to the next line start.
	CPPUNIT_ASSERT_EQUAL(omitted + "third\n", TailText(text, 15));
	// It is kept when it is at one.
	CPPUNIT_ASSERT_EQUAL(omitted + "second line\nthird\n",
		TailText(text, 18));

	// A last line longer than maxBytes keeps its end, at a character
	// boundary.
	CPPUNIT_ASSERT_EQUAL(omitted + "xxxxx",
		TailText("abc\n" + std::string(20, 'x'), 5));
	CPPUNIT_ASSERT_EQUAL(omitted + "yyyy\n",
		TailText("abc\n" + std::string(20, 'y') + "\n", 5));
	CPPUNIT_ASSERT_EQUAL(omitted + "\xC3\xA9",
		TailText("\xC3\xA9\xC3\xA9", 3));
	CPPUNIT_ASSERT_EQUAL(omitted, TailText("abc\n", 0));
}


void
ChatToolsTest::TestOutcomeTexts()
{
	CPPUNIT_ASSERT_EQUAL(std::string("Build succeeded (0 errors, 2 warnings)."),
		BuildOutcomeText("build", 0, 0, 2));
	CPPUNIT_ASSERT_EQUAL(
		std::string("Build failed (exit code 2, 3 errors, 0 warnings)."),
		BuildOutcomeText("build", 2, 3, 0));
	CPPUNIT_ASSERT_EQUAL(std::string("Build succeeded (0 errors, 1 warning)."),
		BuildOutcomeText("build", 0, 0, 1));
	CPPUNIT_ASSERT_EQUAL(
		std::string("Build failed (exit code 1, 1 error, 0 warnings)."),
		BuildOutcomeText("build", 1, 1, 0));
	CPPUNIT_ASSERT_EQUAL(std::string("Clean succeeded."),
		BuildOutcomeText("clean", 0, 0, 0));
	CPPUNIT_ASSERT_EQUAL(std::string("Clean failed (exit code 2)."),
		BuildOutcomeText("clean", 2, 0, 0));

	CPPUNIT_ASSERT_EQUAL(
		std::string("Tests: 12 passed, 1 failed, 0 errors (exit code 1)."),
		TestOutcomeText(1, 12, 1, 0));
	CPPUNIT_ASSERT_EQUAL(
		std::string("Tests: 3 passed, 0 failed, 1 error (exit code 1)."),
		TestOutcomeText(1, 3, 0, 1));
	CPPUNIT_ASSERT_EQUAL(
		std::string("The test run ended without a summary (exit code 134)."),
		TestOutcomeText(134, -1, 0, 0));
}


void
ChatToolsTest::TestProposalApplies()
{
	std::string text =
		"#include \"x.h\"\n"
		"\n"
		"\n"
		"int\n"
		"Answer()\n"
		"{\n"
		"\treturn 41;\n"
		"}\n";
	JsonValue input = ProposeInput("src/x.cpp", {
		{ "\treturn 41;", "\treturn 42;" },
		{ "#include \"x.h\"\n", "#include \"x.h\"\n\n#include <cstdio>\n" }
	});

	ChangeProposal proposal;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		MakeChangeProposal(Project(), input, true, text, proposal, error));
	CPPUNIT_ASSERT_EQUAL(std::string("src/x.cpp"), proposal.path);
	CPPUNIT_ASSERT_EQUAL(std::string("Fix the answer."),
		proposal.description);
	CPPUNIT_ASSERT(!proposal.isNew);
	CPPUNIT_ASSERT_EQUAL(text, proposal.oldText);
	CPPUNIT_ASSERT_EQUAL(std::string(
		"#include \"x.h\"\n"
		"\n"
		"#include <cstdio>\n"
		"\n"
		"\n"
		"int\n"
		"Answer()\n"
		"{\n"
		"\treturn 42;\n"
		"}\n"), proposal.newText);
	CPPUNIT_ASSERT_MESSAGE(proposal.diff, proposal.diff.find(
		"--- a/src/x.cpp\n+++ b/src/x.cpp\n@@ ") == 0);
	CPPUNIT_ASSERT(Contains(proposal.diff, "\n-\treturn 41;\n"));
	CPPUNIT_ASSERT(Contains(proposal.diff, "\n+\treturn 42;\n"));
	CPPUNIT_ASSERT(Contains(proposal.diff, "\n+#include <cstdio>\n"));
	CPPUNIT_ASSERT_EQUAL((int32_t)3, proposal.added);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, proposal.removed);
}


void
ChatToolsTest::TestProposalNewFile()
{
	JsonValue input = ProposeInput("src/new.h",
		{ { "", "#pragma once\n\nint Answer();\n" } });

	ChangeProposal proposal;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		MakeChangeProposal(Project(), input, false, "", proposal, error));
	CPPUNIT_ASSERT(proposal.isNew);
	CPPUNIT_ASSERT_EQUAL(std::string(), proposal.oldText);
	CPPUNIT_ASSERT_EQUAL(std::string("#pragma once\n\nint Answer();\n"),
		proposal.newText);
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- a/src/new.h\n"
		"+++ b/src/new.h\n"
		"@@ -0,0 +1,3 @@\n"
		"+#pragma once\n"
		"+\n"
		"+int Answer();\n"), proposal.diff);
	CPPUNIT_ASSERT_EQUAL((int32_t)3, proposal.added);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, proposal.removed);
}


void
ChatToolsTest::TestProposalFillsEmptyFile()
{
	// An existing empty file is filled by an edit with an empty old_text,
	// like a new file, but it stays an existing one.
	JsonValue input = ProposeInput("src/empty.cpp",
		{ { "", "int\nmain()\n{\n}\n" } });

	ChangeProposal proposal;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		MakeChangeProposal(Project(), input, true, "", proposal, error));
	CPPUNIT_ASSERT_EQUAL(std::string("src/empty.cpp"), proposal.path);
	CPPUNIT_ASSERT(!proposal.isNew);
	CPPUNIT_ASSERT_EQUAL(std::string(), proposal.oldText);
	CPPUNIT_ASSERT_EQUAL(std::string("int\nmain()\n{\n}\n"),
		proposal.newText);
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- a/src/empty.cpp\n"
		"+++ b/src/empty.cpp\n"
		"@@ -0,0 +1,4 @@\n"
		"+int\n"
		"+main()\n"
		"+{\n"
		"+}\n"), proposal.diff);
	CPPUNIT_ASSERT_EQUAL((int32_t)4, proposal.added);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, proposal.removed);
}


void
ChatToolsTest::TestProposalRejects()
{
	Project noFiles;
	std::string text = "int x = 1;\nint y = 1;\n";
	ChangeProposal proposal;
	proposal.path = "untouched";
	std::string error;

	// Unsafe paths.
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("../x.cpp",
		{ { "x", "y" } }), true, text, proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "\"../x.cpp\""));
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("/etc/passwd",
		{ { "", "x" } }), false, "", proposal, error));

	// An existing file that is not empty cannot be created, a missing one
	// not edited.
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/x.cpp",
		{ { "", "int z;\n" } }), true, text, proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "cannot create src/x.cpp"));
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/x.cpp",
		{ { "int x = 1;", "int x = 2;" }, { "", "int z;\n" } }), true, text,
		proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error,
		Contains(error, "edit 2: cannot create src/x.cpp"));
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/y.cpp",
		{ { "int x", "int z" } }), false, "", proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error,
		Contains(error, "there is no file src/y.cpp"));
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/y.cpp",
		{ { "", "a" } }), false, "text", proposal, error));

	// Edits that ApplyTextEdits rejects; its error is passed through.
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/x.cpp",
		{ { "int x = 1;", "int x = 2;" }, { "int z", "int w" } }), true,
		text, proposal, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 2: the old text was not found"),
		error);
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/x.cpp",
		{ { " = 1;", " = 2;" } }), true, text, proposal, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 1: the old text was found 2 times"),
		error);

	// Edits that change nothing, also an empty file filled with nothing,
	// and an invalid input.
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/x.cpp",
		{ { "int x", "int x" } }), true, text, proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "as it is"));
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, ProposeInput("src/empty.cpp",
		{ { "", "" } }), true, "", proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "as it is"));
	JsonValue input = ProposeInput("src/x.cpp", { { "int x", "int z" } });
	input.Set("edits", JsonValue::Array());
	CPPUNIT_ASSERT(!MakeChangeProposal(noFiles, input, true, text, proposal,
		error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "\"edits\""));

	CPPUNIT_ASSERT_EQUAL(std::string("untouched"), proposal.path);
}


void
ChatToolsTest::TestAllowedPaths()
{
	Project project = LibraryProject();

	const char* allowed[] = { "src/App.cpp", "README.md",
		"../lib/src/Alpha.cpp" };
	for (const char* path : allowed)
		CPPUNIT_ASSERT_MESSAGE(path, IsAllowedToolPath(project, path));

	// Unlisted paths outside the project directory, absolute ones, other
	// spellings of a listed file and unlisted paths with ".." components
	// inside the project directory.
	const char* refused[] = { "../x.cpp", "/etc/passwd", "", "..",
		"../lib/src/../src/Alpha.cpp", "lib/../../lib/src/Alpha.cpp",
		"src/../src/App.cpp", "../lib/src/Alpha.cpp/",
		"../lib/src/Alpha.cpp ", "./src/App.cpp" };
	for (const char* path : refused)
		CPPUNIT_ASSERT_MESSAGE(path, !IsAllowedToolPath(project, path));

	// A listed absolute path stays refused.
	Project absolute = project;
	absolute.rootGroup.files.push_back("/etc/passwd");
	CPPUNIT_ASSERT(!IsAllowedToolPath(absolute, "/etc/passwd"));

	CPPUNIT_ASSERT(!IsAllowedToolPath(Project(), "../x.cpp"));
}


void
ChatToolsTest::TestProposalListedPath()
{
	Project project = LibraryProject();
	ChangeProposal proposal;
	std::string error;

	// A listed file outside the project directory is changed by its listed
	// path.
	CPPUNIT_ASSERT_MESSAGE(error, MakeChangeProposal(project,
		ProposeInput("../lib/src/Alpha.cpp",
			{ { "int a = 1;", "int a = 2;" } }), true, "int a = 1;\n",
		proposal, error));
	CPPUNIT_ASSERT_EQUAL(std::string("../lib/src/Alpha.cpp"), proposal.path);
	CPPUNIT_ASSERT(!proposal.isNew);
	CPPUNIT_ASSERT_MESSAGE(proposal.diff, proposal.diff.find(
		"--- a/../lib/src/Alpha.cpp\n+++ b/../lib/src/Alpha.cpp\n") == 0);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, proposal.added);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, proposal.removed);

	// Unlisted and absolute paths are refused, and a listed file that no
	// longer exists is not edited.
	proposal = ChangeProposal();
	proposal.path = "untouched";
	CPPUNIT_ASSERT(!MakeChangeProposal(project, ProposeInput("../x.cpp",
		{ { "x", "y" } }), true, "x\n", proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error,
		"\"../x.cpp\" is not a safe project-relative path"));
	CPPUNIT_ASSERT(!MakeChangeProposal(project, ProposeInput("/etc/passwd",
		{ { "", "x" } }), false, "", proposal, error));
	CPPUNIT_ASSERT(!MakeChangeProposal(project,
		ProposeInput("../lib/src/Alpha.cpp", { { "int a", "int b" } }),
		false, "", proposal, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 1: there is no file "
		"../lib/src/Alpha.cpp; to create it, give one edit with an empty "
		"old_text"), error);

	CPPUNIT_ASSERT_EQUAL(std::string("untouched"), proposal.path);
}


void
ChatToolsTest::TestRunCommandInput()
{
	const JsonValue tools = ChatToolDefinitions();
	const JsonValue* schema = tools.At(8).Find("input_schema");
	CPPUNIT_ASSERT_EQUAL(std::string("command"), RequiredNames(*schema));
	const JsonValue* command = schema->Find("properties")->Find("command");
	CPPUNIT_ASSERT_EQUAL(std::string("array"), command->StringAt("type"));
	CPPUNIT_ASSERT_EQUAL(std::string("string"),
		command->Find("items")->StringAt("type"));

	std::string error;
	const JsonValue valid = Input(
		"{\"command\":[\"grep\",\"-n\",\"a b\"],\"timeout_seconds\":5}");
	CPPUNIT_ASSERT_MESSAGE(error,
		ValidateToolInput(ChatTool::RunCommand, valid, error));
	CPPUNIT_ASSERT(CommandArguments(valid)
		== std::vector<std::string>({ "grep", "-n", "a b" }));
	CPPUNIT_ASSERT_EQUAL((int32_t)5, CommandTimeout(valid));
	CPPUNIT_ASSERT_EQUAL(kDefaultCommandSeconds,
		CommandTimeout(Input("{\"command\":[\"ls\"]}")));

	AssertRejected(ChatTool::RunCommand, "{}", "\"command\"");
	AssertRejected(ChatTool::RunCommand, "{\"command\":\"ls -l\"}",
		"an array of strings");
	AssertRejected(ChatTool::RunCommand, "{\"command\":[\"ls\",1]}",
		"an array of strings");
	AssertRejected(ChatTool::RunCommand, "{\"command\":[]}",
		"the program");
	AssertRejected(ChatTool::RunCommand, "{\"command\":[\"\"]}",
		"the program");
	AssertRejected(ChatTool::RunCommand,
		"{\"command\":[\"ls\",\"a\\u0000b\"]}", "NUL");
	AssertRejected(ChatTool::RunCommand,
		"{\"command\":[\"ls\"],\"timeout_seconds\":0}", "from 1 to 600");
	AssertRejected(ChatTool::RunCommand,
		"{\"command\":[\"ls\"],\"timeout_seconds\":601}", "from 1 to 600");
	AssertRejected(ChatTool::RunCommand,
		"{\"command\":[\"ls\"],\"shell\":true}", "\"shell\"");
}


void
ChatToolsTest::TestCommandTexts()
{
	CPPUNIT_ASSERT_EQUAL(std::string("grep -n 'a b' src/main.cpp ''"),
		CommandLineText({ "grep", "-n", "a b", "src/main.cpp", "" }));
	CPPUNIT_ASSERT_EQUAL(std::string("sh -c 'echo '\\''hi'\\'' | wc'"),
		CommandLineText({ "sh", "-c", "echo 'hi' | wc" }));

	CPPUNIT_ASSERT_EQUAL(std::string("Exit code 0.\nOutput:\nhello\n"),
		CommandOutcomeText(0, false, 60, "hello\n"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("Exit code 2.\nThe command printed nothing."),
		CommandOutcomeText(2, false, 60, ""));
	CPPUNIT_ASSERT(Contains(CommandOutcomeText(127, false, 60, ""),
		"may not exist"));
	CPPUNIT_ASSERT(Contains(CommandOutcomeText(143, true, 5, "x\n"),
		"stopped after 5 seconds, its time limit"));

	// A refused SSH login tells the model to leave git to the navigator.
	const std::string denied = "git@github.com: Permission denied "
		"(publickey).\n";
	CPPUNIT_ASSERT(Contains(CommandOutcomeText(128, false, 60, denied),
		"Source Control navigator"));
	CPPUNIT_ASSERT(!Contains(CommandOutcomeText(0, false, 60, denied),
		"Source Control navigator"));
	CPPUNIT_ASSERT(!Contains(CommandOutcomeText(1, false, 60, "x\n"),
		"Source Control navigator"));

	// A long output keeps its end.
	std::string output;
	for (int i = 0; i < 30000; i++)
		output += "line " + std::to_string(i) + "\n";
	const std::string result = CommandOutcomeText(0, false, 60, output);
	CPPUNIT_ASSERT(result.size() < kMaxToolResultBytes + 200);
	CPPUNIT_ASSERT(Contains(result, "[... earlier output omitted ...]"));
	CPPUNIT_ASSERT(Contains(result, "line 29999\n"));
}


void
ChatToolsTest::TestProposalOutside()
{
	Project project = LibraryProject();
	ChangeProposal proposal;
	std::string error;

	// The resolved path is changed, by its absolute spelling.
	CPPUNIT_ASSERT_MESSAGE(error, MakeChangeProposal(project,
		ProposeInput("../notes/todo.txt", { { "old", "new" } }), true,
		"old\n", proposal, error, "/boot/home/notes/todo.txt"));
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/notes/todo.txt"),
		proposal.path);
	CPPUNIT_ASSERT(proposal.outside);
	CPPUNIT_ASSERT_MESSAGE(proposal.diff, proposal.diff.find(
		"--- a/boot/home/notes/todo.txt\n+++ b/boot/home/notes/todo.txt\n")
		== 0);

	// A new file outside the project.
	CPPUNIT_ASSERT_MESSAGE(error, MakeChangeProposal(project,
		ProposeInput("/boot/home/new.txt", { { "", "text\n" } }), false, "",
		proposal, error, "/boot/home/new.txt"));
	CPPUNIT_ASSERT(proposal.isNew);
	CPPUNIT_ASSERT(proposal.outside);

	// Without a resolved path the same input is refused, and a path inside
	// the project is not outside.
	CPPUNIT_ASSERT(!MakeChangeProposal(project,
		ProposeInput("../notes/todo.txt", { { "old", "new" } }), true,
		"old\n", proposal, error));
	CPPUNIT_ASSERT_MESSAGE(error, MakeChangeProposal(project,
		ProposeInput("src/App.cpp", { { "old", "new" } }), true, "old\n",
		proposal, error));
	CPPUNIT_ASSERT(!proposal.outside);
}


CppUnit::Test*
ChatToolsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ChatToolsTest");
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("Definitions",
		&ChatToolsTest::TestDefinitions));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("SystemPrompt",
		&ChatToolsTest::TestSystemPrompt));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("ValidateInput",
		&ChatToolsTest::TestValidateInput));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("SafePaths",
		&ChatToolsTest::TestSafePaths));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("ListFiles",
		&ChatToolsTest::TestListFiles));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("ReadFileRange",
		&ChatToolsTest::TestReadFileRange));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ReadFileBadRange", &ChatToolsTest::TestReadFileBadRange));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ReadFileTruncated", &ChatToolsTest::TestReadFileTruncated));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"SearchResultText", &ChatToolsTest::TestSearchResultText));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("IssuesText",
		&ChatToolsTest::TestIssuesText));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"IssuesTextWithoutFile",
		&ChatToolsTest::TestIssuesTextWithoutFile));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("TailText",
		&ChatToolsTest::TestTailText));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("OutcomeTexts",
		&ChatToolsTest::TestOutcomeTexts));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ProposalApplies", &ChatToolsTest::TestProposalApplies));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ProposalNewFile", &ChatToolsTest::TestProposalNewFile));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ProposalFillsEmptyFile", &ChatToolsTest::TestProposalFillsEmptyFile));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ProposalRejects", &ChatToolsTest::TestProposalRejects));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("AllowedPaths",
		&ChatToolsTest::TestAllowedPaths));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"ProposalListedPath", &ChatToolsTest::TestProposalListedPath));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>(
		"RunCommandInput", &ChatToolsTest::TestRunCommandInput));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("CommandTexts",
		&ChatToolsTest::TestCommandTexts));
	suite->addTest(new CppUnit::TestCaller<ChatToolsTest>("ProposalOutside",
		&ChatToolsTest::TestProposalOutside));
	return suite;
}
