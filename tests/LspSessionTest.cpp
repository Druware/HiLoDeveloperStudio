/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspSessionTest.h"

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "CompilationDatabase.h"
#include "Json.h"
#include "LanguageServerCatalog.h"
#include "LspSession.h"
#include "LspTestSupport.h"


using namespace HiLo;
using namespace HiLoTest;


static const std::chrono::seconds kTimeout(10);


static std::string
PythonOrNote()
{
	std::string python = PythonPath();
	if (python.empty()) {
		std::cout << "note: python3 is not on the PATH, skipping a test "
			"against tools/mock-lsp-server.py" << std::endl;
	}
	return python;
}


static const char*
StateName(LspSession::State state)
{
	switch (state) {
		case LspSession::State::Stopped:
			return "Stopped";
		case LspSession::State::Starting:
			return "Starting";
		case LspSession::State::Ready:
			return "Ready";
		case LspSession::State::ShuttingDown:
			return "ShuttingDown";
		case LspSession::State::Failed:
			return "Failed";
	}
	return "?";
}


// Sets the session's handlers to write to events, "state: <name>
// <reason>", "log: <line>" and "diagnostics: <path> v<version>
// [<line>:<character> <code> <message>]..." ("v-" without a version), and
// starts it with the command for the workspace folder root.
static void
StartSession(LspSession& session, EventLog& events, const Command& command,
	const std::string& root)
{
	session.SetStateHandler(
		[&events](LspSession::State state, const std::string& reason) {
			events.Add(std::string("state: ") + StateName(state) + " "
				+ reason);
		});
	session.SetLogHandler([&events](const std::string& line) {
		events.Add("log: " + line);
	});
	session.SetDiagnosticsHandler(
		[&events](const LspPublishedDiagnostics& published) {
			std::string text = "diagnostics: " + published.path + " v"
				+ (published.hasVersion ? std::to_string(published.version)
					: "-");
			for (const LspDiagnostic& diagnostic : published.diagnostics) {
				text += " [" + std::to_string(diagnostic.range.start.line)
					+ ":" + std::to_string(diagnostic.range.start.character)
					+ " " + diagnostic.code + " " + diagnostic.message + "]";
			}
			events.Add(text);
		});
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, session.Start(command, root, "test",
		error));
}


// What the mock recorded, one entry per message: the method, or "answer"
// for an answer to one of its requests.
static std::vector<std::string>
RecordedMethods(const std::string& path, std::vector<JsonValue>* messages
	= nullptr)
{
	std::vector<std::string> methods;
	std::istringstream lines(ReadTextFile(path));
	std::string line;
	while (std::getline(lines, line)) {
		JsonValue message;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(error + ": " + line,
			ParseJson(line, message, error));
		std::string method = message.StringAt("method");
		methods.push_back(method.empty() ? "answer" : method);
		if (messages != nullptr)
			messages->push_back(message);
	}
	return methods;
}


static std::string
Joined(const std::vector<std::string>& strings)
{
	std::string text;
	for (const std::string& string : strings)
		text += (text.empty() ? "" : ", ") + string;
	return text;
}


static JsonValue
ObjectWith(const std::string& key, const JsonValue& value)
{
	JsonValue object = JsonValue::Object();
	object.Set(key, value);
	return object;
}


// Has the mock send the client the request method with params and returns
// what the client answered, as the mock reports it.
static std::string
ForwardRequest(LspSession& session, EventLog& events,
	const std::string& method, const JsonValue& params)
{
	static int sCount = 0;
	std::string name = "forwarded " + std::to_string(++sCount) + ": ";
	JsonValue request = ObjectWith("method", JsonValue::String(method));
	if (!params.IsNull())
		request.Set("params", params);
	CPPUNIT_ASSERT(session.SendRequest("mock/request", request,
		[&events, name](const JsonValue& result, const LspError* error) {
			events.Add(name + (error != nullptr ? "error " + error->message
				: result.Serialize()));
		}) > 0);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(name, kTimeout));
	for (const std::string& line : events.Lines()) {
		if (line.compare(0, name.size(), name) == 0)
			return line.substr(name.size());
	}
	return std::string();
}


LspSessionTest::LspSessionTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
LspSessionTest::TestLifecycle()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionLifecycle");
	CPPUNIT_ASSERT(!directory.empty());
	std::string record = directory + "/record.jsonl";

	EventLog events;
	LspSession session;
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Stopped);
	StartSession(session, events,
		MockLspCommand(python, { "--record", record }), directory);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Ready);

	LspServerCapabilities capabilities = session.Capabilities();
	CPPUNIT_ASSERT_EQUAL(std::string("mock-lsp"), capabilities.serverName);
	CPPUNIT_ASSERT_EQUAL(std::string("1.0"), capabilities.serverVersion);
	CPPUNIT_ASSERT(
		capabilities.positionEncoding == LspPositionEncoding::Utf16);
	CPPUNIT_ASSERT(capabilities.textSync == LspTextSync::Full);
	CPPUNIT_ASSERT(capabilities.openClose);
	CPPUNIT_ASSERT(capabilities.save);
	CPPUNIT_ASSERT(capabilities.semanticTokensFull);
	CPPUNIT_ASSERT(capabilities.semanticTokensDelta);
	CPPUNIT_ASSERT(capabilities.tokenTypes == (std::vector<std::string>{
		"function", "variable", "keyword" }));
	CPPUNIT_ASSERT(capabilities.hover);
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("log: mock-lsp ready"));

	std::string error;
	CPPUNIT_ASSERT(!session.Start(MockLspCommand(python), directory, "test",
		error));
	CPPUNIT_ASSERT(!error.empty());

	session.Shutdown();
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Stopped);
	session.Shutdown();

	std::vector<std::string> states;
	for (const std::string& line : events.Lines()) {
		if (line.compare(0, 7, "state: ") == 0)
			states.push_back(line);
	}
	CPPUNIT_ASSERT_EQUAL(std::string("state: Starting , state: Ready , "
		"state: Stopped "), Joined(states));

	std::vector<JsonValue> messages;
	CPPUNIT_ASSERT_EQUAL(
		std::string("initialize, initialized, shutdown, exit"),
		Joined(RecordedMethods(record, &messages)));
	const JsonValue* params = messages[0].Find("params");
	CPPUNIT_ASSERT(params != nullptr);
	CPPUNIT_ASSERT_EQUAL(LspFileUri(directory), params->StringAt("rootUri"));
	CPPUNIT_ASSERT(params->NumberAt("processId") > 0);
}


// What is sent before the server answered "initialize" waits, and goes
// after "initialized", in order.
void
LspSessionTest::TestQueuesUntilReady()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionQueue");
	CPPUNIT_ASSERT(!directory.empty());
	std::string record = directory + "/record.jsonl";
	std::string path = directory + "/main.cpp";

	EventLog events;
	LspSession session;
	StartSession(session, events,
		MockLspCommand(python, { "--record", record }), directory);
	CPPUNIT_ASSERT(session.OpenDocument(path, "cpp", 1, "int x;\nERROR\n"));
	CPPUNIT_ASSERT(session.ChangeDocument(path, 2, "ERROR\n"));
	CPPUNIT_ASSERT(session.IsDocumentOpen(path));

	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"diagnostics: " + path + " v2 [0:0 42 found ERROR]"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"diagnostics: " + path + " v1 [1:0 42 found ERROR]"));
	session.Shutdown();
	CPPUNIT_ASSERT_EQUAL(std::string("initialize, initialized, "
		"textDocument/didOpen, textDocument/didChange, shutdown, exit"),
		Joined(RecordedMethods(record)));
}


// The mock counts characters in its position encoding; the conversion
// gets the same byte offset from either.
void
LspSessionTest::TestDiagnosticPositions()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionPositions");
	CPPUNIT_ASSERT(!directory.empty());
	std::string path = directory + "/text.cpp";

	// ERROR is at byte 5, UTF-16 unit 4.
	std::string line = "  \xc3\xa9 ERROR";
	const struct {
		std::vector<std::string>	arguments;
		LspPositionEncoding			encoding;
		int32_t						character;
	} kCases[] = {
		{ {}, LspPositionEncoding::Utf16, 4 },
		{ { "--encoding", "utf-16" }, LspPositionEncoding::Utf16, 4 },
		{ { "--encoding", "utf-8" }, LspPositionEncoding::Utf8, 5 }
	};
	for (const auto& testCase : kCases) {
		EventLog events;
		LspSession session;
		StartSession(session, events,
			MockLspCommand(python, testCase.arguments), directory);
		CPPUNIT_ASSERT_MESSAGE(events.Text(),
			session.WaitUntilReady(kTimeout));
		LspPositionEncoding encoding
			= session.Capabilities().positionEncoding;
		CPPUNIT_ASSERT(encoding == testCase.encoding);

		CPPUNIT_ASSERT(session.OpenDocument(path, "cpp", 3,
			"first\n" + line + "\n"));
		std::string expected = "diagnostics: " + path + " v3 [1:"
			+ std::to_string(testCase.character) + " 42 found ERROR]";
		CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(expected));
		CPPUNIT_ASSERT_EQUAL(testCase.character,
			LspCharacterFromByte(line, 5, encoding));
		CPPUNIT_ASSERT_EQUAL((size_t)5,
			LspByteFromCharacter(line, testCase.character, encoding));
	}
}


void
LspSessionTest::TestDocumentRules()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionDocuments");
	CPPUNIT_ASSERT(!directory.empty());
	std::string record = directory + "/record.jsonl";
	std::string open = directory + "/open.cpp";
	std::string other = directory + "/other.cpp";

	EventLog events;
	LspSession session;
	// Nothing is open before the start.
	CPPUNIT_ASSERT(!session.OpenDocument(open, "cpp", 1, ""));
	StartSession(session, events,
		MockLspCommand(python, { "--record", record }), directory);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));

	CPPUNIT_ASSERT(session.OpenDocument(open, "cpp", 1, "int a;\n"));
	CPPUNIT_ASSERT(!session.OpenDocument(open, "cpp", 2, "int b;\n"));
	CPPUNIT_ASSERT(!session.ChangeDocument(other, 2, ""));
	CPPUNIT_ASSERT(!session.SaveDocument(other, ""));
	CPPUNIT_ASSERT(!session.CloseDocument(other));
	CPPUNIT_ASSERT(session.IsDocumentOpen(open));
	CPPUNIT_ASSERT(!session.IsDocumentOpen(other));
	CPPUNIT_ASSERT(session.SaveDocument(open, "int a;\n"));
	CPPUNIT_ASSERT(session.CloseDocument(open));
	CPPUNIT_ASSERT(!session.IsDocumentOpen(open));
	CPPUNIT_ASSERT(!session.CloseDocument(open));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("diagnostics: " + open + " v-"));

	session.Shutdown();
	CPPUNIT_ASSERT(!session.OpenDocument(open, "cpp", 3, ""));
	std::vector<JsonValue> messages;
	CPPUNIT_ASSERT_EQUAL(std::string("initialize, initialized, "
		"textDocument/didOpen, textDocument/didSave, textDocument/didClose, "
		"shutdown, exit"), Joined(RecordedMethods(record, &messages)));

	const JsonValue* document = messages[2].Find("params")
		->Find("textDocument");
	CPPUNIT_ASSERT_EQUAL(LspFileUri(open), document->StringAt("uri"));
	CPPUNIT_ASSERT_EQUAL(std::string("cpp"), document->StringAt("languageId"));
	CPPUNIT_ASSERT_EQUAL(1.0, document->NumberAt("version"));
	CPPUNIT_ASSERT_EQUAL(std::string("int a;\n"), document->StringAt("text"));
}


// A server without document synchronization is not sent the documents,
// but the session still knows which are open.
void
LspSessionTest::TestLeavesOutUnwantedNotifications()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionNoSync");
	CPPUNIT_ASSERT(!directory.empty());
	std::string record = directory + "/record.jsonl";
	std::string path = directory + "/a.cpp";

	EventLog events;
	LspSession session;
	StartSession(session, events,
		MockLspCommand(python, { "--record", record, "--sync", "none" }),
		directory);
	// Queued before the server said so; left out all the same.
	CPPUNIT_ASSERT(session.OpenDocument(path, "cpp", 1, "main\n"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT(!session.Capabilities().openClose);
	CPPUNIT_ASSERT(session.ChangeDocument(path, 2, "main main\n"));
	CPPUNIT_ASSERT(session.SaveDocument(path, "main main\n"));
	CPPUNIT_ASSERT(session.IsDocumentOpen(path));

	// The server does not know the document.
	CPPUNIT_ASSERT(session.RequestSemanticTokens(path,
		[&events](const std::vector<uint32_t>& data, const std::string&,
			const LspError* error) {
			events.Add("tokens: " + (error != nullptr
				? "error " + std::to_string(error->code)
				: std::to_string(data.size())));
		}) > 0);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("tokens: error "
		+ std::to_string(kLspInvalidParams)));
	CPPUNIT_ASSERT(session.CloseDocument(path));

	session.Shutdown();
	CPPUNIT_ASSERT_EQUAL(std::string("initialize, initialized, "
		"textDocument/semanticTokens/full, shutdown, exit"),
		Joined(RecordedMethods(record)));
	CPPUNIT_ASSERT_EQUAL((size_t)0, events.Count("diagnostics: "));
}


void
LspSessionTest::TestSemanticTokens()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionTokens");
	CPPUNIT_ASSERT(!directory.empty());
	std::string path = directory + "/main.cpp";

	EventLog events;
	LspSession session;
	LspSession::SemanticTokensHandler handler
		= [&events](const std::vector<uint32_t>& data,
			const std::string& resultId, const LspError* error) {
			std::string text = "tokens: ";
			if (error != nullptr)
				text += "error " + error->message;
			else
				text += resultId;
			for (uint32_t value : data)
				text += " " + std::to_string(value);
			events.Add(text);
		};

	StartSession(session, events, MockLspCommand(python), directory);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT_EQUAL((int64_t)-1,
		session.RequestSemanticTokens(path, handler));

	CPPUNIT_ASSERT(session.OpenDocument(path, "cpp", 1,
		"int main()\n  main();\n"));
	CPPUNIT_ASSERT(session.RequestSemanticTokens(path, handler) > 0);
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("tokens: 1 0 4 4 0 1 1 2 4 0 1"));

	session.Shutdown();
	CPPUNIT_ASSERT_EQUAL((int64_t)-1,
		session.RequestSemanticTokens(path, handler));
}


void
LspSessionTest::TestAnswersServerRequests()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionRequests");
	CPPUNIT_ASSERT(!directory.empty());

	EventLog events;
	LspSession session;
	StartSession(session, events, MockLspCommand(python), directory);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));

	JsonValue items = JsonValue::Array();
	items.Append(ObjectWith("section", JsonValue::String("clangd")));
	items.Append(JsonValue::Object());
	CPPUNIT_ASSERT_EQUAL(std::string("{\"result\":[null,null]}"),
		ForwardRequest(session, events, "workspace/configuration",
			ObjectWith("items", items)));

	std::string name = directory.substr(directory.rfind('/') + 1);
	CPPUNIT_ASSERT_EQUAL("{\"result\":[{\"uri\":\"" + LspFileUri(directory)
		+ "\",\"name\":\"" + name + "\"}]}",
		ForwardRequest(session, events, "workspace/workspaceFolders",
			JsonValue()));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"result\":null}"),
		ForwardRequest(session, events, "window/workDoneProgress/create",
			ObjectWith("token", JsonValue::String("t"))));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"result\":null}"),
		ForwardRequest(session, events, "client/registerCapability",
			JsonValue::Object()));
	std::string applied = ForwardRequest(session, events,
		"workspace/applyEdit", JsonValue::Object());
	CPPUNIT_ASSERT_MESSAGE(applied,
		Contains(applied, "{\"result\":{\"applied\":false"));
	std::string unknown = ForwardRequest(session, events, "custom/unknown",
		JsonValue());
	CPPUNIT_ASSERT_MESSAGE(unknown, Contains(unknown, "-32601"));
}


void
LspSessionTest::TestRefusedInitialize()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionRefused");
	CPPUNIT_ASSERT(!directory.empty());

	EventLog events;
	LspSession session;
	StartSession(session, events,
		MockLspCommand(python, { "--fail-initialize" }), directory);
	CPPUNIT_ASSERT(!session.WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Failed);
	std::string reason = session.FailureReason();
	CPPUNIT_ASSERT_MESSAGE(reason, Contains(reason,
		"the language server refused to start: mock-lsp refuses to start"));
	CPPUNIT_ASSERT(!session.OpenDocument(directory + "/a.cpp", "cpp", 1,
		""));
	CPPUNIT_ASSERT_EQUAL((int64_t)-1, session.SendRequest("mock/echo",
		JsonValue(), LspClient::ResponseHandler()));

	// The failure is reported once; the server's exit does not replace it.
	session.Shutdown();
	CPPUNIT_ASSERT_EQUAL((size_t)1, events.Count("state: Failed"));
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Stopped);
}


void
LspSessionTest::TestUnexpectedExit()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;
	std::string directory = FreshDirectory("LspSessionExit");
	CPPUNIT_ASSERT(!directory.empty());

	EventLog events;
	LspSession session;
	StartSession(session, events, MockLspCommand(python), directory);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));
	session.SendRequest("mock/exit", ObjectWith("code", JsonValue::Number(5)),
		LspClient::ResponseHandler());
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("state: Failed"));
	std::string reason = session.FailureReason();
	CPPUNIT_ASSERT_MESSAGE(reason,
		Contains(reason, "the language server exited unexpectedly (status 5)"));
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Failed);

	// A failed session starts again.
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, session.Start(MockLspCommand(python),
		directory, "test", error));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), session.WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT_EQUAL(std::string(), session.FailureReason());
}


// A server that is not installed fails the session with the reason.
void
LspSessionTest::TestMissingServer()
{
	std::string directory = FreshDirectory("LspSessionMissing");
	CPPUNIT_ASSERT(!directory.empty());

	Command command;
	command.workingDirectory = directory;
	command.arguments = { "hilo-no-such-language-server" };
	EventLog events;
	LspSession session;
	StartSession(session, events, command, directory);
	CPPUNIT_ASSERT(!session.WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Failed);
	std::string reason = session.FailureReason();
	CPPUNIT_ASSERT_MESSAGE(reason, Contains(reason, "(status 127)"));
	CPPUNIT_ASSERT_MESSAGE(reason,
		Contains(reason, "cannot execute 'hilo-no-such-language-server'"));
}


// The real clangd, when it is installed, on a scratch project whose source
// compiles only with the define and the include directory of its project:
// clangd must have read them from compile_commands.json.
void
LspSessionTest::TestWithClangd()
{
	const char* pathVariable = getenv("PATH");
	std::string executable;
	const LanguageServer* server = FindLanguageServer("cpp",
		pathVariable != nullptr ? pathVariable : "", &executable);
	if (server == nullptr || server->name != "clangd") {
		std::cout << "note: clangd is not on the PATH, skipping the clangd "
			"integration test" << std::endl;
		return;
	}

	std::string directory = FreshDirectory("LspSessionClangd");
	CPPUNIT_ASSERT(!directory.empty());
	CPPUNIT_ASSERT_EQUAL(0, system(("mkdir -p '" + directory + "/include' '"
		+ directory + "/src'").c_str()));
	std::ofstream(directory + "/include/Shared.h")
		<< "#pragma once\nint SharedValue();\n";
	std::string path = directory + "/src/main.cpp";
	std::string text = "#include \"Shared.h\"\n"
		"#ifndef HILO_FROM_PROJECT\n"
		"#error the project's flags did not reach clangd\n"
		"#endif\n"
		"int main()\n"
		"{\n"
		"\treturn SharedValue();\n"
		"}\n";
	std::ofstream(path) << text;

	Project project;
	project.name = "ClangdProbe";
	project.directory = directory;
	project.configurations.push_back(Configuration{ "Debug",
		{ { "OPTIMIZE", "0" }, { "DEBUG", "1" } } });
	Target target;
	target.name = "Probe";
	target.type = TargetType::CommandLineTool;
	target.sources = { "src/main.cpp" };
	target.includePaths = { "include" };
	target.settings = { { "DEFINES", "HILO_FROM_PROJECT" } };
	project.targets.push_back(target);
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompilationDatabase(project, "Debug",
		error));

	const std::chrono::seconds kClangdTimeout(60);
	EventLog events;
	LspSession session;
	StartSession(session, events,
		LanguageServerCommand(*server, executable, directory), directory);
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		session.WaitUntilReady(kClangdTimeout));
	LspServerCapabilities capabilities = session.Capabilities();
	CPPUNIT_ASSERT_MESSAGE(capabilities.serverName,
		Contains(capabilities.serverName, "clangd"));
	CPPUNIT_ASSERT(capabilities.openClose);
	CPPUNIT_ASSERT(capabilities.textSync != LspTextSync::None);
	CPPUNIT_ASSERT(capabilities.semanticTokensFull);
	CPPUNIT_ASSERT(!capabilities.tokenTypes.empty());

	// Clean with the project's flags.
	CPPUNIT_ASSERT(session.OpenDocument(path, "cpp", 1, text));
	std::string clean = "diagnostics: " + path + " v1";
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor(clean, kClangdTimeout));
	for (const std::string& line : events.Lines()) {
		if (Contains(line, clean))
			CPPUNIT_ASSERT_EQUAL(clean, line);
	}

	// An error, at the line and column clangd gives it (line 7, after the
	// tab and "return ").
	std::string broken = text;
	broken.replace(broken.find("SharedValue();\n}"), 11, "undeclaredName");
	CPPUNIT_ASSERT(session.ChangeDocument(path, 2, broken));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("diagnostics: "
		+ path + " v2 [6:8 undeclared_var_use Use of undeclared identifier "
		"'undeclaredName'", kClangdTimeout));

	CPPUNIT_ASSERT(session.RequestSemanticTokens(path,
		[&events](const std::vector<uint32_t>& data, const std::string&,
			const LspError* error) {
			events.Add("tokens: " + (error != nullptr
				? "error " + error->message
				: std::to_string(data.size() / 5)));
		}) > 0);
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("tokens: ", kClangdTimeout));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.Count("tokens: error") == 0);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.Count("tokens: 0") == 0);

	// Hover, definition and completion inside "SharedValue" (after "Shar")
	// on line 7 of the clean text: the declaration is on line 2 of the
	// header.
	CPPUNIT_ASSERT(capabilities.hover && capabilities.definition
		&& capabilities.completion);
	CPPUNIT_ASSERT(session.ChangeDocument(path, 3, text));
	const JsonValue params = LspTextDocumentPositionParams(path,
		LspPositionFromOffset(text, text.find("SharedValue();") + 4,
			capabilities.positionEncoding));
	CPPUNIT_ASSERT(session.SendRequest("textDocument/hover", params,
		[&events](const JsonValue& result, const LspError*) {
			events.Add("hover: " + ParseLspHover(result));
		}) > 0);
	CPPUNIT_ASSERT(session.SendRequest("textDocument/definition", params,
		[&events](const JsonValue& result, const LspError*) {
			for (const LspLocation& location : ParseLspLocations(result)) {
				events.Add("definition: " + location.path + ":"
					+ std::to_string(location.range.start.line));
			}
		}) > 0);
	CPPUNIT_ASSERT(session.SendRequest("textDocument/completion", params,
		[&events](const JsonValue& result, const LspError*) {
			for (const LspCompletionItem& item : ParseLspCompletion(result))
				events.Add("completion: " + item.text);
		}) > 0);
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("definition: " + directory + "/include/Shared.h:1",
			kClangdTimeout));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("completion: SharedValue", kClangdTimeout));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("hover: ", kClangdTimeout));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.Count("int SharedValue()") == 1);

	session.Shutdown(std::chrono::seconds(5));
	CPPUNIT_ASSERT(session.CurrentState() == LspSession::State::Stopped);
	CPPUNIT_ASSERT_EQUAL((size_t)0, events.Count("state: Failed"));
}


CppUnit::Test*
LspSessionTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("LspSessionTest");
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"Lifecycle", &LspSessionTest::TestLifecycle));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"QueuesUntilReady", &LspSessionTest::TestQueuesUntilReady));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"DiagnosticPositions", &LspSessionTest::TestDiagnosticPositions));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"DocumentRules", &LspSessionTest::TestDocumentRules));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"LeavesOutUnwantedNotifications",
		&LspSessionTest::TestLeavesOutUnwantedNotifications));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"SemanticTokens", &LspSessionTest::TestSemanticTokens));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"AnswersServerRequests", &LspSessionTest::TestAnswersServerRequests));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"RefusedInitialize", &LspSessionTest::TestRefusedInitialize));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"UnexpectedExit", &LspSessionTest::TestUnexpectedExit));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"MissingServer", &LspSessionTest::TestMissingServer));
	suite->addTest(new CppUnit::TestCaller<LspSessionTest>(
		"WithClangd", &LspSessionTest::TestWithClangd));
	return suite;
}
