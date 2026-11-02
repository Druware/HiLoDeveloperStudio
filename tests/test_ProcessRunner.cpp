/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <chrono>
#include <cstdlib>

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
