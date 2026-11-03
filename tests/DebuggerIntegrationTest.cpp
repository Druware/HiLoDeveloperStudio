/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebuggerIntegrationTest.h"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <mutex>
#include <signal.h>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "DebugSession.h"
#include "GdbMi.h"
#include "ProcessRunner.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char* kProgram =
	"#include <stdio.h>\n"
	"\n"
	"int\n"
	"main(void)\n"
	"{\n"
	"\tint answer = 42;\n"
	"\tprintf(\"answer %d\\n\", answer);\n"
	"\treturn 0;\n"
	"}\n";
static const int32_t kPrintLine = 7;
static const int32_t kReturnLine = 8;


static std::string
FindOnPath(const char* name)
{
	const char* path = getenv("PATH");
	if (path == nullptr)
		return std::string();

	std::string directories = path;
	size_t start = 0;
	while (start <= directories.size()) {
		size_t end = directories.find(':', start);
		if (end == std::string::npos)
			end = directories.size();
		std::string directory = directories.substr(start, end - start);
		std::string candidate = (directory.empty() ? "." : directory) + "/"
			+ name;
		if (access(candidate.c_str(), X_OK) == 0)
			return candidate;
		start = end + 1;
	}
	return std::string();
}


// Hands the lines read by the Wait() thread to the test thread.
class LineQueue {
public:
	LineQueue()
		:
		fClosed(false)
	{
	}

	void Push(const std::string& line)
	{
		std::lock_guard<std::mutex> lock(fLock);
		fLines.push_back(line);
		fCondition.notify_one();
	}

	void Close()
	{
		std::lock_guard<std::mutex> lock(fLock);
		fClosed = true;
		fCondition.notify_one();
	}

	// False when the deadline passed or no more lines will come.
	bool Pop(std::string& line,
		std::chrono::steady_clock::time_point deadline)
	{
		std::unique_lock<std::mutex> lock(fLock);
		fCondition.wait_until(lock, deadline, [this] {
			return !fLines.empty() || fClosed;
		});
		if (fLines.empty())
			return false;
		line = fLines.front();
		fLines.pop_front();
		return true;
	}

private:
	std::mutex			fLock;
	std::condition_variable fCondition;
	std::deque<std::string> fLines;
	bool				fClosed;
};


DebuggerIntegrationTest::DebuggerIntegrationTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
DebuggerIntegrationTest::TestWithGdb()
{
	std::string gdb = FindOnPath("gdb");
	if (gdb.empty()) {
		// Not indented, so that the runner's reader does not take it for a
		// failure detail of the test before.
		std::cout << "note: gdb is not on the PATH, skipping the debugger "
			"integration test" << std::endl;
		return;
	}
	std::string compiler = FindOnPath("cc");
	if (compiler.empty())
		compiler = FindOnPath("gcc");

	std::string directory = FreshDirectory("DebuggerIntegration");
	std::string source = directory + "/answer.c";
	std::ofstream(source) << kProgram;

	std::string error;
	ProcessRunner compile;
	Command compileCommand;
	compileCommand.workingDirectory = directory;
	compileCommand.arguments = { compiler, "-g", "-O0", "-o", "answer",
		"answer.c" };
	CPPUNIT_ASSERT(compile.Start(compileCommand, error));
	std::string compileOutput;
	int compileStatus = compile.Wait(
		[&compileOutput](const std::string& line) {
			compileOutput += line + "\n";
		});
	CPPUNIT_ASSERT_EQUAL_MESSAGE(compileOutput, 0, compileStatus);

	ProcessRunner runner;
	CPPUNIT_ASSERT(runner.Start(DebugSession::LaunchCommand(gdb,
		directory + "/answer", {}, directory), error, true));
	LineQueue queue;
	std::thread reader([&runner, &queue] {
		runner.Wait([&queue](const std::string& line) {
			queue.Push(line);
		});
		queue.Close();
	});

	// No assertion until the reader is joined: one that failed would
	// destroy the joinable thread, which terminates the runner.
	bool written = true;
	for (const std::string& command : DebugSession::SetupCommands())
		written = runner.WriteLine(command) && written;
	written = runner.WriteLine(DebugSession::BreakInsertCommand(source,
		kPrintLine)) && written;
	written = runner.WriteLine(DebugSession::RunCommand()) && written;

	DebugSession session;
	std::chrono::steady_clock::time_point deadline
		= std::chrono::steady_clock::now() + std::chrono::seconds(30);
	int32_t hitLine = -1;
	int32_t stepLine = -1;
	bool exited = false;
	std::vector<StackFrame> frames;
	std::vector<Variable> variables;
	pid_t inferior = -1;
	std::string gdbErrors;
	std::string line;
	while (!exited && queue.Pop(line, deadline)) {
		MiRecord record;
		ParseMiLine(line, record);
		if (record.className == "thread-group-started")
			inferior = (pid_t)atoi(record.results.String("pid").c_str());

		for (const DebugEvent& event : session.HandleLine(line)) {
			if (event.kind == DebugEvent::Kind::StoppedAt) {
				if (hitLine < 0) {
					hitLine = event.frame.line;
					runner.WriteLine(DebugSession::FramesCommand());
					runner.WriteLine(DebugSession::VariablesCommand());
					runner.WriteLine(DebugSession::StepOverCommand());
				} else if (stepLine < 0) {
					stepLine = event.frame.line;
					runner.WriteLine(DebugSession::ExitCommand());
				}
			} else if (event.kind == DebugEvent::Kind::Frames)
				frames = event.frames;
			else if (event.kind == DebugEvent::Kind::Variables)
				variables = event.variables;
			else if (event.kind == DebugEvent::Kind::Exited)
				exited = true;
			else if (event.kind == DebugEvent::Kind::Error)
				gdbErrors += "; gdb: " + event.text;
		}
	}

	if (!exited) {
		runner.KillHard();
		if (inferior > 0)
			kill(inferior, SIGKILL);
	}
	runner.CloseStdin();
	reader.join();

	CPPUNIT_ASSERT(written);
	CPPUNIT_ASSERT_MESSAGE("timed out; last line: " + line + gdbErrors,
		exited);
	CPPUNIT_ASSERT_EQUAL(kPrintLine, hitLine);
	CPPUNIT_ASSERT(!frames.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("main"), frames[0].function);
	bool foundAnswer = false;
	for (const Variable& variable : variables) {
		if (variable.name == "answer" && variable.value == "42")
			foundAnswer = true;
	}
	CPPUNIT_ASSERT(foundAnswer);
	CPPUNIT_ASSERT_EQUAL(kReturnLine, stepLine);
	CPPUNIT_ASSERT_EQUAL(DebugState::Exited, session.State());
}


CppUnit::Test*
DebuggerIntegrationTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("DebuggerIntegrationTest");
	suite->addTest(new CppUnit::TestCaller<DebuggerIntegrationTest>("WithGdb",
		&DebuggerIntegrationTest::TestWithGdb));
	return suite;
}
