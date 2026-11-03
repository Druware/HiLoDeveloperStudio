/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProcessRunnerTest.h"

#include <chrono>
#include <cstdlib>
#include <pthread.h>
#include <signal.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProcessRunner.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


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

	CPPUNIT_ASSERT(runner.Start(MakeCommand({ "true" }, "/nonexistent/dir"),
		error));
	lines.clear();
	CPPUNIT_ASSERT_EQUAL(127, RunAndCollect(runner, lines));
	CPPUNIT_ASSERT_EQUAL(size_t(1), lines.size());
	CPPUNIT_ASSERT(Contains(lines[0], "/nonexistent/dir"));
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
	return suite;
}
