/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LanguageServerPoolTest.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <sys/stat.h>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "LanguageServerPool.h"
#include "LspTestSupport.h"


using namespace HiLo;
using namespace HiLoTest;


static const std::chrono::seconds kTimeout(10);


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


// A scratch project directory with bin/clangd, a script that runs the mock
// server, recording to record.jsonl; empty without python3.
struct MockClangd {
	std::string		directory;
	std::string		bin;
	std::string		record;

	explicit MockClangd(const std::string& name)
	{
		const std::string python = PythonPath();
		if (python.empty()) {
			std::cout << "note: python3 is not on the PATH, skipping a test "
				"against tools/mock-lsp-server.py" << std::endl;
			return;
		}
		directory = FreshDirectory(name);
		CPPUNIT_ASSERT(!directory.empty());
		bin = directory + "/bin";
		record = directory + "/record.jsonl";
		CPPUNIT_ASSERT_EQUAL(0, mkdir(bin.c_str(), 0755));
		const std::string script = bin + "/clangd";
		std::ofstream(script) << "#!/bin/sh\nexec '" << python << "' '"
			<< SourcePath("tools/mock-lsp-server.py") << "' --record '"
			<< record << "' \"$@\"\n";
		CPPUNIT_ASSERT_EQUAL(0, chmod(script.c_str(), 0755));
	}

	bool Ready() const
	{
		return !directory.empty();
	}

	// How many recorded messages have the method.
	size_t Count(const std::string& method) const
	{
		return Occurrences("\"method\": \"" + method + "\"");
	}

	size_t Occurrences(const std::string& part) const
	{
		std::istringstream lines(ReadTextFile(record));
		std::string line;
		size_t count = 0;
		while (std::getline(lines, line)) {
			if (Contains(line, part))
				count++;
		}
		return count;
	}
};


// The handlers add "diagnostics: <server> <file name> v<version>
// n=<count>" and "state: <server> <state>".
static LanguageServerPool::Handlers
RecordingHandlers(EventLog& events)
{
	LanguageServerPool::Handlers handlers;
	handlers.diagnostics = [&events](const std::string& server,
		const LspPublishedDiagnostics& published) {
		const std::string name
			= published.path.substr(published.path.rfind('/') + 1);
		events.Add("diagnostics: " + server + " " + name + " v"
			+ (published.hasVersion ? std::to_string(published.version) : "-")
			+ " n=" + std::to_string(published.diagnostics.size()));
	};
	handlers.state = [&events](const std::string& server,
		LspSession::State state, const std::string&) {
		events.Add("state: " + server + " " + StateName(state));
	};
	return handlers;
}


LanguageServerPoolTest::LanguageServerPoolTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// The documents of a language share one server; versions grow with each
// change, an Open() of an open document included.
void
LanguageServerPoolTest::TestSharesServerAndCountsVersions()
{
	MockClangd clangd("LanguageServerPoolShares");
	if (!clangd.Ready())
		return;

	EventLog events;
	LanguageServerPool pool(RecordingHandlers(events), "test");
	CPPUNIT_ASSERT(pool.SetRoot(clangd.directory));
	CPPUNIT_ASSERT(!pool.SetRoot(clangd.directory));
	CPPUNIT_ASSERT_EQUAL(clangd.directory, pool.Root());
	pool.SetPathVariable(clangd.bin);

	const std::string source = clangd.directory + "/main.cpp";
	const std::string header = clangd.directory + "/main.h";
	std::string message;
	CPPUNIT_ASSERT_MESSAGE(message, pool.Open(source, "ERROR\n", message));
	CPPUNIT_ASSERT_MESSAGE(message, pool.Open(header, "int x;\n", message));
	CPPUNIT_ASSERT(pool.SessionFor(source) != nullptr);
	CPPUNIT_ASSERT(pool.SessionFor(source) == pool.SessionFor(header));
	CPPUNIT_ASSERT(pool.SessionFor(source) == pool.SessionNamed("clangd"));
	CPPUNIT_ASSERT_EQUAL((int64_t)1, pool.Version(source));

	CPPUNIT_ASSERT(pool.Change(source, "x\n", message));
	CPPUNIT_ASSERT_EQUAL((int64_t)2, pool.Version(source));
	CPPUNIT_ASSERT(pool.Open(source, "ERROR\nERROR\n", message));
	CPPUNIT_ASSERT_EQUAL((int64_t)3, pool.Version(source));
	CPPUNIT_ASSERT(pool.Save(source, "ERROR\nERROR\n"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("diagnostics: clangd main.cpp v3 n=2", kTimeout));

	CPPUNIT_ASSERT(pool.Close(header));
	CPPUNIT_ASSERT(!pool.Close(header));
	CPPUNIT_ASSERT_EQUAL((int64_t)-1, pool.Version(header));
	CPPUNIT_ASSERT(pool.SessionFor(header) == nullptr);
	CPPUNIT_ASSERT(!pool.Save(header, ""));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("diagnostics: clangd main.h v- n=0", kTimeout));

	pool.ShutdownAll();
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("initialize"));
	CPPUNIT_ASSERT_EQUAL((size_t)2, clangd.Count("textDocument/didOpen"));
	CPPUNIT_ASSERT_EQUAL((size_t)2, clangd.Count("textDocument/didChange"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("textDocument/didSave"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("textDocument/didClose"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("exit"));
	CPPUNIT_ASSERT_EQUAL((int64_t)-1, pool.Version(source));
}


void
LanguageServerPoolTest::TestSkipsAndHints()
{
	EventLog events;
	const std::string directory = FreshDirectory("LanguageServerPoolHints");
	CPPUNIT_ASSERT(!directory.empty());
	const std::string empty = directory + "/bin";
	CPPUNIT_ASSERT_EQUAL(0, mkdir(empty.c_str(), 0755));

	LanguageServerPool pool(RecordingHandlers(events), "test");
	pool.SetPathVariable(empty);
	std::string message = "unchanged";
	// No project: nothing starts, nothing is said.
	CPPUNIT_ASSERT(!pool.Open(directory + "/a.cpp", "", message));
	CPPUNIT_ASSERT_EQUAL(std::string(), message);

	CPPUNIT_ASSERT(pool.SetRoot(directory));
	CPPUNIT_ASSERT(!pool.Open(directory + "/notes.md", "", message));
	CPPUNIT_ASSERT_EQUAL(std::string(), message);
	CPPUNIT_ASSERT(!pool.Open(directory + "/tool.py", "", message));
	CPPUNIT_ASSERT_MESSAGE(message, Contains(message, "pylsp"));
	// Once per language.
	CPPUNIT_ASSERT(!pool.Change(directory + "/other.py", "", message));
	CPPUNIT_ASSERT_EQUAL(std::string(), message);
	CPPUNIT_ASSERT(!pool.Open(directory + "/a.cpp", "", message));
	CPPUNIT_ASSERT_MESSAGE(message, Contains(message, "llvm17_clang"));
	CPPUNIT_ASSERT_EQUAL((int64_t)-1, pool.Version(directory + "/a.cpp"));

	// A new project says it again.
	CPPUNIT_ASSERT(pool.SetRoot(directory + "/bin"));
	CPPUNIT_ASSERT(!pool.Open(directory + "/tool.py", "", message));
	CPPUNIT_ASSERT_MESSAGE(message, Contains(message, "pylsp"));
	CPPUNIT_ASSERT(events.Lines().empty());
}


// A server chosen in the settings takes the place of the known one, found
// by its path although the PATH has nothing; a chosen server that is not
// there gives its own hint.
void
LanguageServerPoolTest::TestChosenServers()
{
	MockClangd clangd("LanguageServerPoolChosen");
	if (!clangd.Ready())
		return;

	EventLog events;
	LanguageServerPool pool(RecordingHandlers(events), "test");
	pool.SetRoot(clangd.directory);
	pool.SetPathVariable(clangd.directory + "/nothing");
	const std::string source = clangd.directory + "/main.cpp";
	std::string message;
	CPPUNIT_ASSERT(!pool.Open(source, "", message));
	CPPUNIT_ASSERT_MESSAGE(message, Contains(message, "llvm17_clang"));

	const std::map<std::string, std::string> commands = {
		{ "cpp", clangd.bin + "/clangd --chosen" },
		{ "python", "hilo-no-such-python-server" } };
	CPPUNIT_ASSERT(pool.SetServerCommands(commands));
	CPPUNIT_ASSERT(!pool.SetServerCommands(commands));
	std::string executable;
	CPPUNIT_ASSERT(pool.FindServer("c", executable) != nullptr);
	CPPUNIT_ASSERT_EQUAL(clangd.bin + "/clangd", executable);
	CPPUNIT_ASSERT_MESSAGE(message, pool.Open(source, "ERROR\n", message));
	CPPUNIT_ASSERT(pool.SessionNamed("clangd") != nullptr);
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("diagnostics: clangd main.cpp v1 n=1", kTimeout));

	CPPUNIT_ASSERT(!pool.Open(clangd.directory + "/tool.py", "", message));
	CPPUNIT_ASSERT_MESSAGE(message,
		Contains(message, "hilo-no-such-python-server was not found"));
	CPPUNIT_ASSERT(pool.FindServer("python", executable) != nullptr);
	CPPUNIT_ASSERT(executable.empty());

	// Back to the known servers: the chosen one is shut down.
	CPPUNIT_ASSERT(pool.SetServerCommands({}));
	CPPUNIT_ASSERT(pool.SessionNamed("clangd") == nullptr);
	CPPUNIT_ASSERT(pool.FindServer("cpp", executable) == nullptr);
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("initialize"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("exit"));
}


// A server that exits is started again by the next change of one of its
// documents, at most kMaxRestarts times.
void
LanguageServerPoolTest::TestRestartsFailedServer()
{
	MockClangd clangd("LanguageServerPoolRestarts");
	if (!clangd.Ready())
		return;

	EventLog events;
	LanguageServerPool pool(RecordingHandlers(events), "test");
	pool.SetRoot(clangd.directory);
	pool.SetPathVariable(clangd.bin);
	const std::string source = clangd.directory + "/main.cpp";
	const std::string other = clangd.directory + "/other.cpp";
	std::string message;
	CPPUNIT_ASSERT(pool.Open(source, "ERROR\n", message));
	CPPUNIT_ASSERT(pool.Open(other, "", message));

	JsonValue exit = JsonValue::Object();
	exit.Set("code", JsonValue::Number(3));
	for (int round = 1; round <= LanguageServerPool::kMaxRestarts; round++) {
		CPPUNIT_ASSERT(pool.SessionFor(source)->WaitUntilReady(kTimeout));
		pool.SessionFor(source)->SendRequest("mock/exit", exit,
			LspClient::ResponseHandler());
		CPPUNIT_ASSERT_MESSAGE(events.Text(),
			events.WaitForOccurrences("state: clangd Failed", round, kTimeout));
		CPPUNIT_ASSERT(pool.SessionFor(source)->CurrentState()
			== LspSession::State::Failed);

		// The change restarts the server and opens the document again.
		const std::string text = std::string("ERROR\n") + (round == 1
			? "ERROR\n" : "");
		CPPUNIT_ASSERT_MESSAGE(message, pool.Change(source, text, message));
		// Ready once the server read "initialize" and recorded it.
		CPPUNIT_ASSERT(pool.SessionFor(source)->WaitUntilReady(kTimeout));
		CPPUNIT_ASSERT_EQUAL((size_t)round + 1, clangd.Count("initialize"));
	}
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("diagnostics: clangd main.cpp v2 n=2", kTimeout));
	// The other document was not sent to the new sessions yet.
	CPPUNIT_ASSERT_EQUAL((int64_t)-1, pool.Version(other));

	// Once more, and the server stays failed, which is said once.
	CPPUNIT_ASSERT(pool.SessionFor(source)->WaitUntilReady(kTimeout));
	pool.SessionFor(source)->SendRequest("mock/exit", exit,
		LspClient::ResponseHandler());
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitForOccurrences(
		"state: clangd Failed", LanguageServerPool::kMaxRestarts + 1,
		kTimeout));
	CPPUNIT_ASSERT(!pool.Change(source, "", message));
	CPPUNIT_ASSERT_MESSAGE(message, Contains(message, "clangd failed 4 times"));
	CPPUNIT_ASSERT(!pool.Change(source, "", message));
	CPPUNIT_ASSERT_EQUAL(std::string(), message);
	CPPUNIT_ASSERT_EQUAL((size_t)LanguageServerPool::kMaxRestarts + 1,
		clangd.Count("initialize"));
}


void
LanguageServerPoolTest::TestNewRootShutsDown()
{
	MockClangd clangd("LanguageServerPoolRoot");
	if (!clangd.Ready())
		return;

	EventLog events;
	LanguageServerPool pool(RecordingHandlers(events), "test");
	pool.SetRoot(clangd.directory);
	pool.SetPathVariable(clangd.bin);
	const std::string source = clangd.directory + "/main.cpp";
	std::string message;
	CPPUNIT_ASSERT(pool.Open(source, "", message));
	CPPUNIT_ASSERT(pool.SessionFor(source)->WaitUntilReady(kTimeout));

	CPPUNIT_ASSERT(pool.SetRoot(clangd.bin));
	CPPUNIT_ASSERT(pool.SessionFor(source) == nullptr);
	CPPUNIT_ASSERT(pool.SessionNamed("clangd") == nullptr);
	CPPUNIT_ASSERT_EQUAL((int64_t)-1, pool.Version(source));
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("shutdown"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, clangd.Count("exit"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("state: clangd Stopped", kTimeout));

	// The new project starts its own server.
	CPPUNIT_ASSERT(pool.Open(source, "", message));
	CPPUNIT_ASSERT_EQUAL((int64_t)1, pool.Version(source));
	CPPUNIT_ASSERT(pool.SessionFor(source)->WaitUntilReady(kTimeout));
	CPPUNIT_ASSERT_EQUAL(clangd.Occurrences("\"rootUri\": \""
		+ LspFileUri(clangd.bin) + "\""), (size_t)1);
}


CppUnit::Test*
LanguageServerPoolTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("LanguageServerPoolTest");
	suite->addTest(new CppUnit::TestCaller<LanguageServerPoolTest>(
		"SharesServerAndCountsVersions",
		&LanguageServerPoolTest::TestSharesServerAndCountsVersions));
	suite->addTest(new CppUnit::TestCaller<LanguageServerPoolTest>(
		"SkipsAndHints", &LanguageServerPoolTest::TestSkipsAndHints));
	suite->addTest(new CppUnit::TestCaller<LanguageServerPoolTest>(
		"RestartsFailedServer",
		&LanguageServerPoolTest::TestRestartsFailedServer));
	suite->addTest(new CppUnit::TestCaller<LanguageServerPoolTest>(
		"NewRootShutsDown", &LanguageServerPoolTest::TestNewRootShutsDown));
	suite->addTest(new CppUnit::TestCaller<LanguageServerPoolTest>(
		"ChosenServers", &LanguageServerPoolTest::TestChosenServers));
	return suite;
}
