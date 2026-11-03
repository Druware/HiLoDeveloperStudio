/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <chrono>
#include <cstdlib>
#include <signal.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "ProcessRunner.h"
#include "TestHarness.h"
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


TEST(ProcessRunnerMergesOutputAndReturnsExitCode)
{
	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"echo one; echo two 1>&2; printf three; exit 3" }), error));
	EXPECT_TRUE(runner.IsRunning());
	EXPECT_TRUE(runner.Pid() > 0);

	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 3);
	EXPECT_TRUE(lines == (std::vector<std::string>{ "one", "two", "three" }));
	EXPECT_FALSE(runner.IsRunning());
}


TEST(ProcessRunnerKillTerminatesPromptly)
{
	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "sleep", "30" }), error));

	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.Kill();
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 128 + 15);
	std::chrono::steady_clock::duration elapsed
		= std::chrono::steady_clock::now() - start;
	EXPECT_TRUE(elapsed < std::chrono::seconds(5));
	EXPECT_FALSE(runner.IsRunning());
}


TEST(ProcessRunnerUsesWorkingDirectory)
{
	std::string directory = FreshDirectory("ProcessRunnerDirectory");
	char* resolved = realpath(directory.c_str(), nullptr);
	EXPECT_TRUE(resolved != nullptr);
	if (resolved == nullptr)
		return;
	std::string expected = resolved;
	free(resolved);

	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/pwd", "-P" }, directory),
		error));
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 0);
	EXPECT_TRUE(lines == std::vector<std::string>{ expected });
}


TEST(ProcessRunnerReportsExecFailure)
{
	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/nonexistent/program" }),
		error));
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 127);
	EXPECT_EQ(lines.size(), 1u);
	if (lines.size() == 1) {
		EXPECT_TRUE(Contains(lines[0], "cannot execute"));
		EXPECT_TRUE(Contains(lines[0], "/nonexistent/program"));
	}

	EXPECT_TRUE(runner.Start(MakeCommand({ "true" }, "/nonexistent/dir"),
		error));
	lines.clear();
	EXPECT_EQ(RunAndCollect(runner, lines), 127);
	EXPECT_EQ(lines.size(), 1u);
	if (lines.size() == 1)
		EXPECT_TRUE(Contains(lines[0], "/nonexistent/dir"));
}


TEST(ProcessRunnerRejectsInvalidUse)
{
	ProcessRunner runner;
	std::string error;
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), -1);

	EXPECT_FALSE(runner.Start(MakeCommand({}), error));
	EXPECT_FALSE(error.empty());

	EXPECT_TRUE(runner.Start(MakeCommand({ "sleep", "30" }), error));
	error.clear();
	EXPECT_FALSE(runner.Start(MakeCommand({ "true" }), error));
	EXPECT_FALSE(error.empty());
	runner.Kill();
	EXPECT_EQ(RunAndCollect(runner, lines), 128 + 15);
}


TEST(ProcessRunnerKillHardStopsChildIgnoringTerm)
{
	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"trap '' TERM; sleep 30" }), error));

	// Give the shell time to install the trap; the ignored disposition is
	// inherited by sleep.
	usleep(200 * 1000);
	std::vector<std::string> lines;
	runner.Kill();
	usleep(300 * 1000);
	EXPECT_TRUE(runner.IsRunning());
	EXPECT_EQ(waitpid(runner.Pid(), nullptr, WNOHANG), 0);

	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.KillHard();
	EXPECT_EQ(RunAndCollect(runner, lines), 128 + SIGKILL);
	std::chrono::steady_clock::duration elapsed
		= std::chrono::steady_clock::now() - start;
	EXPECT_TRUE(elapsed < std::chrono::seconds(2));
	EXPECT_FALSE(runner.IsRunning());
}


TEST(ProcessRunnerKillHardWhenIdleDoesNothing)
{
	ProcessRunner runner;
	runner.KillHard();
	runner.Kill();
	EXPECT_FALSE(runner.IsRunning());
	EXPECT_EQ(runner.Pid(), -1);

	std::string error;
	std::vector<std::string> lines;
	EXPECT_TRUE(runner.Start(MakeCommand({ "true" }), error));
	EXPECT_EQ(RunAndCollect(runner, lines), 0);
	runner.KillHard();
	EXPECT_FALSE(runner.IsRunning());
}


TEST(ProcessRunnerWritesToStdin)
{
	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"while read l; do echo \"got $l\"; done; echo done" }), error,
		true));
	EXPECT_TRUE(runner.WriteLine("one"));
	EXPECT_TRUE(runner.WriteLine("two words"));
	runner.CloseStdin();
	EXPECT_FALSE(runner.WriteLine("three"));

	std::vector<std::string> lines;
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	EXPECT_EQ(RunAndCollect(runner, lines), 0);
	EXPECT_TRUE(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(5));
	EXPECT_TRUE(lines
		== (std::vector<std::string>{ "got one", "got two words", "done" }));
}


TEST(ProcessRunnerStdinIsOptional)
{
	ProcessRunner runner;
	EXPECT_FALSE(runner.WriteLine("before start"));

	// Without openStdin the child reads /dev/null and sees end of file.
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/sh", "-c",
		"read l || echo eof" }), error));
	EXPECT_FALSE(runner.WriteLine("ignored"));
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 0);
	EXPECT_TRUE(lines == std::vector<std::string>{ "eof" });

	// Writing to a child that has exited fails instead of raising SIGPIPE.
	EXPECT_TRUE(runner.Start(MakeCommand({ "true" }), error, true));
	usleep(300 * 1000);
	EXPECT_FALSE(runner.WriteLine("nobody reads this"));
	lines.clear();
	EXPECT_EQ(RunAndCollect(runner, lines), 0);
	EXPECT_FALSE(runner.WriteLine("after wait"));
}


TEST(ProcessRunnerInterrupt)
{
	ProcessRunner idle;
	idle.Interrupt();
	EXPECT_FALSE(idle.IsRunning());

	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/sh", "-c", "sleep 30" }),
		error));
	usleep(200 * 1000);
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.Interrupt();
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 128 + SIGINT);
	EXPECT_TRUE(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(2));
	runner.Interrupt();
	EXPECT_FALSE(runner.IsRunning());
}


TEST(ProcessRunnerInterruptChild)
{
	ProcessRunner idle;
	idle.InterruptChild(1);
	idle.InterruptChild(0);
	EXPECT_FALSE(idle.IsRunning());

	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(MakeCommand({ "/bin/sh", "-c", "sleep 30" }),
		error));
	usleep(200 * 1000);
	runner.InterruptChild(0);
	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	runner.InterruptChild(runner.Pid());
	std::vector<std::string> lines;
	EXPECT_EQ(RunAndCollect(runner, lines), 128 + SIGINT);
	EXPECT_TRUE(std::chrono::steady_clock::now() - start
		< std::chrono::seconds(2));
	runner.InterruptChild(1);
	EXPECT_FALSE(runner.IsRunning());
}
