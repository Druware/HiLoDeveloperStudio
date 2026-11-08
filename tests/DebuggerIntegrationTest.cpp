/*
 * Copyright 2026, HiLo Developer Studio contributors.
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
#include <sys/stat.h>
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


using namespace HiLo;
using namespace HiLoTest;


static const char* kProgram =
	"#include <stdio.h>\n"
	"\n"
	"struct Point {\n"
	"\tint x;\n"
	"\tint y;\n"
	"};\n"
	"\n"
	"class Base {\n"
	"public:\n"
	"\tint id;\n"
	"};\n"
	"\n"
	"class Derived : public Base {\n"
	"public:\n"
	"\tPoint where;\n"
	"};\n"
	"\n"
	"int\n"
	"main(void)\n"
	"{\n"
	"\tint answer = 42;\n"
	"\tDerived item;\n"
	"\titem.id = 7;\n"
	"\titem.where.x = 1;\n"
	"\titem.where.y = 2;\n"
	"\tprintf(\"answer %d\\n\", answer);\n"
	"\titem.where.x = 11;\n"
	"\treturn item.where.x - 11;\n"
	"}\n";
static const int32_t kPrintLine = 26;
static const int32_t kAssignLine = 27;
static const int32_t kReturnLine = 28;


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
	std::string compiler = FindOnPath("c++");
	if (compiler.empty())
		compiler = FindOnPath("g++");

	std::string directory = FreshDirectory("DebuggerIntegration");
	std::string source = directory + "/answer.cpp";
	std::ofstream(source) << kProgram;

	std::string error;
	ProcessRunner compile;
	Command compileCommand;
	compileCommand.workingDirectory = directory;
	compileCommand.arguments = { compiler, "-g", "-O0", "-o", "answer",
		"answer.cpp" };
	CPPUNIT_ASSERT(compile.Start(compileCommand, error));
	std::string compileOutput;
	int compileStatus = compile.Wait(
		[&compileOutput](const std::string& line) {
			compileOutput += line + "\n";
		});
	CPPUNIT_ASSERT_EQUAL_MESSAGE(compileOutput, 0, compileStatus);

	Command program;
	program.workingDirectory = directory;
	program.arguments = { directory + "/answer" };
	ProcessRunner runner;
	CPPUNIT_ASSERT(runner.Start(DebugSession::LaunchCommand(gdb, program),
		error, true));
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
	// Made at the first stop; one that gdb cannot evaluate is no error.
	const bool watchesQueued
		= session.SetWatches({ "item.where.x * 2", "nosuch" }).empty();
	std::chrono::steady_clock::time_point deadline
		= std::chrono::steady_clock::now() + std::chrono::seconds(30);
	// Stop at the printf, show the locals, expand item and then its base
	// class and member, step over twice (the second step changes
	// item.where.x) and exit.
	std::vector<int32_t> stopLines;
	int32_t step = 0;
	bool exited = false;
	std::vector<StackFrame> frames;
	std::vector<Variable> variables;
	std::vector<Variable> expanded;
	std::vector<Variable> changed;
	std::vector<std::vector<Variable>> watches;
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
				stopLines.push_back(event.frame.line);
				runner.WriteLine(DebugSession::FramesCommand());
				runner.WriteLine(DebugSession::VariablesCommand());
			} else if (event.kind == DebugEvent::Kind::Command)
				runner.WriteLine(event.text);
			else if (event.kind == DebugEvent::Kind::Frames)
				frames = event.frames;
			else if (event.kind == DebugEvent::Kind::Variables) {
				std::vector<std::string> commands;
				std::string next;
				switch (step++) {
					case 0:
						variables = event.variables;
						for (const Variable& row : event.variables) {
							if (row.name == "item")
								commands = session.ExpandVariable(row.object,
									true);
						}
						break;
					case 1:
						for (const Variable& row : event.variables) {
							if (row.depth != 1)
								continue;
							std::vector<std::string> more
								= session.ExpandVariable(row.object, true);
							commands.insert(commands.end(), more.begin(),
								more.end());
						}
						break;
					case 2:
						expanded = event.variables;
						next = DebugSession::StepOverCommand();
						break;
					case 3:
						next = DebugSession::StepOverCommand();
						break;
					case 4:
						changed = event.variables;
						next = DebugSession::ExitCommand();
						break;
				}
				for (const std::string& command : commands)
					runner.WriteLine(command);
				if (!next.empty())
					runner.WriteLine(next);
			} else if (event.kind == DebugEvent::Kind::Watches)
				watches.push_back(event.variables);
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
	CPPUNIT_ASSERT_EQUAL_MESSAGE(gdbErrors, std::string(""), gdbErrors);
	CPPUNIT_ASSERT_EQUAL(size_t(3), stopLines.size());
	CPPUNIT_ASSERT_EQUAL(kPrintLine, stopLines[0]);
	CPPUNIT_ASSERT_EQUAL(kAssignLine, stopLines[1]);
	CPPUNIT_ASSERT_EQUAL(kReturnLine, stopLines[2]);
	CPPUNIT_ASSERT(!frames.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("main"), frames[0].function);
	CPPUNIT_ASSERT_EQUAL(std::string("answer = 42\nitem = {...} +?\n"),
		VariableRows(variables));
	// The base class is a row, the public group is left out.
	const std::string rows = "answer = 42\nitem = {...} -\n"
		"  Base = {...} -\n    id = 7\n"
		"  where = {...} -\n    x = 1\n    y = 2\n";
	CPPUNIT_ASSERT_EQUAL(rows, VariableRows(expanded));
	std::string after = rows;
	after.replace(after.find("x = 1\n"), 6, "x = 11\n");
	CPPUNIT_ASSERT_EQUAL(after, VariableRows(changed));
	CPPUNIT_ASSERT_EQUAL(DebugState::Exited, session.State());

	// One Watches with each of the five Variables, the first at the printf
	// and the last after item.where.x became 11.
	CPPUNIT_ASSERT(watchesQueued);
	CPPUNIT_ASSERT(watches.size() >= 5);
	CPPUNIT_ASSERT_EQUAL(std::string("item.where.x * 2 = 2\nnosuch = \n"),
		VariableRows(watches[0]));
	CPPUNIT_ASSERT_EQUAL(std::string("item.where.x * 2 = 22\nnosuch = \n"),
		VariableRows(watches[4]));
	CPPUNIT_ASSERT(watches[4][1].failed);
}


static const char* kSettingsProgram =
	"#include <stdio.h>\n"
	"#include <stdlib.h>\n"
	"#include <unistd.h>\n"
	"\n"
	"int\n"
	"main(int argc, char** argv)\n"
	"{\n"
	"\tchar directory[1024];\n"
	"\tconst char* value = getenv(\"HILO_TEST_SCHEME\");\n"
	"\tprintf(\"argument=%s\\n\", argc > 1 ? argv[1] : \"(none)\");\n"
	"\tprintf(\"environment=%s\\n\", value != NULL ? value : \"(unset)\");\n"
	"\tprintf(\"directory=%s\\n\",\n"
	"\t\tgetcwd(directory, sizeof(directory)) != NULL ? directory : \"?\");\n"
	"\treturn 0;\n"
	"}\n";


// The program that gdb starts sees the scheme's arguments, environment and
// working directory, which it inherits from gdb.
void
DebuggerIntegrationTest::TestProgramSeesSchemeSettings()
{
	std::string gdb = FindOnPath("gdb");
	if (gdb.empty()) {
		std::cout << "note: gdb is not on the PATH, skipping the debugger "
			"scheme settings test" << std::endl;
		return;
	}
	std::string compiler = FindOnPath("c++");
	if (compiler.empty())
		compiler = FindOnPath("g++");

	std::string directory = FreshDirectory("DebuggerSchemeSettings");
	std::string runDirectory = directory + "/run";
	CPPUNIT_ASSERT_EQUAL(0, mkdir(runDirectory.c_str(), 0755));
	char* resolved = realpath(runDirectory.c_str(), nullptr);
	CPPUNIT_ASSERT(resolved != nullptr);
	std::string expectedDirectory = resolved;
	free(resolved);
	std::ofstream(directory + "/settings.cpp") << kSettingsProgram;

	std::string error;
	ProcessRunner compile;
	Command compileCommand;
	compileCommand.workingDirectory = directory;
	compileCommand.arguments = { compiler, "-g", "-O0", "-o", "settings",
		"settings.cpp" };
	CPPUNIT_ASSERT(compile.Start(compileCommand, error));
	std::string compileOutput;
	int compileStatus = compile.Wait(
		[&compileOutput](const std::string& line) {
			compileOutput += line + "\n";
		});
	CPPUNIT_ASSERT_EQUAL_MESSAGE(compileOutput, 0, compileStatus);

	Command program;
	program.workingDirectory = runDirectory;
	program.arguments = { directory + "/settings", "two words" };
	program.environment = {
		{ "HILO_TEST_SCHEME", "a \"quoted\" $value" } };
	ProcessRunner runner;
	CPPUNIT_ASSERT(runner.Start(DebugSession::LaunchCommand(gdb, program),
		error, true));
	LineQueue queue;
	std::thread reader([&runner, &queue] {
		runner.Wait([&queue](const std::string& line) {
			queue.Push(line);
		});
		queue.Close();
	});

	// No assertion until the reader is joined.
	bool written = true;
	for (const std::string& command : DebugSession::SetupCommands())
		written = runner.WriteLine(command) && written;
	written = runner.WriteLine(DebugSession::RunCommand()) && written;

	DebugSession session;
	std::chrono::steady_clock::time_point deadline
		= std::chrono::steady_clock::now() + std::chrono::seconds(30);
	bool exited = false;
	int32_t exitCode = -1;
	std::string output;
	std::string line;
	while (!exited && queue.Pop(line, deadline)) {
		output += line + "\n";
		for (const DebugEvent& event : session.HandleLine(line)) {
			if (event.kind == DebugEvent::Kind::Exited) {
				exited = true;
				exitCode = event.exitCode;
			}
		}
	}
	if (exited)
		runner.WriteLine(DebugSession::ExitCommand());
	else
		runner.KillHard();
	runner.CloseStdin();
	reader.join();

	CPPUNIT_ASSERT(written);
	CPPUNIT_ASSERT_MESSAGE("timed out: " + output, exited);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(output, 0, exitCode);
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output, "argument=two words\n"));
	CPPUNIT_ASSERT_MESSAGE(output,
		Contains(output, "environment=a \"quoted\" $value\n"));
	CPPUNIT_ASSERT_MESSAGE(output,
		Contains(output, "directory=" + expectedDirectory + "\n"));
}


CppUnit::Test*
DebuggerIntegrationTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("DebuggerIntegrationTest");
	suite->addTest(new CppUnit::TestCaller<DebuggerIntegrationTest>("WithGdb",
		&DebuggerIntegrationTest::TestWithGdb));
	suite->addTest(new CppUnit::TestCaller<DebuggerIntegrationTest>(
		"ProgramSeesSchemeSettings",
		&DebuggerIntegrationTest::TestProgramSeesSchemeSettings));
	return suite;
}
