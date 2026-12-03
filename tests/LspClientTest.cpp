/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspClientTest.h"

#include <chrono>
#include <iostream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "LspClient.h"
#include "LspTestSupport.h"


using namespace HiLo;
using namespace HiLoTest;


static const std::chrono::seconds kTimeout(10);


// python3, or empty after a note that the test does not run.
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


// Starts the mock with the client's handlers writing to events: "log: ",
// "notification: <method> <params>", "exit: <status>".
static void
StartMock(LspClient& client, EventLog& events, const std::string& python,
	const std::vector<std::string>& arguments = {})
{
	client.SetLogHandler([&events](const std::string& line) {
		events.Add("log: " + line);
	});
	client.SetNotificationHandler(
		[&events](const std::string& method, const JsonValue& params) {
			events.Add("notification: " + method + " " + params.Serialize());
		});
	client.SetExitHandler([&events](int status) {
		events.Add("exit: " + std::to_string(status));
	});
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		client.Start(MockLspCommand(python, arguments), error));
}


// A response handler that adds "<name>: <result>" or
// "<name>: error <code> <message>" to events.
static LspClient::ResponseHandler
Record(EventLog& events, const std::string& name)
{
	return [&events, name](const JsonValue& result, const LspError* error) {
		if (error != nullptr) {
			events.Add(name + ": error " + std::to_string(error->code) + " "
				+ error->message);
		} else
			events.Add(name + ": " + result.Serialize());
	};
}


static JsonValue
ObjectWith(const std::string& key, const JsonValue& value)
{
	JsonValue object = JsonValue::Object();
	object.Set(key, value);
	return object;
}


LspClientTest::LspClientTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
LspClientTest::TestRequestsAndNotifications()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	LspClient client;
	StartMock(client, events, python);
	CPPUNIT_ASSERT(client.IsRunning());

	JsonValue params = ObjectWith("text",
		JsonValue::String("caf\xc3\xa9 \"quoted\""));
	int64_t first = client.SendRequest("mock/echo", params,
		Record(events, "echo"));
	int64_t second = client.SendRequest("mock/notify",
		ObjectWith("n", JsonValue::Number(5)), Record(events, "notify"));
	int64_t third = client.SendRequest("no/such/method", JsonValue(),
		Record(events, "unknown"));
	CPPUNIT_ASSERT(first > 0);
	CPPUNIT_ASSERT(second > first);
	CPPUNIT_ASSERT(third > second);

	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("unknown: "));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"echo: {\"text\":\"caf\xc3\xa9 \\\"quoted\\\"\"}"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("notification: mock/notification {\"n\":5}"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("notify: null"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"unknown: error -32601 method not found: no/such/method"));
	CPPUNIT_ASSERT_EQUAL((size_t)0, client.PendingCount());

	// A notification has no answer; the server just reads it.
	CPPUNIT_ASSERT(client.SendNotification("mock/ignored", JsonValue()));
	client.Stop();
	CPPUNIT_ASSERT(!client.IsRunning());
}


void
LspClientTest::TestAnswersServerRequests()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	LspClient client;
	client.SetRequestHandler([&events](const std::string& method,
			const JsonValue& params, JsonValue& result, LspError& error) {
		events.Add("request: " + method + " " + params.Serialize());
		if (method == "test/known") {
			result = ObjectWith("answer", JsonValue::Number(42));
			return true;
		}
		if (method == "test/refused") {
			error.code = kLspInvalidParams;
			error.message = "not like this";
			return true;
		}
		return false;
	});
	StartMock(client, events, python);

	JsonValue known = ObjectWith("method", JsonValue::String("test/known"));
	known.Set("params", ObjectWith("x", JsonValue::Number(1)));
	client.SendRequest("mock/request", known, Record(events, "known"));
	client.SendRequest("mock/request",
		ObjectWith("method", JsonValue::String("test/refused")),
		Record(events, "refused"));
	client.SendRequest("mock/request",
		ObjectWith("method", JsonValue::String("test/other")),
		Record(events, "other"));

	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("other: "));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"known: {\"result\":{\"answer\":42}}"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("refused: "
		"{\"error\":{\"code\":-32602,\"message\":\"not like this\"}}"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("other: "
		"{\"error\":{\"code\":-32601,\"message\":\"method not found: "
		"test/other\"}}"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("request: test/known {\"x\":1}"));
	// No params: the handler gets null.
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("request: test/other null"));
}


// A server that writes much to stderr, before and while it answers, and a
// large message in many reads.
void
LspClientTest::TestKeepsStderrApart()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	std::string large(300000, 'y');
	LspClient client;
	StartMock(client, events, python, { "--stderr-lines", "2000" });

	client.SendRequest("mock/stderr", ObjectWith("lines",
		JsonValue::Number(2000)), Record(events, "stderr"));
	client.SendRequest("mock/big", ObjectWith("size",
		JsonValue::Number(1000000)), [&events](const JsonValue& result,
			const LspError* error) {
		events.Add("big: " + (error != nullptr ? error->message
			: std::to_string(result.AsString().size())));
	});
	client.SendRequest("mock/echo", ObjectWith("large",
		JsonValue::String(large)), [&events, &large](const JsonValue& result,
			const LspError*) {
		events.Add(std::string("echo: ")
			+ (result.StringAt("large") == large ? "same" : "different"));
	});

	CPPUNIT_ASSERT(events.WaitFor("echo: ", kTimeout));
	CPPUNIT_ASSERT(events.WaitFor("echo: same", kTimeout));
	CPPUNIT_ASSERT(events.WaitFor("big: 1000000", kTimeout));
	CPPUNIT_ASSERT(events.WaitFor("stderr: null", kTimeout));
	CPPUNIT_ASSERT(events.WaitFor("log: mock-lsp-server: noise line 1999",
		kTimeout));
	CPPUNIT_ASSERT_EQUAL((size_t)2000, events.Count("startup noise"));
	CPPUNIT_ASSERT_EQUAL((size_t)0, events.Count("not the protocol"));
}


void
LspClientTest::TestPendingRequestsOnExit()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	LspClient client;
	StartMock(client, events, python);

	client.SendRequest("mock/never", JsonValue(), Record(events, "never"));
	client.SendRequest("mock/exit", ObjectWith("code", JsonValue::Number(3)),
		Record(events, "exit request"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), client.WaitForExit(kTimeout));
	CPPUNIT_ASSERT(!client.IsRunning());
	CPPUNIT_ASSERT_EQUAL((size_t)0, client.PendingCount());

	std::string exited = ": error " + std::to_string(kLspServerExited)
		+ " the language server exited";
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("never" + exited));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("exit request" + exited));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("exit: 3"));
	// The exit handler comes after the requests' handlers.
	CPPUNIT_ASSERT_EQUAL(std::string("exit: 3"), events.Lines().back());

	CPPUNIT_ASSERT_EQUAL((int64_t)-1, client.SendRequest("mock/echo",
		JsonValue(), Record(events, "late")));
	CPPUNIT_ASSERT(!client.SendNotification("mock/echo", JsonValue()));
	client.Stop();
	CPPUNIT_ASSERT_EQUAL((size_t)0, events.Count("late"));
}


void
LspClientTest::TestCancel()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	LspClient client;
	StartMock(client, events, python);

	int64_t id = client.SendRequest("mock/never", JsonValue(),
		Record(events, "never"));
	CPPUNIT_ASSERT(id > 0);
	CPPUNIT_ASSERT_EQUAL((size_t)1, client.PendingCount());
	client.Cancel(id);
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"never: error " + std::to_string(kLspRequestCancelled)));
	CPPUNIT_ASSERT_EQUAL((size_t)0, client.PendingCount());
}


// Output that is not the protocol: the client reports it and stops the
// server.
void
LspClientTest::TestStopsBrokenServer()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	LspClient client;
	StartMock(client, events, python);

	client.SendRequest("mock/garbage", JsonValue(), Record(events, "garbage"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), client.WaitForExit(kTimeout));
	CPPUNIT_ASSERT_MESSAGE(events.Text(),
		events.WaitFor("its output is not the protocol"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"garbage: error " + std::to_string(kLspServerExited)));
	CPPUNIT_ASSERT_EQUAL((size_t)1, events.Count("not the protocol"));
}


void
LspClientTest::TestMissingProgram()
{
	EventLog events;
	LspClient client;
	client.SetLogHandler([&events](const std::string& line) {
		events.Add("log: " + line);
	});
	client.SetExitHandler([&events](int status) {
		events.Add("exit: " + std::to_string(status));
	});

	// The program is looked up in the child, which reports it on stderr.
	Command command;
	command.arguments = { "hilo-no-such-language-server" };
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, client.Start(command, error));
	CPPUNIT_ASSERT(client.WaitForExit(kTimeout));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("exit: 127"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor(
		"log: HiLo: cannot execute 'hilo-no-such-language-server'"));

	// A working directory that does not exist fails Start() itself.
	command.workingDirectory = "/nonexistent/directory";
	error.clear();
	CPPUNIT_ASSERT(!client.Start(command, error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "/nonexistent/directory"));
	CPPUNIT_ASSERT(!client.IsRunning());
}


void
LspClientTest::TestStopAndRestart()
{
	std::string python = PythonOrNote();
	if (python.empty())
		return;

	EventLog events;
	LspClient client;
	client.Stop();
	CPPUNIT_ASSERT(client.WaitForExit(std::chrono::milliseconds(0)));

	StartMock(client, events, python);
	client.SendRequest("mock/never", JsonValue(), Record(events, "never"));
	std::string error;
	CPPUNIT_ASSERT(!client.Start(MockLspCommand(python), error));
	CPPUNIT_ASSERT(!error.empty());

	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	client.Stop();
	CPPUNIT_ASSERT(std::chrono::steady_clock::now() - start < kTimeout);
	CPPUNIT_ASSERT(!client.IsRunning());
	// Stop() returns after the handlers ran.
	CPPUNIT_ASSERT_EQUAL((size_t)1, events.Count("never: error"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, events.Count("exit: "));

	// The same client starts the next server.
	error.clear();
	CPPUNIT_ASSERT_MESSAGE(error, client.Start(MockLspCommand(python), error));
	client.SendRequest("mock/echo", JsonValue::Number(1),
		Record(events, "again"));
	CPPUNIT_ASSERT_MESSAGE(events.Text(), events.WaitFor("again: 1"));
}


CppUnit::Test*
LspClientTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("LspClientTest");
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"RequestsAndNotifications",
		&LspClientTest::TestRequestsAndNotifications));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"AnswersServerRequests", &LspClientTest::TestAnswersServerRequests));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"KeepsStderrApart", &LspClientTest::TestKeepsStderrApart));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"PendingRequestsOnExit", &LspClientTest::TestPendingRequestsOnExit));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"Cancel", &LspClientTest::TestCancel));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"StopsBrokenServer", &LspClientTest::TestStopsBrokenServer));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"MissingProgram", &LspClientTest::TestMissingProgram));
	suite->addTest(new CppUnit::TestCaller<LspClientTest>(
		"StopAndRestart", &LspClientTest::TestStopAndRestart));
	return suite;
}
