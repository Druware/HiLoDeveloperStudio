/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProcessRunnerTest.h"

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <pthread.h>
#include <signal.h>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProcessRunner.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static Command
MakeCommand(const std::vector<std::string>& arguments,
	const std::string& workingDirectory = std::string())
{
	Command command;
	command.workingDirectory = workingDirectory;
	command.arguments = arguments;
	return command;
}


static int
RunAndCollect(ProcessRunner& runner, std::vector<std::string>& lines)
{
	return runner.Wait([&lines](const std::string& line) {
		lines.push_back(line);
	});
}


// Ignores SIGINT and blocks SIGTERM in the test process, as a background job
// started by a non-interactive shell would, and restores both when it goes
// out of scope, also when an assertion fails.
struct IgnoredSignalsGuard {
	IgnoredSignalsGuard()
	{
		struct sigaction ignore = {};
		ignore.sa_handler = SIG_IGN;
		sigemptyset(&ignore.sa_mask);
		sigaction(SIGINT, &ignore, &fSavedInterrupt);

		sigset_t terminate;
		sigemptyset(&terminate);
		sigaddset(&terminate, SIGTERM);
		pthread_sigmask(SIG_BLOCK, &terminate, &fSavedMask);
	}

	~IgnoredSignalsGuard()
	{
		pthread_sigmask(SIG_SETMASK, &fSavedMask, nullptr);
		sigaction(SIGINT, &fSavedInterrupt, nullptr);
	}

	struct sigaction	fSavedInterrupt;
	sigset_t			fSavedMask;
};


ProcessRunnerTest::ProcessRunnerTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ProcessRunnerTest::TestMergesOutputAndReturnsExitCode()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"echo one; echo two 1>&2; printf three; exit 3" }), error));
	CPPUNIT_ASSERT(runner.IsRunning());
	CPPUNIT_ASSERT(runner.Pid() > 0);

	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(3, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(lines
		== (std::vector<std::string>{ "one", "two", "three" }));
	CPPUNIT_ASSERT(!runner.IsRunning());
}


void
ProcessRunnerTest::TestKillTerminatesPromptly()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "sleep", "30" }), error));

	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.Kill();
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(128 + 15, RunAndCollect(runner, lines));
	std::chrono::steady_clock::duration elapsed
		= std::chrono::steady_clock::now() - start;
	CPPUNIT_ASSERT(elapsed < std::chrono::seconds(5));
	CPPUNIT_ASSERT(!runner.IsRunning());
}


void
ProcessRunnerTest::TestUsesWorkingDirectory()
{
	std::string directory = FreshDirectory("ProcessRunnerDirectory");
	char* resolved = realpath(directory.c_str(), nullptr);
	CPPUNIT_ASSERT(resolved != nullptr);
	std::string expected = resolved;
	free(resolved);

	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/pwd", "-P" }, directory),
		error));
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(lines == std::vector<std::string>{ expected });
}


void
ProcessRunnerTest::TestReportsExecFailure()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/nonexistent/program" }),
		error));
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(127, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT_EQUAL(size_t(1), lines.size());
	CPPUNIT_ASSERT(Contains(lines[0], "cannot execute"));
	CPPUNIT_ASSERT(Contains(lines[0], "/nonexistent/program"));
}


// A working directory that is missing or not a directory fails Start()
// with the reason, and nothing is started.
void
ProcessRunnerTest::TestRejectsMissingWorkingDirectory()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(!runner.Start(MakeCommand({ "true" }, "/nonexistent/dir"),
		error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "/nonexistent/dir"));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, strerror(ENOENT)));
	CPPUNIT_ASSERT(!runner.IsRunning());

	std::string directory = FreshDirectory("ProcessRunnerNotADirectory");
	CPPUNIT_ASSERT(!directory.empty());
	std::string file = directory + "/file";
	std::ofstream(file) << "text";
	error.clear();
	CPPUNIT_ASSERT(!runner.Start(MakeCommand({ "true" }, file), error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, file));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, strerror(ENOTDIR)));
	CPPUNIT_ASSERT(!runner.IsRunning());
}


// The variables are set on top of the inherited environment, in order: a
// later one replaces an earlier one and an inherited one.
void
ProcessRunnerTest::TestAppliesEnvironment()
{
	CPPUNIT_ASSERT_EQUAL(0, setenv("HILO_TEST_INHERITED", "parent", 1));
	CPPUNIT_ASSERT_EQUAL(0, setenv("HILO_TEST_KEPT", "kept", 1));

	// HILO_TEST_EMPTY is set, to an empty value.
	Command command = MakeCommand({ "/bin/sh", "-c",
		"echo \"$HILO_TEST_NEW|$HILO_TEST_INHERITED"
		"|$HILO_TEST_KEPT|$HILO_TEST_EMPTY"
		"|${HILO_TEST_EMPTY-unset}\"" });
	command.environment = {
		{ "HILO_TEST_NEW", "first" },
		{ "HILO_TEST_INHERITED", "child value" },
		{ "HILO_TEST_NEW", "a \"quoted\" $value" },
		{ "HILO_TEST_EMPTY", "" }
	};

	ProcessRunner runner;
	std::string error;
	bool started = runner.Start(command, error);
	std::vector<std::string> lines;
	int status = started ? RunAndCollect(runner, lines) : -1;
	unsetenv("HILO_TEST_INHERITED");
	unsetenv("HILO_TEST_KEPT");
	CPPUNIT_ASSERT_MESSAGE(error, started);
	CPPUNIT_ASSERT_EQUAL(0, status);
	CPPUNIT_ASSERT_EQUAL(size_t(1), lines.size());
	CPPUNIT_ASSERT_EQUAL(
		std::string("a \"quoted\" $value|child value|kept||"), lines[0]);

	// The parent's environment is unchanged.
	CPPUNIT_ASSERT(getenv("HILO_TEST_NEW") == nullptr);
}


// The program is looked up on the PATH of the child's environment.
void
ProcessRunnerTest::TestLooksUpProgramOnChildPath()
{
	std::string directory = FreshDirectory("ProcessRunnerPath");
	CPPUNIT_ASSERT(!directory.empty());
	std::string script = directory + "/hilo-test-tool";
	std::ofstream(script) << "#!/bin/sh\necho \"tool in $PWD\"\n";
	CPPUNIT_ASSERT_EQUAL(0, chmod(script.c_str(), 0755));
	char* resolved = realpath(directory.c_str(), nullptr);
	CPPUNIT_ASSERT(resolved != nullptr);
	std::string expected = resolved;
	free(resolved);

	Command command = MakeCommand({ "hilo-test-tool" }, directory);
	command.environment = { { "PATH", directory + ":/bin:/usr/bin" } };
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(command, error));
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT_EQUAL(size_t(1), lines.size());
	CPPUNIT_ASSERT(lines[0] == "tool in " + directory
		|| lines[0] == "tool in " + expected);
}


void
ProcessRunnerTest::TestRejectsInvalidUse()
{
	ProcessRunner runner;
	std::string error;
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(-1, RunAndCollect(runner, lines));

	CPPUNIT_ASSERT(!runner.Start(MakeCommand({}), error));
	CPPUNIT_ASSERT(!error.empty());

	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "sleep", "30" }), error));
	error.clear();
	CPPUNIT_ASSERT(!runner.Start(MakeCommand({ "true" }), error));
	CPPUNIT_ASSERT(!error.empty());
	runner.Kill();
	CPPUNIT_ASSERT_EQUAL(128 + 15, RunAndCollect(runner, lines));
}


void
ProcessRunnerTest::TestKillHardStopsChildIgnoringTerm()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"trap '' TERM; sleep 30" }), error));

	// Give the shell time to install the trap; the ignored disposition is
	// inherited by sleep.
	usleep(200 * 1000);
	std::vector<std::string> lines;
	runner.Kill();
	usleep(300 * 1000);
	CPPUNIT_ASSERT(runner.IsRunning());
	CPPUNIT_ASSERT_EQUAL(0, waitpid(runner.Pid(), nullptr, WNOHANG));

	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.KillHard();
	CPPUNIT_ASSERT_EQUAL(128 + SIGKILL, RunAndCollect(runner, lines));
	std::chrono::steady_clock::duration elapsed
		= std::chrono::steady_clock::now() - start;
	CPPUNIT_ASSERT(elapsed < std::chrono::seconds(2));
	CPPUNIT_ASSERT(!runner.IsRunning());
}


void
ProcessRunnerTest::TestKillHardWhenIdleDoesNothing()
{
	ProcessRunner runner;
	runner.KillHard();
	runner.Kill();
	CPPUNIT_ASSERT(!runner.IsRunning());
	CPPUNIT_ASSERT_EQUAL(-1, runner.Pid());

	std::string error;
	std::vector<std::string> lines;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "true" }), error));
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	runner.KillHard();
	CPPUNIT_ASSERT(!runner.IsRunning());
}


void
ProcessRunnerTest::TestWritesToStdin()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"while read l; do echo \"got $l\"; done; echo done" }), error,
		true));
	CPPUNIT_ASSERT(runner.WriteLine("one"));
	CPPUNIT_ASSERT(runner.WriteLine("two words"));
	runner.CloseStdin();
	CPPUNIT_ASSERT(!runner.WriteLine("three"));

	std::vector<std::string> lines;
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(5));
	CPPUNIT_ASSERT(lines
		== (std::vector<std::string>{ "got one", "got two words", "done" }));
}


void
ProcessRunnerTest::TestStdinIsOptional()
{
	ProcessRunner runner;
	CPPUNIT_ASSERT(!runner.WriteLine("before start"));

	// Without openStdin the child reads /dev/null and sees end of file.
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"read l || echo eof" }), error));
	CPPUNIT_ASSERT(!runner.WriteLine("ignored"));
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(lines == std::vector<std::string>{ "eof" });

	// Writing to a child that has exited fails instead of raising SIGPIPE.
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "true" }), error, true));
	usleep(300 * 1000);
	CPPUNIT_ASSERT(!runner.WriteLine("nobody reads this"));
	lines.clear();
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(!runner.WriteLine("after wait"));
}


void
ProcessRunnerTest::TestInterrupt()
{
	ProcessRunner idle;
	idle.Interrupt();
	CPPUNIT_ASSERT(!idle.IsRunning());

	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c", "sleep 30" }),
		error));
	usleep(200 * 1000);
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.Interrupt();
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(128 + SIGINT, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(2));
	runner.Interrupt();
	CPPUNIT_ASSERT(!runner.IsRunning());
}


void
ProcessRunnerTest::TestInterruptChild()
{
	ProcessRunner idle;
	idle.InterruptChild(1);
	idle.InterruptChild(0);
	CPPUNIT_ASSERT(!idle.IsRunning());

	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c", "sleep 30" }),
		error));
	usleep(200 * 1000);
	runner.InterruptChild(0);
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.InterruptChild(runner.Pid());
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(128 + SIGINT, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(2));
	runner.InterruptChild(1);
	CPPUNIT_ASSERT(!runner.IsRunning());
}


void
ProcessRunnerTest::TestChildResetsIgnoredSignals()
{
	IgnoredSignalsGuard guard;

	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c", "sleep 30" }),
		error));
	usleep(200 * 1000);
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.Interrupt();
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(128 + SIGINT, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(2));

	// The blocked SIGTERM is not inherited either.
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c", "sleep 30" }),
		error));
	usleep(200 * 1000);
	start = std::chrono::steady_clock::now();
	runner.Kill();
	lines.clear();
	CPPUNIT_ASSERT_EQUAL(128 + SIGTERM, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(2));
}


// With separateStderr, WaitData() hands out stdout as it is and stderr
// line by line; Wait() gets both as lines.
void
ProcessRunnerTest::TestSeparatesStderr()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"printf 'out\\r\\n1'; echo err1 1>&2; printf 'out2'; "
		"printf 'err2' 1>&2; exit 4" }), error, false, true));
	std::string output;
	std::vector<std::string> errorLines;
	CPPUNIT_ASSERT_EQUAL(4, runner.WaitData(
		[&output](const char* data, size_t length) {
			output.append(data, length);
		},
		[&errorLines](const std::string& line) {
			errorLines.push_back(line);
		}));
	CPPUNIT_ASSERT_EQUAL(std::string("out\r\n1out2"), output);
	CPPUNIT_ASSERT(errorLines
		== (std::vector<std::string>{ "err1", "err2" }));

	// A lot on both pipes at once does not block the child.
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"i=0; while [ $i -lt 3000 ]; do "
		"echo \"stderr line $i ................................\" 1>&2; "
		"echo \"stdout line $i ................................\"; "
		"i=$((i+1)); done" }), error, false, true));
	size_t outputBytes = 0;
	size_t errorCount = 0;
	CPPUNIT_ASSERT_EQUAL(0, runner.WaitData(
		[&outputBytes](const char*, size_t length) {
			outputBytes += length;
		},
		[&errorCount](const std::string&) {
			errorCount++;
		}));
	CPPUNIT_ASSERT_EQUAL((size_t)3000, errorCount);
	CPPUNIT_ASSERT(outputBytes > 3000 * 40);

	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"echo out; echo err 1>&2" }), error, false, true));
	std::vector<std::string> lines;
	CPPUNIT_ASSERT_EQUAL(0, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT_EQUAL((size_t)2, lines.size());

	// Merged, the error callback is never called.
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"echo out; echo err 1>&2" }), error));
	output.clear();
	errorLines.clear();
	CPPUNIT_ASSERT_EQUAL(0, runner.WaitData(
		[&output](const char* data, size_t length) {
			output.append(data, length);
		},
		[&errorLines](const std::string& line) {
			errorLines.push_back(line);
		}));
	CPPUNIT_ASSERT_EQUAL(std::string("out\nerr\n"), output);
	CPPUNIT_ASSERT(errorLines.empty());
}


// Write() sends bytes as they are, without a line end.
void
ProcessRunnerTest::TestRawOutputAndInput()
{
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "cat" }), error, true, true));
	std::string data = "Content-Length: 2\r\n\r\n{}";
	data += std::string("\0\x01\xff", 3);
	data += std::string(200000, 'z');

	// Read meanwhile, or cat would block on its full stdout and so this
	// thread on cat's full stdin.
	std::string output;
	int status = -1;
	std::thread reader([&runner, &output, &status] {
		status = runner.WaitData(
			[&output](const char* bytes, size_t length) {
				output.append(bytes, length);
			},
			[](const std::string&) {});
	});
	bool wroteStart = runner.Write(data.substr(0, 10));
	bool wroteRest = runner.Write(data.substr(10));
	bool wroteNothing = runner.Write("");
	runner.CloseStdin();
	bool wroteAfterClose = runner.Write("after");
	reader.join();

	CPPUNIT_ASSERT(wroteStart);
	CPPUNIT_ASSERT(wroteRest);
	CPPUNIT_ASSERT(wroteNothing);
	CPPUNIT_ASSERT(!wroteAfterClose);
	CPPUNIT_ASSERT_EQUAL(0, status);
	CPPUNIT_ASSERT(output == data);
}


CppUnit::Test*
ProcessRunnerTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProcessRunnerTest");
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"MergesOutputAndReturnsExitCode",
		&ProcessRunnerTest::TestMergesOutputAndReturnsExitCode));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"KillTerminatesPromptly",
		&ProcessRunnerTest::TestKillTerminatesPromptly));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"UsesWorkingDirectory", &ProcessRunnerTest::TestUsesWorkingDirectory));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"ReportsExecFailure", &ProcessRunnerTest::TestReportsExecFailure));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"RejectsMissingWorkingDirectory",
		&ProcessRunnerTest::TestRejectsMissingWorkingDirectory));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"AppliesEnvironment", &ProcessRunnerTest::TestAppliesEnvironment));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"LooksUpProgramOnChildPath",
		&ProcessRunnerTest::TestLooksUpProgramOnChildPath));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"RejectsInvalidUse", &ProcessRunnerTest::TestRejectsInvalidUse));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"KillHardStopsChildIgnoringTerm",
		&ProcessRunnerTest::TestKillHardStopsChildIgnoringTerm));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"KillHardWhenIdleDoesNothing",
		&ProcessRunnerTest::TestKillHardWhenIdleDoesNothing));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>("WritesToStdin",
		&ProcessRunnerTest::TestWritesToStdin));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>("StdinIsOptional",
		&ProcessRunnerTest::TestStdinIsOptional));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>("Interrupt",
		&ProcessRunnerTest::TestInterrupt));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>("InterruptChild",
		&ProcessRunnerTest::TestInterruptChild));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"ChildResetsIgnoredSignals",
		&ProcessRunnerTest::TestChildResetsIgnoredSignals));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"SeparatesStderr", &ProcessRunnerTest::TestSeparatesStderr));
	suite->addTest(new CppUnit::TestCaller<ProcessRunnerTest>(
		"RawOutputAndInput", &ProcessRunnerTest::TestRawOutputAndInput));
	return suite;
}
